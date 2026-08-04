#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/NPCCharacter.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneDialogueContextTest,
	"Dispatch.Dialogue.NPCContext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneDialogueContextTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ANPCCharacter* NPC = World ? World->SpawnActor<ANPCCharacter>() : nullptr;
	TestNotNull(TEXT("NPC spawned"), NPC);
	if (!NPC)
	{
		return false;
	}

	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FDialogueNodeRow::StaticStruct();
	FDialogueNodeRow Root;
	Root.NodeType = EDialogueNodeType::LineNode;
	Root.LineText = FText::FromString(TEXT("Hello"));
	Table->AddRow(TEXT("Dialogue.Scene.Entry"), Root);

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* Dialogue = NewObject<UDialogueSubsystem>(GameInstance);
	Dialogue->SetDialogueTableForTesting(Table);

	NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
	NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Sitting);
	TestTrue(TEXT("NPC dialogue starts"), Dialogue->StartDialogueForNPC(NPC, TEXT("Dialogue.Scene.Entry")));
	TestEqual(TEXT("Dialogue stores exact NPC"), Dialogue->GetCurrentDialogueNPC(), NPC);
	TestEqual(TEXT("Dialogue claims behavior"), NPC->BehaviorMode, ENPCBehaviorMode::InConversation);
	TestEqual(TEXT("Dialogue sets talking routine"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Talking);
	Dialogue->EndDialogue();
	TestNull(TEXT("NPC context clears after end"), Dialogue->GetCurrentDialogueNPC());
	TestEqual(TEXT("Behavior restores after dialogue"), NPC->BehaviorMode, ENPCBehaviorMode::FreeRoam);
	TestEqual(TEXT("Routine restores after dialogue"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);
	TestFalse(TEXT("Null NPC is rejected"), Dialogue->StartDialogueForNPC(nullptr, TEXT("Dialogue.Scene.Entry")));
	TestFalse(TEXT("Missing tree is rejected"), Dialogue->StartDialogueForNPC(NPC, TEXT("Dialogue.Missing")));

	FDialogueNodeRow SecondRoot = Root;
	Table->AddRow(TEXT("Dialogue.Scene.Second"), SecondRoot);
	ANPCCharacter* SecondNPC = World->SpawnActor<ANPCCharacter>();
	SecondNPC->SetBehaviorMode(ENPCBehaviorMode::StoryLocked);
	SecondNPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Working);
	TestTrue(TEXT("First reentrant dialogue starts"), Dialogue->StartDialogueForNPC(NPC, TEXT("Dialogue.Scene.Entry")));
	const FDelegateHandle ReentrantHandle = Dialogue->OnDialogueEndedNative.AddLambda(
		[Dialogue, SecondNPC]()
		{
			Dialogue->StartDialogueForNPC(SecondNPC, TEXT("Dialogue.Scene.Second"));
		});
	Dialogue->EndDialogue();
	TestEqual(TEXT("End listener can start replacement dialogue"), Dialogue->GetActiveDialogueID(), FName(TEXT("Dialogue.Scene.Second")));
	TestEqual(TEXT("Replacement dialogue keeps its NPC context"), Dialogue->GetCurrentDialogueNPC(), SecondNPC);
	TestEqual(TEXT("Replacement NPC remains talking"), SecondNPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Talking);
	Dialogue->OnDialogueEndedNative.Remove(ReentrantHandle);
	Dialogue->EndDialogue();
	TestEqual(TEXT("Replacement NPC restores its routine"), SecondNPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Working);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneInteractionDialogueTest,
	"Dispatch.NPC.Scene.InteractionDialogue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneInteractionDialogueTest::RunTest(const FString& Parameters)
{
	UNPCDialogueComponent* Dialogue = NewObject<UNPCDialogueComponent>();
	Dialogue->StoryDialogueTreeID = TEXT("Dialogue.Story.Default");
	Dialogue->DailyDialogueTreeID = TEXT("Dialogue.Daily.Default");
	TestEqual(TEXT("Story is the first default"), Dialogue->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Story.Default")));
	Dialogue->SetSceneInteractionDialogueTreeID(TEXT("Dialogue.Scene.Short"));
	TestEqual(TEXT("Scene override wins"), Dialogue->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Scene.Short")));
	Dialogue->ClearSceneInteractionDialogueTreeID();
	TestEqual(TEXT("Clearing restores story default"), Dialogue->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Story.Default")));
	Dialogue->StoryDialogueTreeID = NAME_None;
	TestEqual(TEXT("Daily is the final fallback"), Dialogue->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Daily.Default")));
	return true;
}

#endif
