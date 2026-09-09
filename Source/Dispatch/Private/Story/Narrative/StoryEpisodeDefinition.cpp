#include "Story/Narrative/StoryEpisodeDefinition.h"

#include "Story/Narrative/NarrativeRuleEvaluator.h"
#include "Story/Narrative/NarrativeDataContract.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
FString EpisodeDescription(const UStoryEpisodeDefinition& Episode)
{
	return FString::Printf(
		TEXT("Episode '%s' (%s)"),
		Episode.EpisodeID.IsNone() ? TEXT("<none>") : *Episode.EpisodeID.ToString(),
		*Episode.GetPathName());
}

FString TransitionDescription(const FNarrativeTransitionDefinition& Transition, const int32 Index)
{
	return Transition.TransitionID.IsNone()
		? FString::Printf(TEXT("transition at index %d"), Index)
		: FString::Printf(TEXT("transition '%s'"), *Transition.TransitionID.ToString());
}
}

const FNarrativeNodeDefinition* UStoryEpisodeDefinition::FindNode(const FName NodeID) const
{
	if (NodeID.IsNone())
	{
		return nullptr;
	}

	return Nodes.FindByPredicate(
		[NodeID](const FNarrativeNodeDefinition& Node)
		{
			return Node.NodeID == NodeID;
		});
}

FName UStoryEpisodeDefinition::ResolveEntryNodeID(const FName EntryID) const
{
	const FName ResolvedNodeID = EntryID.IsNone()
		? DefaultEntryID
		: NamedEntries.FindRef(EntryID);
	return FindNode(ResolvedNodeID) != nullptr ? ResolvedNodeID : NAME_None;
}

const FNarrativeEpisodeExitDefinition* UStoryEpisodeDefinition::SelectExit(
	const FName RequestedExitID,
	const FNarrativeFactLedger& Ledger) const
{
	if (!RequestedExitID.IsNone())
	{
		return Exits.FindByPredicate(
			[RequestedExitID](const FNarrativeEpisodeExitDefinition& Exit)
			{
				return Exit.ExitID == RequestedExitID;
			});
	}

	const FNarrativeEpisodeExitDefinition* BestMatch = nullptr;
	const FNarrativeEpisodeExitDefinition* DefaultExit = nullptr;
	bool bHasMultipleDefaults = false;
	for (const FNarrativeEpisodeExitDefinition& Exit : Exits)
	{
		if (Exit.bDefault)
		{
			if (DefaultExit != nullptr)
			{
				bHasMultipleDefaults = true;
			}
			else
			{
				DefaultExit = &Exit;
			}
			continue;
		}

		const bool bMatches = Exit.ConditionAlternatives.IsEmpty()
			|| FNarrativeRuleEvaluator::MatchesAnySet(Exit.ConditionAlternatives, Ledger);
		if (bMatches && (BestMatch == nullptr || Exit.Priority > BestMatch->Priority))
		{
			BestMatch = &Exit;
		}
	}

	if (BestMatch != nullptr)
	{
		return BestMatch;
	}
	return bHasMultipleDefaults ? nullptr : DefaultExit;
}

bool UStoryEpisodeDefinition::ValidateDefinition(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	const FString AssetDescription = EpisodeDescription(*this);
	const auto AddError = [&OutErrors, &AssetDescription](const FString& Message)
	{
		OutErrors.Add(FText::FromString(FString::Printf(TEXT("%s: %s"), *AssetDescription, *Message)));
	};
	const auto ValidateConditions = [&AddError](
		const TArray<FNarrativeConditionSet>& Alternatives,
		const FString& Context)
	{
		for (int32 SetIndex = 0; SetIndex < Alternatives.Num(); ++SetIndex)
		{
			for (int32 ConditionIndex = 0; ConditionIndex < Alternatives[SetIndex].AllConditions.Num(); ++ConditionIndex)
			{
				FText ValidationError;
				if (!FNarrativeRuleEvaluator::ValidateCondition(
					Alternatives[SetIndex].AllConditions[ConditionIndex],
					ValidationError))
				{
					AddError(FString::Printf(
						TEXT("%s condition set %d condition %d is invalid: %s"),
						*Context,
						SetIndex,
						ConditionIndex,
						*ValidationError.ToString()));
				}
			}
		}
	};
	const auto ValidateEffects = [&AddError](
		const TArray<FNarrativeEffect>& Effects,
		const FString& Context)
	{
		for (int32 EffectIndex = 0; EffectIndex < Effects.Num(); ++EffectIndex)
		{
			FText ValidationError;
			if (!FNarrativeRuleEvaluator::ValidateEffect(Effects[EffectIndex], ValidationError))
			{
				AddError(FString::Printf(
					TEXT("%s effect %d is invalid: %s"),
					*Context,
					EffectIndex,
					*ValidationError.ToString()));
			}
		}
	};

	if (EpisodeID.IsNone())
	{
		AddError(TEXT("EpisodeID is empty."));
	}
	if (DayNumber < 0) AddError(TEXT("DayNumber cannot be negative (0 means no day restriction)."));
	TSet<FName> TriggerIDs;
	for (const FNarrativeTriggerDefinition& Trigger : Triggers)
	{
		const FString Location = TEXT("Trigger '") + Trigger.RuleID.ToString() + TEXT("'");
		if (Trigger.RuleID.IsNone() || TriggerIDs.Contains(Trigger.RuleID)) AddError(Location + TEXT(" has an empty or duplicate RuleID."));
		TriggerIDs.Add(Trigger.RuleID);
		if (!Trigger.EventKey.IsValid() || IsRuntimeOwnedStoryFactType(Trigger.EventKey.Type)) AddError(Location + TEXT(" has an invalid external EventKey."));
		if (Trigger.DayNumber < 0) AddError(Location + TEXT(" has a negative day."));
		if (static_cast<uint8>(Trigger.Repeat) > static_cast<uint8>(ENarrativeTriggerRepeat::OncePerInstance)) AddError(Location + TEXT(" has unknown repeat policy."));
		ValidateConditions(Trigger.ConditionAlternatives, Location);
		ValidateEffects(Trigger.Effects, Location);
	}

	TMap<FName, int32> NodeIndices;
	for (int32 NodeIndex = 0; NodeIndex < Nodes.Num(); ++NodeIndex)
	{
		const FNarrativeNodeDefinition& Node = Nodes[NodeIndex];
		if (Node.NodeID.IsNone())
		{
			AddError(FString::Printf(TEXT("Node at index %d has an empty NodeID."), NodeIndex));
			continue;
		}
		if (const int32* ExistingIndex = NodeIndices.Find(Node.NodeID))
		{
			AddError(FString::Printf(
				TEXT("Node '%s' duplicates the NodeID at index %d (duplicate index %d)."),
				*Node.NodeID.ToString(), *ExistingIndex, NodeIndex));
			continue;
		}
		NodeIndices.Add(Node.NodeID, NodeIndex);
	}

	if (DefaultEntryID.IsNone())
	{
		AddError(TEXT("DefaultEntryID is empty."));
	}
	else if (!NodeIndices.Contains(DefaultEntryID))
	{
		AddError(FString::Printf(
			TEXT("Default entry '%s' references a missing node."),
			*DefaultEntryID.ToString()));
	}

	for (const TPair<FName, FName>& NamedEntry : NamedEntries)
	{
		if (NamedEntry.Key.IsNone())
		{
			AddError(TEXT("A named entry has an empty entry key."));
		}
		if (NamedEntry.Value.IsNone() || !NodeIndices.Contains(NamedEntry.Value))
		{
			AddError(FString::Printf(
				TEXT("Named entry '%s' references missing node '%s'."),
				*NamedEntry.Key.ToString(),
				NamedEntry.Value.IsNone() ? TEXT("<none>") : *NamedEntry.Value.ToString()));
		}
	}

	for (const FNarrativeNodeDefinition& Node : Nodes)
	{
		const FString NodeDescription = FString::Printf(TEXT("Node '%s'"), *Node.NodeID.ToString());
		FText ActionError;
		if (!FNarrativeDataContract::ValidateAction(Node.Action, ActionError))
			AddError(NodeDescription + TEXT(" Action: ") + ActionError.ToString());
		ValidateConditions(Node.EntryConditionAlternatives, NodeDescription + TEXT(" entry"));
		ValidateEffects(Node.EntryEffects, NodeDescription + TEXT(" entry"));
		ValidateEffects(Node.CompletionEffects, NodeDescription + TEXT(" completion"));
		int32 DefaultTransitionCount = 0;
		FString FirstDefaultDescription;
		TSet<FName> TransitionIDs;
		for (int32 TransitionIndex = 0; TransitionIndex < Node.Transitions.Num(); ++TransitionIndex)
		{
			const FNarrativeTransitionDefinition& Transition = Node.Transitions[TransitionIndex];
			const FString Description = TransitionDescription(Transition, TransitionIndex);
			if (Transition.TransitionID.IsNone() || TransitionIDs.Contains(Transition.TransitionID))
				AddError(NodeDescription + TEXT(" ") + Description + TEXT(" has an empty or duplicate TransitionID."));
			TransitionIDs.Add(Transition.TransitionID);
			if (Transition.bDefault && !Transition.ConditionAlternatives.IsEmpty())
				AddError(NodeDescription + TEXT(" ") + Description + TEXT(" default branch must not contain ignored conditions."));
			ValidateConditions(
				Transition.ConditionAlternatives,
				FString::Printf(TEXT("Node '%s' %s"), *Node.NodeID.ToString(), *Description));
			if (Transition.bDefault)
			{
				++DefaultTransitionCount;
				if (DefaultTransitionCount == 1)
				{
					FirstDefaultDescription = Description;
				}
				else
				{
					AddError(FString::Printf(
						TEXT("Node '%s' has multiple default transitions: %s and %s."),
						*Node.NodeID.ToString(), *FirstDefaultDescription, *Description));
				}
			}

			if (Transition.NextNodeID.IsNone() || !NodeIndices.Contains(Transition.NextNodeID))
			{
				AddError(FString::Printf(
					TEXT("Node '%s' %s references missing target node '%s'."),
					*Node.NodeID.ToString(),
					*Description,
					Transition.NextNodeID.IsNone() ? TEXT("<none>") : *Transition.NextNodeID.ToString()));
			}
		}

		if (!Node.FailureNodeID.IsNone() && !NodeIndices.Contains(Node.FailureNodeID))
		{
			AddError(FString::Printf(
				TEXT("Node '%s' failure edge references missing target node '%s'."),
				*Node.NodeID.ToString(), *Node.FailureNodeID.ToString()));
		}
		if (Node.Action.Type != ENarrativeActionType::CompleteEpisode
			&& Node.Transitions.IsEmpty()
			&& Node.FailureNodeID.IsNone())
		{
			AddError(FString::Printf(
				TEXT("Non-completion node '%s' has no transition or failure exit."),
				*Node.NodeID.ToString()));
		}
	}

	TSet<FName> ExitIDs;
	int32 DefaultExitCount = 0;
	FName FirstDefaultExitID = NAME_None;
	for (int32 ExitIndex = 0; ExitIndex < Exits.Num(); ++ExitIndex)
	{
		const FNarrativeEpisodeExitDefinition& Exit = Exits[ExitIndex];
		const FString ExitDescription = Exit.ExitID.IsNone()
			? FString::Printf(TEXT("Episode exit at index %d"), ExitIndex)
			: FString::Printf(TEXT("Episode exit '%s'"), *Exit.ExitID.ToString());
		ValidateConditions(Exit.ConditionAlternatives, ExitDescription);
		if (Exit.bDefault && !Exit.ConditionAlternatives.IsEmpty())
			AddError(ExitDescription + TEXT(" default exit must not contain ignored conditions."));
		if (Exit.NextEpisode == nullptr && !Exit.NextEntryID.IsNone())
			AddError(ExitDescription + TEXT(" NextEntryID requires a NextEpisode."));
		ValidateEffects(Exit.Effects, ExitDescription);
		if (Exit.ExitID.IsNone())
		{
			AddError(FString::Printf(TEXT("Episode exit at index %d has an empty ExitID."), ExitIndex));
		}
		else if (ExitIDs.Contains(Exit.ExitID))
		{
			AddError(FString::Printf(TEXT("Episode exit '%s' has a duplicate ExitID."), *Exit.ExitID.ToString()));
		}
		else
		{
			ExitIDs.Add(Exit.ExitID);
		}

		if (Exit.bDefault)
		{
			++DefaultExitCount;
			if (DefaultExitCount == 1)
			{
				FirstDefaultExitID = Exit.ExitID;
			}
			else
			{
				AddError(FString::Printf(
					TEXT("Episode exits '%s' and '%s' are both marked default."),
					*FirstDefaultExitID.ToString(), *Exit.ExitID.ToString()));
			}
		}

		if (Exit.NextEpisode != nullptr
			&& Exit.NextEpisode->ResolveEntryNodeID(Exit.NextEntryID).IsNone())
		{
			AddError(FString::Printf(
				TEXT("Episode exit '%s' targets %s through invalid named entry '%s'."),
				*Exit.ExitID.ToString(),
				*EpisodeDescription(*Exit.NextEpisode),
				Exit.NextEntryID.IsNone() ? TEXT("<default>") : *Exit.NextEntryID.ToString()));
		}
	}

	for (const FNarrativeNodeDefinition& Node : Nodes)
	{
		if (Node.Action.Type != ENarrativeActionType::CompleteEpisode)
		{
			continue;
		}
		if (!Node.Action.ContextID.IsNone() && !ExitIDs.Contains(Node.Action.ContextID))
		{
			AddError(FString::Printf(
				TEXT("CompleteEpisode node '%s' requests missing episode exit '%s'."),
				*Node.NodeID.ToString(), *Node.Action.ContextID.ToString()));
		}
		else if (Node.Action.ContextID.IsNone() && DefaultExitCount != 1)
		{
			AddError(FString::Printf(
				TEXT("CompleteEpisode node '%s' does not request an exit and requires exactly one default episode exit."),
				*Node.NodeID.ToString()));
		}
	}

	TSet<FName> ReachableNodeIDs;
	TArray<FName> PendingNodeIDs;
	if (NodeIndices.Contains(DefaultEntryID))
	{
		PendingNodeIDs.Add(DefaultEntryID);
	}
	for (const TPair<FName, FName>& NamedEntry : NamedEntries)
	{
		if (NodeIndices.Contains(NamedEntry.Value))
		{
			PendingNodeIDs.Add(NamedEntry.Value);
		}
	}
	while (!PendingNodeIDs.IsEmpty())
	{
		const FName NodeID = PendingNodeIDs.Pop(EAllowShrinking::No);
		if (ReachableNodeIDs.Contains(NodeID))
		{
			continue;
		}
		ReachableNodeIDs.Add(NodeID);
		const int32* NodeIndex = NodeIndices.Find(NodeID);
		if (NodeIndex == nullptr)
		{
			continue;
		}
		const FNarrativeNodeDefinition& Node = Nodes[*NodeIndex];
		for (const FNarrativeTransitionDefinition& Transition : Node.Transitions)
		{
			if (NodeIndices.Contains(Transition.NextNodeID))
			{
				PendingNodeIDs.Add(Transition.NextNodeID);
			}
		}
		if (NodeIndices.Contains(Node.FailureNodeID))
		{
			PendingNodeIDs.Add(Node.FailureNodeID);
		}
	}
	for (const FNarrativeNodeDefinition& Node : Nodes)
	{
		if (!Node.NodeID.IsNone() && !ReachableNodeIDs.Contains(Node.NodeID))
		{
			AddError(FString::Printf(
				TEXT("Node '%s' is unreachable from the default and named entries."),
				*Node.NodeID.ToString()));
		}
	}

	TMap<FName, uint8> VisitState;
	TSet<FString> ReportedCycleEdges;
	TFunction<void(FName)> VisitNoneNode = [&](const FName NodeID)
	{
		VisitState.Add(NodeID, 1);
		const int32* NodeIndex = NodeIndices.Find(NodeID);
		if (NodeIndex == nullptr)
		{
			VisitState.Add(NodeID, 2);
			return;
		}
		const FNarrativeNodeDefinition& Node = Nodes[*NodeIndex];
		const auto VisitEdge = [&](const FName TargetNodeID, const FString& EdgeDescription)
		{
			const int32* TargetIndex = NodeIndices.Find(TargetNodeID);
			if (TargetIndex == nullptr
				|| Nodes[*TargetIndex].Action.Type != ENarrativeActionType::None
				|| !ReachableNodeIDs.Contains(TargetNodeID))
			{
				return;
			}
			const uint8 TargetState = VisitState.FindRef(TargetNodeID);
			if (TargetState == 1)
			{
				const FString CycleKey = NodeID.ToString() + TEXT("|") + EdgeDescription;
				if (!ReportedCycleEdges.Contains(CycleKey))
				{
					ReportedCycleEdges.Add(CycleKey);
					AddError(FString::Printf(
						TEXT("Synchronous None-action cycle: node '%s' %s immediately revisits node '%s'."),
						*NodeID.ToString(), *EdgeDescription, *TargetNodeID.ToString()));
				}
			}
			else if (TargetState == 0)
			{
				VisitNoneNode(TargetNodeID);
			}
		};
		for (int32 TransitionIndex = 0; TransitionIndex < Node.Transitions.Num(); ++TransitionIndex)
		{
			VisitEdge(
				Node.Transitions[TransitionIndex].NextNodeID,
				TransitionDescription(Node.Transitions[TransitionIndex], TransitionIndex));
		}
		if (!Node.FailureNodeID.IsNone())
		{
			VisitEdge(Node.FailureNodeID, TEXT("failure edge"));
		}
		VisitState.Add(NodeID, 2);
	};
	for (const FNarrativeNodeDefinition& Node : Nodes)
	{
		if (Node.Action.Type == ENarrativeActionType::None
			&& ReachableNodeIDs.Contains(Node.NodeID)
			&& VisitState.FindRef(Node.NodeID) == 0)
		{
			VisitNoneNode(Node.NodeID);
		}
	}

	return OutErrors.IsEmpty();
}

#if WITH_EDITOR
EDataValidationResult UStoryEpisodeDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	TArray<FText> Errors;
	if (!ValidateDefinition(Errors))
	{
		for (const FText& Error : Errors)
		{
			Context.AddError(Error);
		}
		return EDataValidationResult::Invalid;
	}
	return ParentResult == EDataValidationResult::Invalid
		? EDataValidationResult::Invalid
		: EDataValidationResult::Valid;
}
#endif
