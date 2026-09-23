#include "Quest/DialogueSubsystem.h"

#include "Characters/NPCCharacter.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameplayTagContainer.h"
#include "Kismet/GameplayStatics.h"
#include "NPC/NPCInteractionTypes.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogueSubsystem, Log, All);

void UDialogueSubsystem::PublishNarrativeEvent(const FNarrativeTriggerEvent& Event)
{
	if (bDeferringNarrativeEvents) { DeferredNarrativeEvents.Add(Event); return; }
	NarrativeEventHistory.Add(Event);
	OnStoryEventNative.Broadcast(Event);
}

void UDialogueSubsystem::PublishDialogueResult(UDialogueDefinition* Definition, FGuid SessionID, FName Result)
{
	if (!Definition || !SessionID.IsValid()) return;
	FNarrativeTriggerEvent Event;
	Event.EventID = FGuid::NewGuid(); Event.InstanceID = SessionID;
	Event.Fact.Key.Type = EStoryFactType::DialogueResult;
	Event.Fact.Key.SourceAsset = Definition;
	Event.Fact.Value = FStoryFactValue::MakeName(Result);
	Event.Fact.DayNumber = ResolveCurrentStoryDay();
	PublishNarrativeEvent(Event);
}

bool UDialogueSubsystem::StartDialogue(const FName DialogueTreeID)
{
	return StartDialogueInternal(DialogueTreeID, nullptr, EDialogueSessionMode::Story, false);
}

bool UDialogueSubsystem::StartDialogueDefinition(UDialogueDefinition* Dialogue)
{
	return StartDialogueDefinitionInternal(Dialogue, nullptr);
}

bool UDialogueSubsystem::StartDialogueForNPC(ANPCCharacter* TargetNPC, const FName DialogueTreeID)
{
	if (!IsValid(TargetNPC))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartDialogueForNPC: Target NPC is invalid for dialogue '%s'."), *DialogueTreeID.ToString());
		return false;
	}

	return StartDialogueInternal(DialogueTreeID, TargetNPC, EDialogueSessionMode::Story, false);
}

bool UDialogueSubsystem::StartDialogueDefinitionForNPC(
	ANPCCharacter* TargetNPC,
	UDialogueDefinition* Dialogue)
{
	if (!IsValid(TargetNPC))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartDialogueDefinitionForNPC: Target NPC is invalid."));
		return false;
	}
	return StartDialogueDefinitionInternal(Dialogue, TargetNPC);
}

bool UDialogueSubsystem::StartDialogueDefinitionInternal(
	UDialogueDefinition* Dialogue,
	ANPCCharacter* TargetNPC)
{
	if (!IsValid(Dialogue))
	{
		return false;
	}
	FString ValidationError;
	if (!Dialogue->ValidateDefinition(ValidationError))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("Cannot start dialogue asset '%s': %s"),
			*GetNameSafe(Dialogue), *ValidationError);
		return false;
	}

	if (bSessionActive)
	{
		EndDialogue();
		if (bSessionActive)
		{
			return false;
		}
	}

	++DialogueGeneration;
	CurrentDialogueNPC = TargetNPC;
	bHasNPCStateSnapshot = IsValid(TargetNPC);
	if (bHasNPCStateSnapshot)
	{
		PreviousNPCBehaviorMode = TargetNPC->BehaviorMode;
		PreviousNPCRoutineState = TargetNPC->NPCRoutineComponent
			? TargetNPC->NPCRoutineComponent->GetRoutineState()
			: ENPCRoutineState::Idle;
		TargetNPC->SetBehaviorMode(ENPCBehaviorMode::InConversation);
		if (TargetNPC->NPCRoutineComponent)
		{
			TargetNPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Talking);
		}
	}

	SessionMode = EDialogueSessionMode::Story;
	bSessionActive = true;
	bReturnToMenu = false;
	ActiveDialogueDefinition = Dialogue;
	NarrativeSessionID = FGuid::NewGuid();
	ActiveDialogueID = Dialogue->DialogueID;
	CurrentNodeID = Dialogue->StartNodeID;
	OnDialogueModeChanged.Broadcast(SessionMode);
	OnDialogueStartedForNPCNative.Broadcast(ActiveDialogueID, TargetNPC);

	const FDialogueNodeRow* StartNode = GetCurrentNode();
	if (!StartNode)
	{
		AbortDialogueSession();
		return false;
	}
	const EDialogueEffectApplyResult EffectResult = ApplyCurrentNodeEffects();
	if (EffectResult == EDialogueEffectApplyResult::Failed)
	{
		return false;
	}
	if (EffectResult == EDialogueEffectApplyResult::Finished)
	{
		return true;
	}
	OnDialogueNodeStarted.Broadcast(CurrentNodeID, *StartNode);
	OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *StartNode);
	if (StartNode->NodeType == EDialogueNodeType::ExitNode)
	{
		CloseDialogueSession();
	}
	return true;
}

bool UDialogueSubsystem::StartStoryDialogueForNPC(ANPCCharacter* TargetNPC, const FName DialogueTreeID)
{
	if (!IsValid(TargetNPC))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartStoryDialogueForNPC: Target NPC is invalid for dialogue '%s'."), *DialogueTreeID.ToString());
		return false;
	}

	if (DialogueTreeID.IsNone())
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartStoryDialogueForNPC: DialogueTreeID is empty."));
		return false;
	}

	return StartDialogueInternal(DialogueTreeID, TargetNPC, EDialogueSessionMode::Story, false);
}

bool UDialogueSubsystem::StartNPCInteraction(ANPCCharacter* TargetNPC)
{
	if (!IsValid(TargetNPC))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartNPCInteraction: Target NPC is invalid."));
		return false;
	}

	UNPCDialogueComponent* DialogueComp = TargetNPC->NPCDialogueComponent;
	if (!DialogueComp)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartNPCInteraction: NPC has no NPCDialogueComponent."));
		return false;
	}

	const FName InteractionSetID = DialogueComp->GetInteractionSetID();

	// Compatibility fallback: generate a menu from the old InteractionDialogueTreeID
	if (InteractionSetID.IsNone())
	{
		const FName OldTreeID = DialogueComp->GetInteractionDialogueTreeID();
		if (!OldTreeID.IsNone())
		{
			UE_LOG(LogDialogueSubsystem, Display,
				TEXT("StartNPCInteraction: InteractionSetID is empty for NPC '%s', falling back to legacy InteractionDialogueTreeID '%s'."),
				*GetNameSafe(TargetNPC), *OldTreeID.ToString());
		}
		else
		{
			UE_LOG(LogDialogueSubsystem, Warning,
				TEXT("StartNPCInteraction: No InteractionSetID and no fallback dialogue tree for NPC '%s'. Cannot open interaction menu."),
				*GetNameSafe(TargetNPC));
			return false;
		}
	}

	if (bSessionActive)
	{
		EndDialogue();
		if (bSessionActive)
		{
			UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartNPCInteraction: An end listener started another session."));
			return false;
		}
	}

	// Verify the interaction options
	TArray<FNPCInteractionOption> Options = EvaluateInteractionOptions(TargetNPC, InteractionSetID);
	if (Options.Num() == 0)
	{
		UE_LOG(LogDialogueSubsystem, Warning,
			TEXT("StartNPCInteraction: No available interaction options for NPC '%s' with InteractionSetID '%s'."),
			*GetNameSafe(TargetNPC), *InteractionSetID.ToString());
		return false;
	}

	// Snapshot NPC state
	++DialogueGeneration;
	CurrentDialogueNPC = TargetNPC;
	bHasNPCStateSnapshot = true;
	PreviousNPCBehaviorMode = TargetNPC->BehaviorMode;
	PreviousNPCRoutineState = TargetNPC->NPCRoutineComponent
		? TargetNPC->NPCRoutineComponent->GetRoutineState()
		: ENPCRoutineState::Idle;
	TargetNPC->SetBehaviorMode(ENPCBehaviorMode::InConversation);
	if (TargetNPC->NPCRoutineComponent)
	{
		TargetNPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Talking);
	}

	SessionMode = EDialogueSessionMode::PlayerInteraction;
	bSessionActive = true;
	CurrentInteractionSetID = InteractionSetID;
	ActiveDialogueID = NAME_None;
	CurrentNodeID = NAME_None;
	bReturnToMenu = true;

	OnDialogueStartedForNPCNative.Broadcast(NAME_None, TargetNPC);
	OnDialogueModeChanged.Broadcast(SessionMode);
	OnInteractionMenuChanged.Broadcast();
	return true;
}

bool UDialogueSubsystem::StartDialogueInternal(
	const FName DialogueTreeID,
	ANPCCharacter* TargetNPC,
	const EDialogueSessionMode NewMode,
	const bool bReuseExistingSession)
{
	if (DialogueTreeID.IsNone())
	{
		return false;
	}

	const UDataTable* Table = ResolveDialogueTable();
	if (!Table)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartDialogue: Dialogue table not configured."));
		return false;
	}

	const FDialogueNodeRow* RootNode = Table->FindRow<FDialogueNodeRow>(DialogueTreeID, TEXT("StartDialogue"), false);
	if (!RootNode)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartDialogue: Dialogue tree '%s' not found."), *DialogueTreeID.ToString());
		return false;
	}

	if (bReuseExistingSession)
	{
		if (!bSessionActive || SessionMode != EDialogueSessionMode::PlayerInteraction
			|| CurrentDialogueNPC.Get() != TargetNPC || IsDialogueActive())
		{
			UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartDialogue: Cannot reuse the current interaction session."));
			return false;
		}
	}
	else
	{
		if (bSessionActive)
		{
			EndDialogue();
			if (bSessionActive)
			{
				UE_LOG(LogDialogueSubsystem, Warning, TEXT("StartDialogue: An end listener started another session."));
				return false;
			}
		}

		++DialogueGeneration;
		CurrentDialogueNPC = TargetNPC;
		bHasNPCStateSnapshot = IsValid(TargetNPC);
		if (bHasNPCStateSnapshot)
		{
			PreviousNPCBehaviorMode = TargetNPC->BehaviorMode;
			PreviousNPCRoutineState = TargetNPC->NPCRoutineComponent
				? TargetNPC->NPCRoutineComponent->GetRoutineState()
				: ENPCRoutineState::Idle;
			TargetNPC->SetBehaviorMode(ENPCBehaviorMode::InConversation);
			if (TargetNPC->NPCRoutineComponent)
			{
				TargetNPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Talking);
			}
		}
		SessionMode = NewMode;
		bSessionActive = true;
		OnDialogueModeChanged.Broadcast(SessionMode);
	}

	ActiveDialogueID = DialogueTreeID;
	CurrentNodeID = DialogueTreeID;
	ActiveDialogueDefinition = nullptr;

	// FIXED: Do NOT auto-advance past the root LineNode.
	// The UI must wait for ContinueDialogue() before moving to the next node.
	OnDialogueStartedForNPCNative.Broadcast(DialogueTreeID, TargetNPC);
	OnDialogueNodeStarted.Broadcast(CurrentNodeID, *RootNode);
	OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *RootNode);

	return true;
}

bool UDialogueSubsystem::ContinueDialogue()
{
	if (!IsDialogueActive())
	{
		return false;
	}

	const FDialogueNodeRow* CurrentNode = GetCurrentNode();
	if (!CurrentNode)
	{
		CloseDialogueSession();
		return false;
	}

	if (CurrentNode->NodeType != EDialogueNodeType::LineNode &&
		CurrentNode->NodeType != EDialogueNodeType::ClueNode)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("ContinueDialogue: Current node '%s' is type %d, not LineNode/ClueNode."),
			*CurrentNodeID.ToString(), static_cast<int32>(CurrentNode->NodeType));
		return false;
	}

	FName NextNodeID = CurrentNode->NextNodeID;
	if (NextNodeID.IsNone())
	{
		CloseDialogueSession();
		return false;
	}

	const FDialogueNodeRow* NextNode = FindNodeRow(NextNodeID);
	if (!NextNode)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("ContinueDialogue: Next node '%s' not found."), *NextNodeID.ToString());
		CloseDialogueSession();
		return false;
	}

	if (!EvaluateConditions(NextNode->EntryConditions))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("ContinueDialogue: Node '%s' conditions not met, ending dialogue."), *NextNodeID.ToString());
		CloseDialogueSession();
		return false;
	}

	CurrentNodeID = NextNodeID;
	const EDialogueEffectApplyResult EffectResult = ApplyCurrentNodeEffects();
	if (EffectResult == EDialogueEffectApplyResult::Failed)
	{
		return false;
	}
	if (EffectResult == EDialogueEffectApplyResult::Finished)
	{
		return true;
	}

	if (NextNode->NodeType == EDialogueNodeType::ExitNode)
	{
		OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
		OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *NextNode);
		CloseDialogueSession();
		return true;
	}

	OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
	OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *NextNode);
	return true;
}

bool UDialogueSubsystem::SelectDialogueChoice(const FName ChoiceID)
{
	if (!IsDialogueActive())
	{
		return false;
	}

	const FDialogueNodeRow* CurrentNode = GetCurrentNode();
	if (!CurrentNode || CurrentNode->NodeType != EDialogueNodeType::ChoiceNode)
	{
		return false;
	}

	if (ChoiceID.IsNone())
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectDialogueChoice: Empty ChoiceID."));
		return false;
	}

	// Find choice by stable ID, not by filtered array index
	const FDialogueChoiceOption* SelectedChoice = nullptr;
	for (const FDialogueChoiceOption& Choice : CurrentNode->Choices)
	{
		if (Choice.ChoiceID == ChoiceID)
		{
			SelectedChoice = &Choice;
			break;
		}
	}

	if (!SelectedChoice)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectDialogueChoice: ChoiceID '%s' not found on node '%s'."),
			*ChoiceID.ToString(), *CurrentNodeID.ToString());
		return false;
	}

	if (SelectedChoice->NextNodeID.IsNone())
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectDialogueChoice: ChoiceID '%s' has no NextNodeID."),
			*ChoiceID.ToString());
		return false;
	}

	// Verify all conditions for this choice are met
	if (!EvaluateConditions(SelectedChoice->Conditions))
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectDialogueChoice: ChoiceID '%s' conditions not met on node '%s'."),
			*ChoiceID.ToString(), *CurrentNodeID.ToString());
		return false;
	}

	const FDialogueNodeRow* NextNode = FindNodeRow(SelectedChoice->NextNodeID);
	if (!NextNode)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectDialogueChoice: Next node '%s' (from ChoiceID '%s') not found."),
			*SelectedChoice->NextNodeID.ToString(), *ChoiceID.ToString());
		return false;
	}

	const FName ChoiceNodeID = CurrentNodeID;
	const TObjectPtr<UDialogueDefinition> ChoiceDefinition = ActiveDialogueDefinition;
	const FGuid ChoiceSession = NarrativeSessionID;
	bDeferringNarrativeEvents = true;
	EDialogueEffectApplyResult EffectResult = ApplyDialogueEffects(SelectedChoice->Effects);
	if (EffectResult == EDialogueEffectApplyResult::Succeeded)
	{
		CurrentNodeID = SelectedChoice->NextNodeID;
		EffectResult = ApplyCurrentNodeEffects();
	}
	bDeferringNarrativeEvents = false;
	TArray<FNarrativeTriggerEvent> Deferred = MoveTemp(DeferredNarrativeEvents);
	DeferredNarrativeEvents.Reset();
	if (ChoiceDefinition && EffectResult != EDialogueEffectApplyResult::Failed)
	{
		FNarrativeTriggerEvent Event;
		Event.EventID = FGuid::NewGuid(); Event.InstanceID = ChoiceSession;
		Event.Fact.Key.Type = EStoryFactType::DialogueChoice;
		Event.Fact.Key.SourceAsset = ChoiceDefinition;
		Event.Fact.Key.SubID = ChoiceNodeID;
		Event.Fact.Value = FStoryFactValue::MakeName(ChoiceID);
		Event.Fact.DayNumber = ResolveCurrentStoryDay();
		PublishNarrativeEvent(Event);
	}
	for (const FNarrativeTriggerEvent& Event : Deferred) PublishNarrativeEvent(Event);
	if (EffectResult == EDialogueEffectApplyResult::Failed)
	{
		return false;
	}
	if (EffectResult == EDialogueEffectApplyResult::Finished)
	{
		return true;
	}

	if (NextNode->NodeType == EDialogueNodeType::ExitNode)
	{
		OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
		OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *NextNode);
		CloseDialogueSession();
		return true;
	}

	OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
	OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *NextNode);
	return true;
}

bool UDialogueSubsystem::SelectInteractionOption(const FName OptionID)
{
	if (SessionMode != EDialogueSessionMode::PlayerInteraction)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectInteractionOption: Not in PlayerInteraction mode."));
		return false;
	}

	if (OptionID.IsNone())
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectInteractionOption: Empty OptionID."));
		return false;
	}

	ANPCCharacter* NPC = CurrentDialogueNPC.Get();
	if (!IsValid(NPC))
	{
		CloseDialogueSession();
		return false;
	}

	// Exit is special-cased here rather than fetched from DT
	if (OptionID == TEXT("Exit"))
	{
		CloseDialogueSession();
		return true;
	}

	TArray<FNPCInteractionOption> Options = EvaluateInteractionOptions(NPC, CurrentInteractionSetID);
	const FNPCInteractionOption* Found = nullptr;
	for (const FNPCInteractionOption& Opt : Options)
	{
		if (Opt.OptionID == OptionID)
		{
			Found = &Opt;
			break;
		}
	}

	if (!Found)
	{
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectInteractionOption: OptionID '%s' not found or conditions not met."),
			*OptionID.ToString());
		return false;
	}

	const FNPCInteractionOption Option = *Found;
	bReturnToMenu = Option.bReturnToMenu;

	switch (Option.ActionType)
	{
	case ENPCInteractionActionType::StartDialogue:
		if (Option.DialogueTreeID.IsNone())
		{
			UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectInteractionOption: StartDialogue action missing DialogueTreeID for option '%s'."),
				*OptionID.ToString());
			return false;
		}
		// Reuse internal dialogue start — keep the interaction context alive
		return StartDialogueInternal(
			Option.DialogueTreeID,
			NPC,
			EDialogueSessionMode::PlayerInteraction,
			true);

	case ENPCInteractionActionType::OpenNPCInfo:
		OnSpecialInteractionRequested.Broadcast(Option.ActionType, NPC);
		return true;

	case ENPCInteractionActionType::OpenCommission:
		if (UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
			!Commissions || !Commissions->CanOpenPendingCommissionForNPC(NPC))
		{
			UE_LOG(LogDialogueSubsystem, Warning,
				TEXT("SelectInteractionOption: OpenCommission is no longer valid for NPC '%s'."),
				*GetNameSafe(NPC));
			return false;
		}
		OnSpecialInteractionRequested.Broadcast(Option.ActionType, NPC);
		return true;

	case ENPCInteractionActionType::Exit:
		CloseDialogueSession();
		return true;

	default:
		UE_LOG(LogDialogueSubsystem, Warning, TEXT("SelectInteractionOption: Unknown action type for option '%s'."),
			*OptionID.ToString());
		return false;
	}
}

bool UDialogueSubsystem::AdvanceDialogue(const int32 ChoiceIndex)
{
	// Legacy compatibility wrapper: build a stable ChoiceID from the index and call the new path.
	if (!IsDialogueActive())
	{
		return false;
	}

	const FDialogueNodeRow* CurrentNode = GetCurrentNode();
	if (!CurrentNode)
	{
		CloseDialogueSession();
		return false;
	}

	switch (CurrentNode->NodeType)
	{
	case EDialogueNodeType::LineNode:
	case EDialogueNodeType::ClueNode:
		return ContinueDialogue();

	case EDialogueNodeType::ChoiceNode:
		if (CurrentNode->Choices.IsValidIndex(ChoiceIndex))
		{
			const FName ChoiceID = CurrentNode->Choices[ChoiceIndex].ChoiceID;
			if (!ChoiceID.IsNone())
			{
				return SelectDialogueChoice(ChoiceID);
			}
			// Fallback: use old index-based behavior for choices without ChoiceIDs
			{
				const FName FallbackNext = CurrentNode->Choices[ChoiceIndex].NextNodeID;
				if (FallbackNext.IsNone())
				{
					CloseDialogueSession();
					return false;
				}
				const FDialogueNodeRow* NextNode = FindNodeRow(FallbackNext);
				if (!NextNode)
				{
					CloseDialogueSession();
					return false;
				}
				CurrentNodeID = FallbackNext;
				const EDialogueEffectApplyResult EffectResult = ApplyCurrentNodeEffects();
				if (EffectResult == EDialogueEffectApplyResult::Failed)
				{
					return false;
				}
				if (EffectResult == EDialogueEffectApplyResult::Finished)
				{
					return true;
				}
				if (NextNode->NodeType == EDialogueNodeType::ExitNode)
				{
					OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
					OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *NextNode);
					CloseDialogueSession();
					return true;
				}
				OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
				OnDialogueNodeStartedNative.Broadcast(CurrentNodeID, *NextNode);
				return true;
			}
		}
		return false;

	case EDialogueNodeType::ExitNode:
		CloseDialogueSession();
		return false;

	default:
		return false;
	}
}

bool UDialogueSubsystem::CanPlayerCloseCurrentSession() const
{
	return bSessionActive && SessionMode == EDialogueSessionMode::PlayerInteraction;
}

bool UDialogueSubsystem::RequestCloseDialogueSession()
{
	if (!CanPlayerCloseCurrentSession())
	{
		UE_LOG(
			LogDialogueSubsystem,
			Verbose,
			TEXT("RequestCloseDialogueSession: Player close was ignored for the current Story dialogue session."));
		return false;
	}

	CloseDialogueSession();
	return true;
}

void UDialogueSubsystem::CloseDialogueSession()
{
	if (!bSessionActive)
	{
		return;
	}

	if (SessionMode == EDialogueSessionMode::PlayerInteraction && IsDialogueActive() && bReturnToMenu)
	{
		ANPCCharacter* NPC = CurrentDialogueNPC.Get();
		if (IsValid(NPC))
		{
			// End current dialogue tree, but keep interaction session alive
			const FName EndedID = ActiveDialogueID;
			ActiveDialogueID = NAME_None;
			CurrentNodeID = NAME_None;
			ActiveDialogueDefinition = nullptr;
			OnDialogueEnded.Broadcast(EndedID);
			OnDialogueEndedWithIDNative.Broadcast(EndedID);
			OnDialogueEndedNative.Broadcast();
			OnDialogueEndedForNPCNative.Broadcast(EndedID, NPC);

			// Refresh interaction menu
			OnInteractionMenuChanged.Broadcast();
			return;
		}
	}

	EndDialogue();
}

void UDialogueSubsystem::EndDialogue()
{
	EndDialogueInternal(true);
}

void UDialogueSubsystem::AbortDialogueSession()
{
	EndDialogueInternal(false);
}

void UDialogueSubsystem::EndDialogueInternal(const bool bBroadcastCompletion)
{
	if (!bSessionActive && !IsDialogueActive())
	{
		return;
	}

	ANPCCharacter* EndedNPC = CurrentDialogueNPC.Get();
	const EDialogueSessionMode EndingMode = SessionMode;

	const FName EndedID = ActiveDialogueID;
	UDialogueDefinition* EndedDefinition = ActiveDialogueDefinition;
	const FGuid EndedSession = NarrativeSessionID;
	const FDialogueNodeRow* EndingNode = GetCurrentNode();
	const FName Result = !bBroadcastCompletion ? FName(TEXT("Failed"))
		: (bFinishingDialogue || (EndingNode && EndingNode->NodeType == EDialogueNodeType::ExitNode))
		? FName(TEXT("Completed")) : FName(TEXT("Cancelled"));
	ActiveDialogueID = NAME_None;
	CurrentNodeID = NAME_None;
	ActiveDialogueDefinition = nullptr;
	CurrentInteractionSetID = NAME_None;
	SessionMode = EDialogueSessionMode::Story;
	bReturnToMenu = true;
	bSessionActive = false;

	if (bHasNPCStateSnapshot && IsValid(EndedNPC))
	{
		EndedNPC->SetBehaviorMode(PreviousNPCBehaviorMode);
		if (EndedNPC->NPCRoutineComponent)
		{
			EndedNPC->NPCRoutineComponent->SetRoutineState(PreviousNPCRoutineState);
		}
	}
	CurrentDialogueNPC.Reset();
	bHasNPCStateSnapshot = false;
	PublishDialogueResult(EndedDefinition, EndedSession, Result);

	if (bBroadcastCompletion)
	{
		OnDialogueEnded.Broadcast(EndedID);
		OnDialogueEndedWithIDNative.Broadcast(EndedID);
		OnDialogueEndedNative.Broadcast();
		OnDialogueEndedForNPCNative.Broadcast(EndedID, EndedNPC);
	}
	if (EndingMode == EDialogueSessionMode::PlayerInteraction)
	{
		OnInteractionMenuChanged.Broadcast();
	}
	OnDialogueModeChanged.Broadcast(EDialogueSessionMode::Story);
	OnDialogueSessionClosedNative.Broadcast();
}

const FDialogueNodeRow* UDialogueSubsystem::GetCurrentNode() const
{
	if (!IsDialogueActive())
	{
		return nullptr;
	}

	return FindNodeRow(CurrentNodeID);
}

TArray<FDialogueChoiceOption> UDialogueSubsystem::GetAvailableChoices() const
{
	const FDialogueNodeRow* CurrentNode = GetCurrentNode();
	if (!CurrentNode || CurrentNode->NodeType != EDialogueNodeType::ChoiceNode)
	{
		return {};
	}

	TArray<FDialogueChoiceOption> Filtered;
	TSet<FName> SeenChoiceIDs;
	for (const FDialogueChoiceOption& Choice : CurrentNode->Choices)
	{
		if (Choice.ChoiceID.IsNone() || Choice.NextNodeID.IsNone())
		{
			UE_LOG(LogDialogueSubsystem, Warning,
				TEXT("GetAvailableChoices: Ignoring a choice with an empty ChoiceID or NextNodeID on node '%s'."),
				*CurrentNodeID.ToString());
			continue;
		}
		if (SeenChoiceIDs.Contains(Choice.ChoiceID))
		{
			UE_LOG(LogDialogueSubsystem, Warning,
				TEXT("GetAvailableChoices: Ignoring duplicate ChoiceID '%s' on node '%s'."),
				*Choice.ChoiceID.ToString(), *CurrentNodeID.ToString());
			continue;
		}
		SeenChoiceIDs.Add(Choice.ChoiceID);

		if (EvaluateConditions(Choice.Conditions))
		{
			Filtered.Add(Choice);
		}
	}
	return Filtered;
}

TArray<FNPCInteractionOption> UDialogueSubsystem::GetAvailableInteractionOptions() const
{
	if (SessionMode != EDialogueSessionMode::PlayerInteraction)
	{
		return {};
	}

	ANPCCharacter* NPC = CurrentDialogueNPC.Get();
	if (!IsValid(NPC))
	{
		return {};
	}

	return EvaluateInteractionOptions(NPC, CurrentInteractionSetID);
}

bool UDialogueSubsystem::EvaluateConditions(const TArray<FDialogueCondition>& Conditions) const
{
	return EvaluateConditionsForNPC(Conditions, CurrentDialogueNPC.Get());
}

bool UDialogueSubsystem::EvaluateConditionsForNPC(const TArray<FDialogueCondition>& Conditions, ANPCCharacter* NPC) const
{
	if (Conditions.Num() == 0)
	{
		return true;
	}

	UClueSubsystem* Clue = ResolveClueSubsystem();
	UStoryWorldStateSubsystem* WorldState = ResolveWorldState();

	for (const FDialogueCondition& Condition : Conditions)
	{
		bool bMet = false;

		switch (Condition.Type)
		{
		case EConditionType::HasClue:
			bMet = Clue && Clue->HasClue(Condition.TargetID);
			break;

		case EConditionType::HasLead:
			bMet = Clue && Clue->HasLeadForCommission(Condition.CommissionID, Condition.TargetID);
			break;

		case EConditionType::HasWorldTag:
		{
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Condition.TargetID, false);
			bMet = WorldState && WorldState->HasTag(Tag);
			break;
		}

		case EConditionType::NamedResult:
			bMet = WorldState && !Condition.TargetID.IsNone()
				&& WorldState->GetNamedResult(Condition.TargetID) == Condition.ExpectedResult;
			break;

		case EConditionType::TrustLevel:
			if (NPC && NPC->NPCInfoComponent)
			{
				const FNPCInfo& Info = NPC->NPCInfoComponent->GetNPCInfo();
				bMet = static_cast<int32>(Info.TrustLevel) >= static_cast<int32>(Condition.RequiredTrust);
			}
			bMet = bMet && NPC;
			break;

		case EConditionType::CommissionState:
			if (NPC && NPC->NPCCommissionComponent)
			{
				bMet = NPC->NPCCommissionComponent->GetCommissionState() == Condition.RequiredCommissionState;
			}
			bMet = bMet && NPC;
			break;

		case EConditionType::HasItem:
			// Item-backed dialogue conditions remain unavailable until an inventory provider is registered.
			bMet = false;
			break;

		default:
			bMet = false;
			break;
		}

		if (Condition.bInvert)
		{
			bMet = !bMet;
		}

		if (!bMet)
		{
			return false;
		}
	}

	return true;
}

const UDataTable* UDialogueSubsystem::ResolveDialogueTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDialogueTableForTesting)
	{
		return DialogueTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadDialogueTable();
}

const UDataTable* UDialogueSubsystem::ResolveInteractionTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseInteractionTableForTesting)
	{
		return InteractionTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadNPCInteractionTable();
}

UClueSubsystem* UDialogueSubsystem::ResolveClueSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (ClueSubsystemForTesting)
	{
		return ClueSubsystemForTesting;
	}
#endif
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UClueSubsystem>() : nullptr;
}

UStoryWorldStateSubsystem* UDialogueSubsystem::ResolveWorldState() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (WorldStateForTesting)
	{
		return WorldStateForTesting;
	}
#endif
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UStoryWorldStateSubsystem>() : nullptr;
}

int32 UDialogueSubsystem::ResolveCurrentStoryDay() const
{
	if (!GetWorld()) return INDEX_NONE;
	const AStoryDirector* Director = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(GetWorld(), AStoryDirector::StaticClass()));
	return Director ? Director->GetCurrentStoryDay() : INDEX_NONE;
}

const FDialogueNodeRow* UDialogueSubsystem::FindNodeRow(const FName NodeID) const
{
	if (ActiveDialogueDefinition)
	{
		const FDialogueNodeDefinition* Definition = ActiveDialogueDefinition->FindNode(NodeID);
		return Definition ? &Definition->Node : nullptr;
	}

	const UDataTable* Table = ResolveDialogueTable();
	if (!Table)
	{
		return nullptr;
	}

	return Table->FindRow<FDialogueNodeRow>(NodeID, TEXT("FindDialogueNode"), false);
}

EDialogueEffectApplyResult UDialogueSubsystem::ApplyCurrentNodeEffects()
{
	if (!ActiveDialogueDefinition)
	{
		return EDialogueEffectApplyResult::Succeeded;
	}
	const FDialogueNodeDefinition* Node = ActiveDialogueDefinition->FindNode(CurrentNodeID);
	if (!Node)
	{
		AbortDialogueSession();
		return EDialogueEffectApplyResult::Failed;
	}

	return ApplyDialogueEffects(Node->Effects);
}

EDialogueEffectApplyResult UDialogueSubsystem::ApplyDialogueEffects(const TArray<FDialogueEffect>& Effects)
{
	for (const FDialogueEffect& Effect : Effects)
	{
		switch (Effect.Type)
		{
		case EDialogueEffectType::GrantClue:
			if (!ResolveClueSubsystem() || !ResolveClueSubsystem()->CollectClueWithContext(
				Effect.TargetID, ResolveCurrentStoryDay(), ActiveDialogueID, Effect.CommissionID))
			{
				UE_LOG(LogDialogueSubsystem, Warning, TEXT("Dialogue effect could not grant clue '%s'."), *Effect.TargetID.ToString());
				AbortDialogueSession();
				return EDialogueEffectApplyResult::Failed;
			}
			break;
		case EDialogueEffectType::UnlockLead:
			if (Effect.CommissionID.IsNone() || !ResolveClueSubsystem()
				|| !ResolveClueSubsystem()->UnlockLead(
					Effect.TargetID, ResolveCurrentStoryDay(), Effect.CommissionID))
			{
				UE_LOG(LogDialogueSubsystem, Warning, TEXT("Dialogue effect could not unlock lead '%s'."), *Effect.TargetID.ToString());
				AbortDialogueSession();
				return EDialogueEffectApplyResult::Failed;
			}
			break;
		case EDialogueEffectType::SetStoryTag:
			if (!Effect.StoryTag.IsValid() || !ResolveWorldState())
			{
				AbortDialogueSession();
				return EDialogueEffectApplyResult::Failed;
			}
			ResolveWorldState()->AddTag(Effect.StoryTag);
			break;
		case EDialogueEffectType::SetNamedResult:
			if (Effect.TargetID.IsNone() || Effect.ValueID.IsNone() || !ResolveWorldState())
			{
				AbortDialogueSession();
				return EDialogueEffectApplyResult::Failed;
			}
			ResolveWorldState()->SetNamedResult(Effect.TargetID, Effect.ValueID);
			break;
		case EDialogueEffectType::OpenCommission:
			if (!Effect.Commission || !ResolveCommissionSubsystem()
				|| !ResolveCommissionSubsystem()->SetPendingDispatchCommissionDefinition(Effect.Commission))
			{
				AbortDialogueSession();
				return EDialogueEffectApplyResult::Failed;
			}
			break;
		case EDialogueEffectType::FinishDialogue:
			{
				TGuardValue<bool> Finishing(bFinishingDialogue, true);
				CloseDialogueSession();
			}
			return EDialogueEffectApplyResult::Finished;
		default:
			AbortDialogueSession();
			return EDialogueEffectApplyResult::Failed;
		}
	}
	return EDialogueEffectApplyResult::Succeeded;
}

TArray<FNPCInteractionOption> UDialogueSubsystem::EvaluateInteractionOptions(ANPCCharacter* NPC, FName InteractionSetID) const
{
	TArray<FNPCInteractionOption> Result;
	bool bDefinitionValid = false;

	if (!IsValid(NPC))
	{
		return Result;
	}

	// Compatibility: if no InteractionSetID but an old InteractionDialogueTreeID exists, build a simple menu
	if (InteractionSetID.IsNone())
	{
		UNPCDialogueComponent* DialogueComp = NPC->NPCDialogueComponent;
		const FName OldTreeID = DialogueComp ? DialogueComp->GetInteractionDialogueTreeID() : NAME_None;
		if (!OldTreeID.IsNone())
		{
			bDefinitionValid = true;
			FNPCInteractionOption AskOption;
			AskOption.OptionID = TEXT("Compat.Ask");
			AskOption.OptionText = FText::FromString(TEXT("询问"));
			AskOption.ActionType = ENPCInteractionActionType::StartDialogue;
			AskOption.DialogueTreeID = OldTreeID;
			AskOption.bReturnToMenu = true;
			Result.Add(AskOption);
		}
	}
	else
	{
		const UDataTable* Table = ResolveInteractionTable();
		if (!Table || Table->GetRowStruct() != FNPCInteractionSetRow::StaticStruct())
		{
			UE_LOG(LogDialogueSubsystem, Warning,
				TEXT("EvaluateInteractionOptions: Interaction table is missing or has the wrong row type."));
			return Result;
		}

		const FNPCInteractionSetRow* SetRow = Table->FindRow<FNPCInteractionSetRow>(
			InteractionSetID, TEXT("EvaluateInteractionOptions"), false);
		if (!SetRow)
		{
			UE_LOG(LogDialogueSubsystem, Warning,
				TEXT("EvaluateInteractionOptions: InteractionSetID '%s' was not found."),
				*InteractionSetID.ToString());
			return Result;
		}

		bDefinitionValid = true;
		TSet<FName> SeenOptionIDs;
		for (const FNPCInteractionOption& Option : SetRow->Options)
		{
			if (Option.OptionID.IsNone())
			{
				UE_LOG(LogDialogueSubsystem, Warning,
					TEXT("EvaluateInteractionOptions: Ignoring an option with an empty OptionID in set '%s'."),
					*InteractionSetID.ToString());
				continue;
			}
			if (SeenOptionIDs.Contains(Option.OptionID))
			{
				UE_LOG(LogDialogueSubsystem, Warning,
					TEXT("EvaluateInteractionOptions: Ignoring duplicate OptionID '%s' in set '%s'."),
					*Option.OptionID.ToString(), *InteractionSetID.ToString());
				continue;
			}
			SeenOptionIDs.Add(Option.OptionID);

			if (Option.ActionType == ENPCInteractionActionType::StartDialogue && Option.DialogueTreeID.IsNone())
			{
				UE_LOG(LogDialogueSubsystem, Warning,
					TEXT("EvaluateInteractionOptions: Ignoring StartDialogue option '%s' without a DialogueTreeID."),
					*Option.OptionID.ToString());
				continue;
			}
			if (Option.ActionType == ENPCInteractionActionType::OpenCommission &&
				(!OnSpecialInteractionRequested.IsBound() ||
				 !ResolveCommissionSubsystem() ||
				 !ResolveCommissionSubsystem()->CanOpenPendingCommissionForNPC(NPC)))
			{
				continue;
			}
			if (!EvaluateConditionsForNPC(Option.Conditions, NPC))
			{
				continue;
			}

			Result.Add(Option);
		}
	}

	if (!bDefinitionValid)
	{
		return Result;
	}

	// Auto-append Exit if none is explicitly configured
	bool bHasExit = false;
	for (const FNPCInteractionOption& Opt : Result)
	{
		if (Opt.ActionType == ENPCInteractionActionType::Exit)
		{
			bHasExit = true;
			break;
		}
	}
	if (!bHasExit)
	{
		FNPCInteractionOption ExitOption;
		ExitOption.OptionID = TEXT("Exit");
		ExitOption.OptionText = FText::FromString(TEXT("离开"));
		ExitOption.ActionType = ENPCInteractionActionType::Exit;
		Result.Add(ExitOption);
	}

	return Result;
}

#if WITH_DEV_AUTOMATION_TESTS
void UDialogueSubsystem::SetDialogueTableForTesting(UDataTable* InTable)
{
	bUseDialogueTableForTesting = true;
	DialogueTableForTesting = InTable;
}

void UDialogueSubsystem::SetInteractionTableForTesting(UDataTable* InTable)
{
	bUseInteractionTableForTesting = true;
	InteractionTableForTesting = InTable;
}

void UDialogueSubsystem::SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem)
{
	ClueSubsystemForTesting = InClueSubsystem;
}

void UDialogueSubsystem::SetWorldStateForTesting(UStoryWorldStateSubsystem* InState)
{
	WorldStateForTesting = InState;
}

void UDialogueSubsystem::SetCommissionSubsystemForTesting(UCommissionSubsystem* InCommissionSubsystem)
{
	CommissionSubsystemForTesting = InCommissionSubsystem;
}
#endif

UCommissionSubsystem* UDialogueSubsystem::ResolveCommissionSubsystem() const
{
	if (CommissionSubsystemForTesting)
	{
		return CommissionSubsystemForTesting;
	}
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UCommissionSubsystem>();
	}
	return nullptr;
}
