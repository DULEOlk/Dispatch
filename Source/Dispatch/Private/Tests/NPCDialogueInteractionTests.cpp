#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/NPCCharacter.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "NPC/NPCInteractionTypes.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/DialogueScreenWidget.h"

namespace Dispatch::DialogueInteractionTests
{
struct FFixture
{
	UWorld* World = nullptr;
	ANPCCharacter* NPC = nullptr;
	UDialogueSubsystem* Dialogue = nullptr;
	UDataTable* DialogueTable = nullptr;
	UDataTable* InteractionTable = nullptr;

	FFixture()
	{
		FAutomationEditorCommonUtils::CreateNewMap();
		World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		NPC = World ? World->SpawnActor<ANPCCharacter>() : nullptr;
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		Dialogue = NewObject<UDialogueSubsystem>(GameInstance);
		DialogueTable = NewObject<UDataTable>();
		DialogueTable->RowStruct = FDialogueNodeRow::StaticStruct();
		InteractionTable = NewObject<UDataTable>();
		InteractionTable->RowStruct = FNPCInteractionSetRow::StaticStruct();
		Dialogue->SetDialogueTableForTesting(DialogueTable);
		Dialogue->SetInteractionTableForTesting(InteractionTable);
		NPC->NPCDialogueComponent->DefaultInteractionSetID = TEXT("Interaction.Test");
	}

	void AddInteractionOption(const FNPCInteractionOption& Option)
	{
		FNPCInteractionSetRow Row;
		Row.Options.Add(Option);
		InteractionTable->AddRow(TEXT("Interaction.Test"), Row);
	}

	void AddDialogue(const FName DialogueID)
	{
		FDialogueNodeRow Node;
		Node.NodeType = EDialogueNodeType::LineNode;
		Node.LineText = FText::FromString(TEXT("Test line"));
		DialogueTable->AddRow(DialogueID, Node);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCDialogueInteractionSessionLifecycleTest,
	"Dispatch.Dialogue.Interaction.SessionLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCDialogueInteractionSessionLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DialogueInteractionTests;

	{
		FFixture Fixture;
		TestNotNull(TEXT("Exit fixture NPC exists"), Fixture.NPC);
		if (!Fixture.NPC)
		{
			return false;
		}
		Fixture.NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
		Fixture.NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Sitting);
		FNPCInteractionOption Exit;
		Exit.OptionID = TEXT("Close");
		Exit.OptionText = FText::FromString(TEXT("Leave"));
		Exit.ActionType = ENPCInteractionActionType::Exit;
		Fixture.AddInteractionOption(Exit);

		TestTrue(TEXT("Interaction menu starts"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		TestTrue(TEXT("Exit option executes"), Fixture.Dialogue->SelectInteractionOption(TEXT("Close")));
		TestNull(TEXT("Exit clears NPC context"), Fixture.Dialogue->GetCurrentDialogueNPC());
		TestEqual(TEXT("Exit restores behavior"), Fixture.NPC->BehaviorMode, ENPCBehaviorMode::FreeRoam);
		TestEqual(TEXT("Exit restores routine"), Fixture.NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);
	}

	{
		FFixture Fixture;
		Fixture.NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
		Fixture.NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Working);
		Fixture.AddDialogue(TEXT("Dialogue.Inquiry"));
		FNPCInteractionOption Ask;
		Ask.OptionID = TEXT("Ask");
		Ask.OptionText = FText::FromString(TEXT("Ask"));
		Ask.ActionType = ENPCInteractionActionType::StartDialogue;
		Ask.DialogueTreeID = TEXT("Dialogue.Inquiry");
		Ask.bReturnToMenu = false;
		Fixture.AddInteractionOption(Ask);

		TestTrue(TEXT("Inquiry menu starts"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		TestTrue(TEXT("Inquiry starts"), Fixture.Dialogue->SelectInteractionOption(TEXT("Ask")));
		Fixture.Dialogue->CloseDialogueSession();
		TestEqual(TEXT("Inquiry close restores original behavior"), Fixture.NPC->BehaviorMode, ENPCBehaviorMode::FreeRoam);
		TestEqual(TEXT("Inquiry close restores original routine"), Fixture.NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Working);
	}

	{
		FFixture Fixture;
		Fixture.NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
		Fixture.NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Sitting);
		Fixture.AddDialogue(TEXT("Dialogue.Story"));
		FNPCInteractionOption Exit;
		Exit.OptionID = TEXT("Close");
		Exit.ActionType = ENPCInteractionActionType::Exit;
		Fixture.AddInteractionOption(Exit);

		TestTrue(TEXT("Menu before story starts"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		TestTrue(TEXT("Story takes over menu"), Fixture.Dialogue->StartStoryDialogueForNPC(Fixture.NPC, TEXT("Dialogue.Story")));
		Fixture.Dialogue->CloseDialogueSession();
		TestNull(TEXT("Story close clears NPC context"), Fixture.Dialogue->GetCurrentDialogueNPC());
		TestEqual(TEXT("Story takeover restores original behavior"), Fixture.NPC->BehaviorMode, ENPCBehaviorMode::FreeRoam);
		TestEqual(TEXT("Story takeover restores original routine"), Fixture.NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);
	}

	{
		FFixture Fixture;
		FNPCInteractionOption Info;
		Info.OptionID = TEXT("Info");
		Info.OptionText = FText::FromString(TEXT("Info"));
		Info.ActionType = ENPCInteractionActionType::OpenNPCInfo;
		Fixture.AddInteractionOption(Info);

		int32 RequestCount = 0;
		ENPCInteractionActionType RequestedAction = ENPCInteractionActionType::Exit;
		ANPCCharacter* RequestedNPC = nullptr;
		Fixture.Dialogue->OnSpecialInteractionRequested.AddLambda(
			[&](const ENPCInteractionActionType Action, ANPCCharacter* TargetNPC)
			{
				++RequestCount;
				RequestedAction = Action;
				RequestedNPC = TargetNPC;
			});

		TestTrue(TEXT("Special-action menu starts"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		TestTrue(TEXT("Info option executes"), Fixture.Dialogue->SelectInteractionOption(TEXT("Info")));
		TestEqual(TEXT("Special action emits once"), RequestCount, 1);
		TestEqual(TEXT("Special action keeps its type"), RequestedAction, ENPCInteractionActionType::OpenNPCInfo);
		TestEqual(TEXT("Special action keeps NPC context"), RequestedNPC, Fixture.NPC);
		Fixture.Dialogue->CloseDialogueSession();
	}

	{
		FFixture Fixture;
		TestFalse(TEXT("Missing interaction row is rejected"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		TestFalse(TEXT("Rejected row does not create a session"), Fixture.Dialogue->IsDialogueSessionActive());
	}

	{
		FFixture Fixture;
		FNPCInteractionOption EmptyID;
		EmptyID.OptionText = FText::FromString(TEXT("Invalid"));
		EmptyID.ActionType = ENPCInteractionActionType::Exit;
		FNPCInteractionOption Valid;
		Valid.OptionID = TEXT("Valid");
		Valid.OptionText = FText::FromString(TEXT("Valid"));
		Valid.ActionType = ENPCInteractionActionType::OpenNPCInfo;
		FNPCInteractionSetRow Row;
		Row.Options = { EmptyID, Valid, Valid };
		Fixture.InteractionTable->AddRow(TEXT("Interaction.Test"), Row);

		TestTrue(TEXT("Valid options still open the menu"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		const TArray<FNPCInteractionOption> Available = Fixture.Dialogue->GetAvailableInteractionOptions();
		TestEqual(TEXT("Empty and duplicate IDs are removed, then Exit is appended"), Available.Num(), 2);
		TestEqual(TEXT("First valid option remains"), Available[0].OptionID, FName(TEXT("Valid")));
		TestEqual(TEXT("Exit remains available"), Available[1].ActionType, ENPCInteractionActionType::Exit);
		Fixture.Dialogue->CloseDialogueSession();
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCDialoguePlayerClosePolicyTest,
	"Dispatch.Dialogue.Interaction.PlayerClosePolicy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCDialoguePlayerClosePolicyTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DialogueInteractionTests;

	{
		FFixture Fixture;
		Fixture.AddDialogue(TEXT("Dialogue.Story"));
		TestTrue(
			TEXT("Story dialogue starts"),
			Fixture.Dialogue->StartStoryDialogueForNPC(Fixture.NPC, TEXT("Dialogue.Story")));
		TestFalse(
			TEXT("Story session cannot be closed by the player"),
			Fixture.Dialogue->CanPlayerCloseCurrentSession());
		TestFalse(
			TEXT("Story dialogue hides the close button"),
			UDialogueScreenWidget::ShouldDisplayCloseButton(Fixture.Dialogue));
		TestFalse(
			TEXT("Story player close request is rejected"),
			Fixture.Dialogue->RequestCloseDialogueSession());
		TestTrue(
			TEXT("Rejected close keeps the Story session active"),
			Fixture.Dialogue->IsDialogueSessionActive());
		TestEqual(
			TEXT("Rejected close keeps the Story dialogue active"),
			Fixture.Dialogue->GetActiveDialogueID(),
			FName(TEXT("Dialogue.Story")));

		// System-level scene aborts must still be able to force the session closed.
		Fixture.Dialogue->CloseDialogueSession();
	}

	{
		FFixture Fixture;
		Fixture.AddDialogue(TEXT("Dialogue.Inquiry"));
		FNPCInteractionOption Ask;
		Ask.OptionID = TEXT("Ask");
		Ask.OptionText = FText::FromString(TEXT("Ask"));
		Ask.ActionType = ENPCInteractionActionType::StartDialogue;
		Ask.DialogueTreeID = TEXT("Dialogue.Inquiry");
		Ask.bReturnToMenu = true;
		Fixture.AddInteractionOption(Ask);

		TestTrue(TEXT("Player interaction starts"), Fixture.Dialogue->StartNPCInteraction(Fixture.NPC));
		TestTrue(
			TEXT("Player interaction can be closed by the player"),
			Fixture.Dialogue->CanPlayerCloseCurrentSession());
		TestFalse(
			TEXT("Interaction menu hides the duplicate close button"),
			UDialogueScreenWidget::ShouldDisplayCloseButton(Fixture.Dialogue));
		TestTrue(TEXT("Interaction dialogue starts"), Fixture.Dialogue->SelectInteractionOption(TEXT("Ask")));
		TestTrue(
			TEXT("Interaction dialogue displays the return close button"),
			UDialogueScreenWidget::ShouldDisplayCloseButton(Fixture.Dialogue));
		TestTrue(
			TEXT("Closing an interaction dialogue returns to its menu"),
			Fixture.Dialogue->RequestCloseDialogueSession());
		TestTrue(
			TEXT("Returning to the interaction menu keeps its session active"),
			Fixture.Dialogue->IsDialogueSessionActive());
		TestFalse(
			TEXT("Returned interaction menu hides the duplicate close button"),
			UDialogueScreenWidget::ShouldDisplayCloseButton(Fixture.Dialogue));
		TestTrue(TEXT("Player interaction menu can still be dismissed"), Fixture.Dialogue->RequestCloseDialogueSession());
		TestFalse(
			TEXT("Accepted close ends the player interaction session"),
			Fixture.Dialogue->IsDialogueSessionActive());
	}

	return true;
}

#endif
