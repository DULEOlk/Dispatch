#include "Quest/DialogueDefinition.h"

#include "Commission/CommissionDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FName UDialogueDefinition::GetStoryContentID() const
{
	return DialogueID;
}

FText UDialogueDefinition::GetStoryContentDisplayName() const
{
	return FText::FromName(DialogueID);
}

EStoryContentType UDialogueDefinition::GetStoryContentType() const
{
	return EStoryContentType::Dialogue;
}

void UDialogueDefinition::GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
{
	OutReferences.Reset();
	TArray<FStoryContentReference> References;
	GetDirectStoryContentReferenceDetails(References);
	for (const FStoryContentReference& Reference : References)
	{
		OutReferences.AddUnique(Reference.Reference);
	}
}

void UDialogueDefinition::GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const
{
	OutReferences.Reset();
	for (int32 NodeIndex = 0; NodeIndex < Nodes.Num(); ++NodeIndex)
	{
		const FDialogueNodeDefinition& Node = Nodes[NodeIndex];
		const auto AddCommissionReferences = [&OutReferences, NodeIndex](
			const TArray<FDialogueEffect>& Effects, const FString& ContainerPath)
		{
			for (int32 EffectIndex = 0; EffectIndex < Effects.Num(); ++EffectIndex)
			{
				const FDialogueEffect& Effect = Effects[EffectIndex];
				if (Effect.Type == EDialogueEffectType::OpenCommission && Effect.Commission)
				{
					OutReferences.Add({
						FString::Printf(TEXT("Nodes[%d].%s[%d].Commission"), NodeIndex, *ContainerPath, EffectIndex),
						TSoftObjectPtr<UObject>(Effect.Commission.Get())});
				}
			}
		};
		AddCommissionReferences(Node.Effects, TEXT("Effects"));
		for (int32 ChoiceIndex = 0; ChoiceIndex < Node.Node.Choices.Num(); ++ChoiceIndex)
		{
			AddCommissionReferences(
				Node.Node.Choices[ChoiceIndex].Effects,
				FString::Printf(TEXT("Node.Choices[%d].Effects"), ChoiceIndex));
		}
	}
}

bool UDialogueDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	FString Error;
	if (ValidateDefinition(Error))
	{
		return true;
	}

	OutErrors.Add(FText::FromString(Error));
	return false;
}

const FDialogueNodeDefinition* UDialogueDefinition::FindNode(const FName NodeID) const
{
	return Nodes.FindByPredicate([NodeID](const FDialogueNodeDefinition& Node)
	{
		return Node.NodeID == NodeID;
	});
}

bool UDialogueDefinition::ValidateDefinition(FString& OutError) const
{
	OutError.Reset();
	if (DialogueID.IsNone() || StartNodeID.IsNone() || Nodes.IsEmpty())
	{
		OutError = TEXT("DialogueID, StartNodeID, and Nodes are required.");
		return false;
	}

	TSet<FName> NodeIDs;
	for (const FDialogueNodeDefinition& Definition : Nodes)
	{
		if (Definition.NodeID.IsNone() || NodeIDs.Contains(Definition.NodeID))
		{
			OutError = Definition.NodeID.IsNone()
				? TEXT("A dialogue node has an empty NodeID.")
				: FString::Printf(TEXT("Duplicate NodeID '%s'."), *Definition.NodeID.ToString());
			return false;
		}
		NodeIDs.Add(Definition.NodeID);
	}
	if (!NodeIDs.Contains(StartNodeID))
	{
		OutError = TEXT("StartNodeID does not resolve to a node.");
		return false;
	}
	auto ValidateCondition = [&OutError](const FDialogueCondition& Condition, const FName NodeID)
	{
		const bool bValid = [&Condition]()
		{
			switch (Condition.Type)
			{
			case EConditionType::HasClue:
			case EConditionType::HasWorldTag:
			case EConditionType::HasItem:
				return !Condition.TargetID.IsNone();
			case EConditionType::HasLead:
				return !Condition.TargetID.IsNone() && !Condition.CommissionID.IsNone();
			case EConditionType::NamedResult:
				return !Condition.TargetID.IsNone() && !Condition.ExpectedResult.IsNone();
			case EConditionType::CommissionState:
			case EConditionType::TrustLevel:
				return true;
			default:
				return false;
			}
		}();
		if (!bValid)
		{
			OutError = FString::Printf(TEXT("Node '%s' has an incomplete condition."), *NodeID.ToString());
		}
		return bValid;
	};
	auto ValidateEffect = [&OutError](const FDialogueEffect& Effect, const FName NodeID)
	{
		const bool bValid = [&Effect]()
		{
			switch (Effect.Type)
			{
			case EDialogueEffectType::GrantClue: return !Effect.TargetID.IsNone();
			case EDialogueEffectType::UnlockLead: return !Effect.TargetID.IsNone() && !Effect.CommissionID.IsNone();
			case EDialogueEffectType::SetStoryTag: return Effect.StoryTag.IsValid();
			case EDialogueEffectType::SetNamedResult: return !Effect.TargetID.IsNone() && !Effect.ValueID.IsNone();
			case EDialogueEffectType::OpenCommission: return IsValid(Effect.Commission.Get());
			case EDialogueEffectType::FinishDialogue: return true;
			default: return false;
			}
		}();
		if (!bValid)
		{
			OutError = FString::Printf(TEXT("Node '%s' has an incomplete effect."), *NodeID.ToString());
		}
		return bValid;
	};

	for (const FDialogueNodeDefinition& Definition : Nodes)
	{
		const FDialogueNodeRow& Node = Definition.Node;
		for (const FDialogueCondition& Condition : Node.EntryConditions)
		{
			if (!ValidateCondition(Condition, Definition.NodeID)) return false;
		}
		for (const FDialogueEffect& Effect : Definition.Effects)
		{
			if (!ValidateEffect(Effect, Definition.NodeID)) return false;
		}
		if (Node.NodeType == EDialogueNodeType::LineNode || Node.NodeType == EDialogueNodeType::ClueNode)
		{
			if (Node.NextNodeID.IsNone() || !NodeIDs.Contains(Node.NextNodeID))
			{
				OutError = FString::Printf(TEXT("Node '%s' has a broken NextNodeID."), *Definition.NodeID.ToString());
				return false;
			}
		}
		else if (Node.NodeType == EDialogueNodeType::ChoiceNode)
		{
			if (Node.Choices.IsEmpty())
			{
				OutError = FString::Printf(TEXT("Choice node '%s' has no choices."), *Definition.NodeID.ToString());
				return false;
			}
			TSet<FName> ChoiceIDs;
			bool bHasDefaultChoice = false;
			for (const FDialogueChoiceOption& Choice : Node.Choices)
			{
				if (Choice.ChoiceID.IsNone() || ChoiceIDs.Contains(Choice.ChoiceID)
					|| Choice.NextNodeID.IsNone() || !NodeIDs.Contains(Choice.NextNodeID))
				{
					OutError = FString::Printf(TEXT("Choice node '%s' has an invalid choice."), *Definition.NodeID.ToString());
					return false;
				}
				ChoiceIDs.Add(Choice.ChoiceID);
				for (const FDialogueCondition& Condition : Choice.Conditions)
				{
					if (!ValidateCondition(Condition, Definition.NodeID)) return false;
				}
				for (const FDialogueEffect& Effect : Choice.Effects)
				{
					if (!ValidateEffect(Effect, Definition.NodeID)) return false;
				}
				bHasDefaultChoice |= Choice.Conditions.IsEmpty();
			}
			if (!bHasDefaultChoice)
			{
				OutError = FString::Printf(TEXT("Choice node '%s' needs an unconditional choice."), *Definition.NodeID.ToString());
				return false;
			}
		}
	}

	TSet<FName> Visited;
	TArray<FName> Pending = {StartNodeID};
	bool bReachedExit = false;
	while (!Pending.IsEmpty())
	{
		const FName NodeID = Pending.Pop(EAllowShrinking::No);
		if (Visited.Contains(NodeID))
		{
			continue;
		}
		Visited.Add(NodeID);
		const FDialogueNodeDefinition* Definition = FindNode(NodeID);
		if (!Definition)
		{
			continue;
		}
		if (Definition->Node.NodeType == EDialogueNodeType::ExitNode)
		{
			bReachedExit = true;
			continue;
		}
		if (Definition->Node.NodeType == EDialogueNodeType::ChoiceNode)
		{
			for (const FDialogueChoiceOption& Choice : Definition->Node.Choices)
			{
				Pending.Add(Choice.NextNodeID);
			}
		}
		else
		{
			Pending.Add(Definition->Node.NextNodeID);
		}
	}

	if (!bReachedExit)
	{
		OutError = TEXT("No Exit node is reachable from StartNodeID.");
		return false;
	}
	return true;
}

#if WITH_EDITOR
EDataValidationResult UDialogueDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateDefinition(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return ParentResult == EDataValidationResult::Invalid
		? EDataValidationResult::Invalid
		: EDataValidationResult::Valid;
}
#endif
