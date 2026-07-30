#include "Quest/DialogueSubsystem.h"

#include "Characters/NPCCharacter.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameplayTagContainer.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"

bool UDialogueSubsystem::StartDialogue(const FName DialogueTreeID)
{
	if (DialogueTreeID.IsNone())
	{
		return false;
	}

	if (IsDialogueActive())
	{
		EndDialogue();
	}

	const UDataTable* Table = ResolveDialogueTable();
	if (!Table)
	{
		UE_LOG(LogTemp, Warning, TEXT("StartDialogue: Dialogue table not configured."));
		return false;
	}

	const FDialogueNodeRow* RootNode = Table->FindRow<FDialogueNodeRow>(DialogueTreeID, TEXT("StartDialogue"), false);
	if (!RootNode)
	{
		UE_LOG(LogTemp, Warning, TEXT("StartDialogue: Dialogue tree '%s' not found."), *DialogueTreeID.ToString());
		return false;
	}

	ActiveDialogueID = DialogueTreeID;
	CurrentNodeID = DialogueTreeID;
	OnDialogueNodeStarted.Broadcast(CurrentNodeID, *RootNode);

	if (RootNode->NodeType == EDialogueNodeType::LineNode && !RootNode->NextNodeID.IsNone())
	{
		const FDialogueNodeRow* NextNode = FindNodeRow(RootNode->NextNodeID);
		if (NextNode)
		{
			CurrentNodeID = RootNode->NextNodeID;
			OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
		}
	}

	return true;
}

bool UDialogueSubsystem::AdvanceDialogue(const int32 ChoiceIndex)
{
	if (!IsDialogueActive())
	{
		return false;
	}

	const FDialogueNodeRow* CurrentNode = GetCurrentNode();
	if (!CurrentNode)
	{
		EndDialogue();
		return false;
	}

	FName NextNodeID;
	switch (CurrentNode->NodeType)
	{
	case EDialogueNodeType::LineNode:
	case EDialogueNodeType::ClueNode:
		NextNodeID = CurrentNode->NextNodeID;
		break;
	case EDialogueNodeType::ChoiceNode:
		if (CurrentNode->Choices.IsValidIndex(ChoiceIndex))
		{
			NextNodeID = CurrentNode->Choices[ChoiceIndex].NextNodeID;
		}
		break;
	case EDialogueNodeType::ExitNode:
		EndDialogue();
		return false;
	}

	if (NextNodeID.IsNone())
	{
		EndDialogue();
		return false;
	}

	const FDialogueNodeRow* NextNode = FindNodeRow(NextNodeID);
	if (!NextNode)
	{
		UE_LOG(LogTemp, Warning, TEXT("AdvanceDialogue: Next node '%s' not found."), *NextNodeID.ToString());
		EndDialogue();
		return false;
	}

	if (!EvaluateConditions(NextNode->EntryConditions))
	{
		UE_LOG(LogTemp, Warning, TEXT("AdvanceDialogue: Node '%s' conditions not met, skipping."), *NextNodeID.ToString());
		EndDialogue();
		return false;
	}

	CurrentNodeID = NextNodeID;

	if (NextNode->NodeType == EDialogueNodeType::ExitNode)
	{
		OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
		EndDialogue();
		return true;
	}

	OnDialogueNodeStarted.Broadcast(CurrentNodeID, *NextNode);
	return true;
}

void UDialogueSubsystem::EndDialogue()
{
	if (!IsDialogueActive())
	{
		return;
	}

	const FName EndedID = ActiveDialogueID;
	ActiveDialogueID = NAME_None;
	CurrentNodeID = NAME_None;

	OnDialogueEnded.Broadcast(EndedID);
	OnDialogueEndedNative.Broadcast();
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

	return CurrentNode->Choices;
}

bool UDialogueSubsystem::EvaluateConditions(const TArray<FDialogueCondition>& Conditions) const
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
		case EConditionType::CommissionState:
		case EConditionType::HasItem:
			bMet = true;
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

const FDialogueNodeRow* UDialogueSubsystem::FindNodeRow(const FName NodeID) const
{
	const UDataTable* Table = ResolveDialogueTable();
	if (!Table)
	{
		return nullptr;
	}

	return Table->FindRow<FDialogueNodeRow>(NodeID, TEXT("FindDialogueNode"), false);
}

#if WITH_DEV_AUTOMATION_TESTS
void UDialogueSubsystem::SetDialogueTableForTesting(UDataTable* InTable)
{
	bUseDialogueTableForTesting = true;
	DialogueTableForTesting = InTable;
}

void UDialogueSubsystem::SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem)
{
	ClueSubsystemForTesting = InClueSubsystem;
}

void UDialogueSubsystem::SetWorldStateForTesting(UStoryWorldStateSubsystem* InState)
{
	WorldStateForTesting = InState;
}
#endif
