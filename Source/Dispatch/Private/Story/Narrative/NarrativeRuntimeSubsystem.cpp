#include "Story/Narrative/NarrativeRuntimeSubsystem.h"

#include "Story/Narrative/NarrativeRuleEvaluator.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"

namespace
{
constexpr int32 MaxSynchronousSteps = 128;

FText RuntimeError(const FString& Message)
{
	return FText::FromString(Message);
}

FStoryFactKey CompletedNodeKey(const UStoryEpisodeDefinition& Episode, const FName NodeID)
{
	FStoryFactKey Key;
	Key.Type = EStoryFactType::NodeCompleted;
	Key.SourceAsset = TSoftObjectPtr<UObject>(const_cast<UStoryEpisodeDefinition*>(&Episode));
	Key.SubID = NodeID;
	return Key;
}

FSoftObjectPath ObjectPath(const UObject* Object)
{
	return Object == nullptr
		? FSoftObjectPath()
		: TSoftObjectPtr<UObject>(const_cast<UObject*>(Object)).ToSoftObjectPath();
}

UStoryEpisodeDefinition* FindCampaignEpisodeByPath(
	const UStoryCampaignDefinition& Campaign,
	const FSoftObjectPath& EpisodePath)
{
	for (UStoryEpisodeDefinition* Episode : Campaign.Episodes)
	{
		if (Episode != nullptr && ObjectPath(Episode) == EpisodePath)
		{
			return Episode;
		}
	}
	return nullptr;
}
}

bool UNarrativeRuntimeSubsystem::RestoreCompletedEpisodeFromHistory(
	UStoryCampaignDefinition* Campaign,
	const TArray<FStoryFactRecord>& History,
	FText& OutError)
{
	if (Campaign == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot restore a completed episode for a null narrative campaign."));
		return false;
	}

	TArray<FText> ValidationErrors;
	if (!Campaign->ValidateDefinition(ValidationErrors))
	{
		TArray<FString> ErrorStrings;
		ErrorStrings.Reserve(ValidationErrors.Num());
		for (const FText& ValidationError : ValidationErrors)
		{
			ErrorStrings.Add(ValidationError.ToString());
		}
		OutError = RuntimeError(FString::Printf(
			TEXT("Cannot restore completed episode for invalid campaign:\n%s"),
			*FString::Join(ErrorStrings, TEXT("\n"))));
		return false;
	}

	FNarrativeFactLedger RestoredLedger;
	if (!RestoredLedger.RestoreHistory(History, OutError))
	{
		return false;
	}

	const FStoryFactRecord* CompletionRecord = nullptr;
	UStoryEpisodeDefinition* CompletedEpisode = nullptr;
	for (int32 Index = History.Num() - 1; Index >= 0; --Index)
	{
		const FStoryFactRecord& Candidate = History[Index];
		if (Candidate.Key.Type != EStoryFactType::EpisodeExit)
		{
			continue;
		}

		if (UStoryEpisodeDefinition* CandidateEpisode = FindCampaignEpisodeByPath(
			*Campaign,
			Candidate.Key.SourceAsset.ToSoftObjectPath()))
		{
			CompletionRecord = &Candidate;
			CompletedEpisode = CandidateEpisode;
			break;
		}
	}

	if (CompletionRecord == nullptr || CompletedEpisode == nullptr)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("Narrative fact history contains no EpisodeExit for campaign '%s'."),
			Campaign->CampaignID.IsNone() ? TEXT("<none>") : *Campaign->CampaignID.ToString()));
		return false;
	}

	if (CompletionRecord->SourceEpisodeID != CompletedEpisode->EpisodeID
		|| CompletionRecord->DayNumber != CompletedEpisode->DayNumber)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("EpisodeExit '%s' completion context does not match episode '%s' (day %d)."),
			*CompletionRecord->Key.SubID.ToString(),
			*CompletedEpisode->EpisodeID.ToString(),
			CompletedEpisode->DayNumber));
		return false;
	}

	const FNarrativeNodeDefinition* CompletionNode = CompletedEpisode->FindNode(CompletionRecord->SourceNodeID);
	if (CompletionNode == nullptr || CompletionNode->Action.Type != ENarrativeActionType::CompleteEpisode)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("EpisodeExit '%s' references node '%s', which is not a CompleteEpisode node on episode '%s'."),
			*CompletionRecord->Key.SubID.ToString(),
			CompletionRecord->SourceNodeID.IsNone() ? TEXT("<none>") : *CompletionRecord->SourceNodeID.ToString(),
			*CompletedEpisode->EpisodeID.ToString()));
		return false;
	}

	const FNarrativeEpisodeExitDefinition* SelectedExit = CompletedEpisode->Exits.FindByPredicate(
		[CompletionRecord](const FNarrativeEpisodeExitDefinition& Exit)
		{
			return Exit.ExitID == CompletionRecord->Key.SubID;
		});
	if (SelectedExit == nullptr)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("Episode '%s' no longer defines saved EpisodeExit '%s'."),
			*CompletedEpisode->EpisodeID.ToString(),
			*CompletionRecord->Key.SubID.ToString()));
		return false;
	}
	if (!CompletionNode->Action.ContextID.IsNone()
		&& CompletionNode->Action.ContextID != SelectedExit->ExitID)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("CompleteEpisode node '%s' no longer references saved EpisodeExit '%s'."),
			*CompletionNode->NodeID.ToString(),
			*SelectedExit->ExitID.ToString()));
		return false;
	}

	if (CompletionRecord->Key.SubjectAsset.ToSoftObjectPath() != ObjectPath(SelectedExit->NextEpisode)
		|| CompletionRecord->Value.ValueType != EStoryFactValueType::Name
		|| CompletionRecord->Value.NameValue != SelectedExit->NextEntryID)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("EpisodeExit '%s' no longer matches its saved target episode and entry '%s'."),
			*SelectedExit->ExitID.ToString(),
			CompletionRecord->Value.ValueType == EStoryFactValueType::Name
				? *CompletionRecord->Value.NameValue.ToString()
				: TEXT("<non-name>")));
		return false;
	}

	ActiveCampaign = Campaign;
	ActiveEpisode = CompletedEpisode;
	ActiveNodeID = CompletionRecord->SourceNodeID;
	FactLedger = MoveTemp(RestoredLedger);
	LastEpisodeResult.bSucceeded = true;
	LastEpisodeResult.CompletedEpisodeID = CompletedEpisode->EpisodeID;
	LastEpisodeResult.ExitID = SelectedExit->ExitID;
	LastEpisodeResult.NextEpisode = SelectedExit->NextEpisode;
	LastEpisodeResult.NextEntryID = SelectedExit->NextEntryID;
	ActiveRequest = FNarrativeActionRequest();
	DeferredActionResult = FNarrativeActionResult();
	SynchronousStepCount = 0;
	bPublishingActionRequest = false;
	bHasDeferredActionResult = false;
	RunState = ENarrativeNodeRunState::EpisodeCompleted;
	OutError = FText::GetEmpty();
	return true;
}

bool UNarrativeRuntimeSubsystem::StartCampaign(UStoryCampaignDefinition* Campaign, FText& OutError)
{
	if (Campaign == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot start a null narrative campaign."));
		return false;
	}

	TArray<FText> ValidationErrors;
	if (!Campaign->ValidateDefinition(ValidationErrors))
	{
		TArray<FString> ErrorStrings;
		ErrorStrings.Reserve(ValidationErrors.Num());
		for (const FText& ValidationError : ValidationErrors)
		{
			ErrorStrings.Add(ValidationError.ToString());
		}
		OutError = RuntimeError(FString::Join(ErrorStrings, TEXT("\n")));
		return false;
	}

	FactLedger.Reset();
	ActiveCampaign = Campaign;
	ActiveEpisode = nullptr;
	ActiveNodeID = NAME_None;
	ActiveRequest = FNarrativeActionRequest();
	DeferredActionResult = FNarrativeActionResult();
	bHasDeferredActionResult = false;
	bPublishingActionRequest = false;
	RunState = ENarrativeNodeRunState::Idle;
	LastEpisodeResult = FNarrativeEpisodeResult();
	return StartEpisode(Campaign->StartingEpisode, Campaign->StartingEntryID, OutError);
}

bool UNarrativeRuntimeSubsystem::StartEpisode(
	UStoryEpisodeDefinition* Episode,
	const FName EntryID,
	FText& OutError)
{
	OutError = FText::GetEmpty();
	const auto RejectStart = [this, &OutError](const FText& Error)
	{
		OutError = Error;
		ActiveEpisode = nullptr;
		ActiveNodeID = NAME_None;
		ActiveRequest = FNarrativeActionRequest();
		LastEpisodeResult = FNarrativeEpisodeResult();
		SynchronousStepCount = 0;
		FailRuntime(OutError);
		return false;
	};

	if (Episode == nullptr)
	{
		return RejectStart(RuntimeError(TEXT("Cannot start a null narrative episode.")));
	}

	if (!EntryID.IsNone() && !Episode->NamedEntries.Contains(EntryID))
	{
		return RejectStart(RuntimeError(FString::Printf(
			TEXT("Episode '%s' has no named entry '%s'."),
			*Episode->EpisodeID.ToString(),
			*EntryID.ToString())));
	}

	const FName EntryNodeID = Episode->ResolveEntryNodeID(EntryID);
	if (EntryNodeID.IsNone())
	{
		return RejectStart(RuntimeError(FString::Printf(
			TEXT("Episode '%s' could not resolve entry '%s'."),
			*Episode->EpisodeID.ToString(),
			EntryID.IsNone() ? TEXT("<default>") : *EntryID.ToString())));
	}

	ActiveEpisode = Episode;
	ActiveNodeID = NAME_None;
	ActiveRequest = FNarrativeActionRequest();
	DeferredActionResult = FNarrativeActionResult();
	bHasDeferredActionResult = false;
	bPublishingActionRequest = false;
	RunState = ENarrativeNodeRunState::Running;
	LastEpisodeResult = FNarrativeEpisodeResult();
	SynchronousStepCount = 0;
	return EnterNode(EntryNodeID, OutError);
}

bool UNarrativeRuntimeSubsystem::RecordExternalFact(const FStoryFactRecord& Fact)
{
	if (IsRuntimeOwnedStoryFactType(Fact.Key.Type))
	{
		return false;
	}
	return FactLedger.RecordFact(Fact);
}

FNarrativeActionRequestedNative& UNarrativeRuntimeSubsystem::OnNarrativeActionRequestedNative()
{
	return NarrativeActionRequestedNative;
}

bool UNarrativeRuntimeSubsystem::CompleteAction(const FNarrativeActionResult& Result, FText& OutError)
{
	if (RunState != ENarrativeNodeRunState::WaitingForAction
		|| !ActiveRequest.RequestID.IsValid()
		|| Result.RequestID != ActiveRequest.RequestID
		|| ActiveEpisode == nullptr
		|| ActiveRequest.EpisodeID != ActiveEpisode->EpisodeID
		|| ActiveRequest.NodeID != ActiveNodeID
		|| ActiveEpisode->FindNode(ActiveNodeID) == nullptr)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("Narrative action request '%s' is not the active request."),
			*Result.RequestID.ToString()));
		return false;
	}

	if (bPublishingActionRequest)
	{
		if (bHasDeferredActionResult)
		{
			OutError = RuntimeError(FString::Printf(
				TEXT("Narrative action request '%s' already has a pending result."),
				*Result.RequestID.ToString()));
			return false;
		}

		DeferredActionResult = Result;
		bHasDeferredActionResult = true;
		OutError = FText::GetEmpty();
		return true;
	}

	ActiveRequest = FNarrativeActionRequest();
	RunState = ENarrativeNodeRunState::Running;
	OutError = FText::GetEmpty();
	return ProcessActionResult(Result, OutError);
}

bool UNarrativeRuntimeSubsystem::ProcessActionResult(
	const FNarrativeActionResult& Result,
	FText& OutError)
{
	if (ActiveEpisode == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot process a narrative action result without an active episode."));
		FailRuntime(OutError);
		return false;
	}

	const FNarrativeNodeDefinition* Node = ActiveEpisode->FindNode(ActiveNodeID);
	if (Node == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot process a narrative action result because the active node no longer exists."));
		FailRuntime(OutError);
		return false;
	}

	if (Result.bSucceeded)
	{
		FNarrativeFactLedger StagedLedger = FactLedger;
		for (int32 FactIndex = 0; FactIndex < Result.ProducedFacts.Num(); ++FactIndex)
		{
			const FStoryFactRecord& ProducedFact = Result.ProducedFacts[FactIndex];
			if (!ProducedFact.IsValid() || IsRuntimeOwnedStoryFactType(ProducedFact.Key.Type))
			{
				OutError = RuntimeError(FString::Printf(
					TEXT("Narrative action result for node '%s' has invalid or runtime-owned produced fact %d."),
					*ActiveNodeID.ToString(),
					FactIndex));
				FailRuntime(OutError);
				return false;
			}
			StagedLedger.RecordFact(ProducedFact);
		}
		FactLedger = MoveTemp(StagedLedger);
		return CompleteSynchronousNode(OutError);
	}

	if (Node->FailureNodeID.IsNone()
		|| ActiveEpisode->FindNode(Node->FailureNodeID) == nullptr)
	{
		const FString FailureTarget = Node->FailureNodeID.IsNone()
			? TEXT("<none>")
			: Node->FailureNodeID.ToString();
		OutError = RuntimeError(FString::Printf(
			TEXT("Narrative action at node '%s' failed with error code '%s', but failure node '%s' is not valid."),
			*ActiveNodeID.ToString(),
			Result.ErrorCode.IsNone() ? TEXT("<none>") : *Result.ErrorCode.ToString(),
			*FailureTarget));
		FailRuntime(OutError);
		return false;
	}

	return EnterNode(Node->FailureNodeID, OutError);
}

bool UNarrativeRuntimeSubsystem::FailAction(
	const FGuid RequestID,
	const FName ErrorCode,
	FText& OutError)
{
	FNarrativeActionResult Result;
	Result.RequestID = RequestID;
	Result.bSucceeded = false;
	Result.ErrorCode = ErrorCode;
	return CompleteAction(Result, OutError);
}

bool UNarrativeRuntimeSubsystem::IsWaitingForAction() const
{
	return RunState == ENarrativeNodeRunState::WaitingForAction;
}

ENarrativeNodeRunState UNarrativeRuntimeSubsystem::GetRunState() const
{
	return RunState;
}

UStoryCampaignDefinition* UNarrativeRuntimeSubsystem::GetActiveCampaign() const
{
	return ActiveCampaign.Get();
}

UStoryEpisodeDefinition* UNarrativeRuntimeSubsystem::GetActiveEpisode() const
{
	return ActiveEpisode.Get();
}

FName UNarrativeRuntimeSubsystem::GetActiveNodeID() const
{
	return ActiveNodeID;
}

const FNarrativeFactLedger& UNarrativeRuntimeSubsystem::GetFactLedger() const
{
	return FactLedger;
}

const FNarrativeEpisodeResult& UNarrativeRuntimeSubsystem::GetLastEpisodeResult() const
{
	return LastEpisodeResult;
}

bool UNarrativeRuntimeSubsystem::CheckTraversalLimit(FText& OutError)
{
	if (SynchronousStepCount <= MaxSynchronousSteps)
	{
		return true;
	}

	OutError = RuntimeError(FString::Printf(
		TEXT("Narrative episode '%s' exceeded the %d-step synchronous traversal limit."),
		ActiveEpisode == nullptr ? TEXT("<none>") : *ActiveEpisode->EpisodeID.ToString(),
		MaxSynchronousSteps));
	FailRuntime(OutError);
	return false;
}

bool UNarrativeRuntimeSubsystem::EnterNode(const FName NodeID, FText& OutError)
{
	if (ActiveEpisode == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot enter a narrative node without an active episode."));
		FailRuntime(OutError);
		return false;
	}

	const FNarrativeNodeDefinition* Node = ActiveEpisode->FindNode(NodeID);
	if (Node == nullptr)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("Narrative episode '%s' has no node '%s'."),
			*ActiveEpisode->EpisodeID.ToString(),
			*NodeID.ToString()));
		FailRuntime(OutError);
		return false;
	}

	++SynchronousStepCount;
	const bool bCompletedRunOnce = Node->bRunOnce
		&& FactLedger.HasFact(CompletedNodeKey(*ActiveEpisode, NodeID));

	ActiveNodeID = NodeID;
	RunState = ENarrativeNodeRunState::Running;

	if (bCompletedRunOnce)
	{
		if (!CheckTraversalLimit(OutError))
		{
			return false;
		}
		if (Node->Action.Type == ENarrativeActionType::CompleteEpisode)
		{
			return FinishEpisode(*Node, false, OutError);
		}
		return AdvanceFromCurrentNode(OutError);
	}

	const bool bEntryConditionsMatch = Node->EntryConditionAlternatives.IsEmpty()
		|| FNarrativeRuleEvaluator::MatchesAnySet(Node->EntryConditionAlternatives, FactLedger);
	if (!bEntryConditionsMatch)
	{
		if (!CheckTraversalLimit(OutError))
		{
			return false;
		}
		if (!Node->FailureNodeID.IsNone())
		{
			return EnterNode(Node->FailureNodeID, OutError);
		}

		OutError = RuntimeError(FString::Printf(
			TEXT("Entry conditions failed for node '%s' and no failure node is configured."),
			*NodeID.ToString()));
		FailRuntime(OutError);
		return false;
	}

	const bool bCompletesSynchronously = Node->Action.Type == ENarrativeActionType::None
		|| Node->Action.Type == ENarrativeActionType::CompleteEpisode;
	if (bCompletesSynchronously && !CheckTraversalLimit(OutError))
	{
		return false;
	}

	if (!FNarrativeRuleEvaluator::ApplyEffects(
		Node->EntryEffects,
		ActiveEpisode->DayNumber,
		ActiveEpisode->EpisodeID,
		NodeID,
		FactLedger))
	{
		OutError = RuntimeError(FString::Printf(TEXT("Failed to apply entry effects for node '%s'."), *NodeID.ToString()));
		FailRuntime(OutError);
		return false;
	}

	if (bCompletesSynchronously)
	{
		return CompleteSynchronousNode(OutError);
	}

	FNarrativeActionRequest Request;
	Request.RequestID = FGuid::NewGuid();
	Request.EpisodeID = ActiveEpisode->EpisodeID;
	Request.NodeID = ActiveNodeID;
	Request.Action = Node->Action;
	ActiveRequest = Request;
	DeferredActionResult = FNarrativeActionResult();
	bHasDeferredActionResult = false;
	RunState = ENarrativeNodeRunState::WaitingForAction;
	bPublishingActionRequest = true;
	OnNarrativeActionRequested.Broadcast(Request);
	NarrativeActionRequestedNative.Broadcast(Request);
	bPublishingActionRequest = false;

	if (!bHasDeferredActionResult)
	{
		SynchronousStepCount = 0;
		return true;
	}
	if (!CheckTraversalLimit(OutError))
	{
		return false;
	}

	FNarrativeActionResult Result = MoveTemp(DeferredActionResult);
	DeferredActionResult = FNarrativeActionResult();
	bHasDeferredActionResult = false;
	if (RunState != ENarrativeNodeRunState::WaitingForAction
		|| ActiveRequest.RequestID != Request.RequestID)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("Narrative action request '%s' changed before its deferred result could be processed."),
			*Request.RequestID.ToString()));
		return false;
	}

	ActiveRequest = FNarrativeActionRequest();
	RunState = ENarrativeNodeRunState::Running;
	return ProcessActionResult(Result, OutError);
}

bool UNarrativeRuntimeSubsystem::CompleteSynchronousNode(FText& OutError)
{
	if (ActiveEpisode == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot complete a narrative node without an active episode."));
		FailRuntime(OutError);
		return false;
	}

	const FNarrativeNodeDefinition* Node = ActiveEpisode->FindNode(ActiveNodeID);
	if (Node == nullptr)
	{
		OutError = RuntimeError(TEXT("The active narrative node no longer exists."));
		FailRuntime(OutError);
		return false;
	}

	if (!FNarrativeRuleEvaluator::ApplyEffects(
		Node->CompletionEffects,
		ActiveEpisode->DayNumber,
		ActiveEpisode->EpisodeID,
		ActiveNodeID,
		FactLedger))
	{
		OutError = RuntimeError(FString::Printf(TEXT("Failed to apply completion effects for node '%s'."), *ActiveNodeID.ToString()));
		FailRuntime(OutError);
		return false;
	}

	FStoryFactRecord CompletionFact;
	CompletionFact.Key = CompletedNodeKey(*ActiveEpisode, ActiveNodeID);
	CompletionFact.Value = FStoryFactValue::MakeBool(true);
	CompletionFact.DayNumber = ActiveEpisode->DayNumber;
	CompletionFact.SourceEpisodeID = ActiveEpisode->EpisodeID;
	CompletionFact.SourceNodeID = ActiveNodeID;
	FactLedger.RecordFact(CompletionFact);

	if (Node->Action.Type != ENarrativeActionType::CompleteEpisode)
	{
		return AdvanceFromCurrentNode(OutError);
	}

	return FinishEpisode(*Node, true, OutError);
}

bool UNarrativeRuntimeSubsystem::FinishEpisode(
	const FNarrativeNodeDefinition& Node,
	const bool bApplyExitEffects,
	FText& OutError)
{
	const FNarrativeEpisodeExitDefinition* SelectedExit = nullptr;
	if (bApplyExitEffects)
	{
		SelectedExit = ActiveEpisode->SelectExit(Node.Action.ContextID, FactLedger);
	}
	else
	{
		const FStoryFactRecord* DurableExitRecord = nullptr;
		for (int32 Index = FactLedger.GetHistory().Num() - 1; Index >= 0; --Index)
		{
			const FStoryFactRecord& Candidate = FactLedger.GetHistory()[Index];
			if (Candidate.Key.Type == EStoryFactType::EpisodeExit
				&& Candidate.Key.SourceAsset.ToSoftObjectPath() == ObjectPath(ActiveEpisode)
				&& Candidate.SourceNodeID == Node.NodeID)
			{
				DurableExitRecord = &Candidate;
				break;
			}
		}

		if (DurableExitRecord == nullptr
			|| DurableExitRecord->SourceEpisodeID != ActiveEpisode->EpisodeID
			|| DurableExitRecord->DayNumber != ActiveEpisode->DayNumber)
		{
			OutError = RuntimeError(FString::Printf(
				TEXT("Run-once completion node '%s' has no valid durable EpisodeExit outcome."),
				*Node.NodeID.ToString()));
			FailRuntime(OutError);
			return false;
		}

		SelectedExit = ActiveEpisode->Exits.FindByPredicate(
			[DurableExitRecord](const FNarrativeEpisodeExitDefinition& Exit)
			{
				return Exit.ExitID == DurableExitRecord->Key.SubID;
			});
		if (SelectedExit == nullptr
			|| (!Node.Action.ContextID.IsNone() && Node.Action.ContextID != SelectedExit->ExitID)
			|| DurableExitRecord->Key.SubjectAsset.ToSoftObjectPath() != ObjectPath(SelectedExit->NextEpisode)
			|| DurableExitRecord->Value.ValueType != EStoryFactValueType::Name
			|| DurableExitRecord->Value.NameValue != SelectedExit->NextEntryID)
		{
			OutError = RuntimeError(FString::Printf(
				TEXT("Run-once completion node '%s' has a corrupt or outdated durable EpisodeExit outcome."),
				*Node.NodeID.ToString()));
			FailRuntime(OutError);
			return false;
		}
	}
	if (SelectedExit == nullptr)
	{
		OutError = RuntimeError(FString::Printf(
			TEXT("Episode '%s' could not select exit '%s'."),
			*ActiveEpisode->EpisodeID.ToString(),
			Node.Action.ContextID.IsNone() ? TEXT("<conditional>") : *Node.Action.ContextID.ToString()));
		FailRuntime(OutError);
		return false;
	}

	if (bApplyExitEffects && !FNarrativeRuleEvaluator::ApplyEffects(
		SelectedExit->Effects,
		ActiveEpisode->DayNumber,
		ActiveEpisode->EpisodeID,
		ActiveNodeID,
		FactLedger))
	{
		OutError = RuntimeError(FString::Printf(TEXT("Failed to apply effects for episode exit '%s'."), *SelectedExit->ExitID.ToString()));
		FailRuntime(OutError);
		return false;
	}

	if (bApplyExitEffects)
	{
		FStoryFactRecord ExitFact;
		ExitFact.Key.Type = EStoryFactType::EpisodeExit;
		ExitFact.Key.SourceAsset = TSoftObjectPtr<UObject>(ActiveEpisode.Get());
		ExitFact.Key.SubjectAsset = TSoftObjectPtr<UObject>(SelectedExit->NextEpisode.Get());
		ExitFact.Key.SubID = SelectedExit->ExitID;
		ExitFact.Value = FStoryFactValue::MakeName(SelectedExit->NextEntryID);
		ExitFact.DayNumber = ActiveEpisode->DayNumber;
		ExitFact.SourceEpisodeID = ActiveEpisode->EpisodeID;
		ExitFact.SourceNodeID = ActiveNodeID;
		FactLedger.RecordEvent(ExitFact);
	}

	LastEpisodeResult.bSucceeded = true;
	LastEpisodeResult.CompletedEpisodeID = ActiveEpisode->EpisodeID;
	LastEpisodeResult.ExitID = SelectedExit->ExitID;
	LastEpisodeResult.NextEpisode = SelectedExit->NextEpisode;
	LastEpisodeResult.NextEntryID = SelectedExit->NextEntryID;
	ActiveRequest = FNarrativeActionRequest();
	DeferredActionResult = FNarrativeActionResult();
	bHasDeferredActionResult = false;
	RunState = ENarrativeNodeRunState::EpisodeCompleted;
	return true;
}

bool UNarrativeRuntimeSubsystem::AdvanceFromCurrentNode(FText& OutError)
{
	if (ActiveEpisode == nullptr)
	{
		OutError = RuntimeError(TEXT("Cannot advance without an active narrative episode."));
		FailRuntime(OutError);
		return false;
	}

	const FNarrativeNodeDefinition* Node = ActiveEpisode->FindNode(ActiveNodeID);
	if (Node == nullptr)
	{
		OutError = RuntimeError(TEXT("The active narrative node no longer exists."));
		FailRuntime(OutError);
		return false;
	}

	if (const FNarrativeTransitionDefinition* Transition =
		FNarrativeRuleEvaluator::SelectTransition(Node->Transitions, FactLedger))
	{
		return EnterNode(Transition->NextNodeID, OutError);
	}

	if (!Node->FailureNodeID.IsNone())
	{
		return EnterNode(Node->FailureNodeID, OutError);
	}

	OutError = RuntimeError(FString::Printf(
		TEXT("Node '%s' has no matching transition and no failure node."),
		*ActiveNodeID.ToString()));
	FailRuntime(OutError);
	return false;
}

void UNarrativeRuntimeSubsystem::FailRuntime(const FText& Error)
{
	ActiveRequest = FNarrativeActionRequest();
	DeferredActionResult = FNarrativeActionResult();
	bHasDeferredActionResult = false;
	RunState = ENarrativeNodeRunState::Failed;
}
