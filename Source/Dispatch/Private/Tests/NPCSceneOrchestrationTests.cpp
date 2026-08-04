#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/NPCCharacter.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"
#include "NPC/NPCSceneAnchor.h"
#include "NPC/NPCSceneSubsystem.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneDialogueOrchestrationTest,
	"Dispatch.NPC.Scene.DialogueOrchestration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneDialogueOrchestrationTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UNPCSceneSubsystem* Scenes = World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* Dialogue = NewObject<UDialogueSubsystem>(GameInstance);
	TestNotNull(TEXT("Scene subsystem exists"), Scenes);
	TestNotNull(TEXT("Dialogue subsystem exists"), Dialogue);
	if (!Scenes || !Dialogue)
	{
		return false;
	}
	Scenes->SetDialogueSubsystemForTesting(Dialogue);

	UDataTable* DialogueTable = NewObject<UDataTable>();
	DialogueTable->RowStruct = FDialogueNodeRow::StaticStruct();
	FDialogueNodeRow EntryNode;
	EntryNode.NodeType = EDialogueNodeType::LineNode;
	EntryNode.LineText = FText::FromString(TEXT("Report received."));
	DialogueTable->AddRow(TEXT("Dialogue.Innkeeper.Entry"), EntryNode);
	FDialogueNodeRow OtherNode = EntryNode;
	DialogueTable->AddRow(TEXT("Dialogue.Other"), OtherNode);
	Dialogue->SetDialogueTableForTesting(DialogueTable);

	UDataTable* SceneTable = NewObject<UDataTable>();
	SceneTable->RowStruct = FNPCSceneRow::StaticStruct();
	Scenes->SetNPCSceneTableForTesting(SceneTable);
	ANPCCharacter* NPC = World->SpawnActor<ANPCCharacter>();
	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.Innkeeper");
	NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
	NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Working);
	ANPCCharacter* OtherNPC = World->SpawnActor<ANPCCharacter>();
	OtherNPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.Other");

	ANPCSceneAnchor* FirstAnchor = World->SpawnActor<ANPCSceneAnchor>(ANPCSceneAnchor::StaticClass(), FTransform(FVector(200.0, 0.0, 0.0)));
	FirstAnchor->AnchorID = TEXT("Anchor.Counter");
	Scenes->RegisterAnchor(FirstAnchor);
	ANPCSceneAnchor* SecondAnchor = World->SpawnActor<ANPCSceneAnchor>(ANPCSceneAnchor::StaticClass(), FTransform(FVector(400.0, 0.0, 0.0)));
	SecondAnchor->AnchorID = TEXT("Anchor.Door");
	Scenes->RegisterAnchor(SecondAnchor);

	FNPCSceneRow First;
	First.NPCID = TEXT("NPC.Innkeeper");
	First.AnchorID = TEXT("Anchor.Counter");
	First.ArrivalMode = ENPCSceneArrivalMode::Teleport;
	First.RoutineState = ENPCRoutineState::Sitting;
	First.EntryDialogueTreeID = TEXT("Dialogue.Innkeeper.Entry");
	First.EntryDialoguePolicy = ENPCSceneEntryDialoguePolicy::Immediate;
	First.InteractionDialogueTreeID = TEXT("Dialogue.Innkeeper.Short");
	First.bWaitForEntryDialogue = true;
	First.ExitPolicy = ENPCSceneExitPolicy::RestorePrevious;
	SceneTable->AddRow(TEXT("Scene.First"), First);

	TestTrue(TEXT("Scene with entry dialogue starts"), Scenes->PlayNPCScene(TEXT("Scene.First")));
	TestEqual(TEXT("Entry dialogue is waiting"), Scenes->GetNPCSceneStatus(TEXT("NPC.Innkeeper")), ENPCSceneStatus::WaitingForEntryDialogue);
	TestEqual(TEXT("Formal entry dialogue is active"), Dialogue->GetActiveDialogueID(), FName(TEXT("Dialogue.Innkeeper.Entry")));
	TestEqual(TEXT("Idle interaction dialogue remains distinct"), NPC->NPCDialogueComponent->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Innkeeper.Short")));
	TestEqual(TEXT("NPC talks during entry"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Talking);

	Dialogue->OnDialogueEndedForNPCNative.Broadcast(TEXT("Dialogue.Other"), OtherNPC);
	TestEqual(TEXT("Unrelated dialogue end does not advance scene"), Scenes->GetNPCSceneStatus(TEXT("NPC.Innkeeper")), ENPCSceneStatus::WaitingForEntryDialogue);
	Dialogue->EndDialogue();
	TestEqual(TEXT("Matching dialogue end activates scene"), Scenes->GetNPCSceneStatus(TEXT("NPC.Innkeeper")), ENPCSceneStatus::Active);
	TestEqual(TEXT("Matching dialogue end restores sitting"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);

	FNPCSceneRow Second = First;
	Second.AnchorID = TEXT("Anchor.Door");
	Second.EntryDialogueTreeID = NAME_None;
	Second.InteractionDialogueTreeID = TEXT("Dialogue.Innkeeper.SecondShort");
	Second.RoutineState = ENPCRoutineState::Wandering;
	Second.ExitPolicy = ENPCSceneExitPolicy::StayAtAnchor;
	SceneTable->AddRow(TEXT("Scene.Second"), Second);
	TestTrue(TEXT("Replacement scene starts"), Scenes->PlayNPCScene(TEXT("Scene.Second")));
	TestEqual(TEXT("Replacement owns NPC"), Scenes->GetActiveSceneID(TEXT("NPC.Innkeeper")), FName(TEXT("Scene.Second")));
	const FVector SecondAnchorActorLocation = SecondAnchor->GetActorLocation()
		+ FVector::UpVector * NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TestTrue(TEXT("Replacement placed NPC feet at second anchor"), NPC->GetActorLocation().Equals(SecondAnchorActorLocation, 0.1));
	TestEqual(TEXT("Replacement dialogue wins"), NPC->NPCDialogueComponent->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Innkeeper.SecondShort")));
	TestEqual(TEXT("Replacement routine wins"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Wandering);

	Scenes->StopNPCScene(TEXT("NPC.Innkeeper"), true);
	TestTrue(TEXT("Other dialogue occupies the dialogue system"), Dialogue->StartStoryDialogueForNPC(OtherNPC, TEXT("Dialogue.Other")));
	const FTransform BeforeBusyFailure = NPC->GetActorTransform();
	const ENPCBehaviorMode BehaviorBeforeBusyFailure = NPC->BehaviorMode;
	const ENPCRoutineState RoutineBeforeBusyFailure = NPC->NPCRoutineComponent->GetRoutineState();
	FNPCSceneRow BusyDialogue = First;
	SceneTable->AddRow(TEXT("Scene.BusyDialogue"), BusyDialogue);
	TestFalse(TEXT("Immediate entry dialogue fails while another dialogue is active"), Scenes->PlayNPCScene(TEXT("Scene.BusyDialogue")));
	TestEqual(TEXT("Busy entry dialogue exposes failed status"), Scenes->GetNPCSceneStatus(TEXT("NPC.Innkeeper")), ENPCSceneStatus::Failed);
	TestTrue(TEXT("Busy entry dialogue restores transform"), NPC->GetActorTransform().Equals(BeforeBusyFailure, 0.1));
	TestEqual(TEXT("Busy entry dialogue restores behavior"), NPC->BehaviorMode, BehaviorBeforeBusyFailure);
	TestEqual(TEXT("Busy entry dialogue restores routine"), NPC->NPCRoutineComponent->GetRoutineState(), RoutineBeforeBusyFailure);
	TestTrue(TEXT("Busy failed scene can be cleaned"), Scenes->AbortNPCScene(TEXT("NPC.Innkeeper")));
	Dialogue->EndDialogue();

	const FTransform BeforeFailure = NPC->GetActorTransform();
	const ENPCBehaviorMode BehaviorBeforeFailure = NPC->BehaviorMode;
	const ENPCRoutineState RoutineBeforeFailure = NPC->NPCRoutineComponent->GetRoutineState();
	FNPCSceneRow BadDialogue = First;
	BadDialogue.EntryDialogueTreeID = TEXT("Dialogue.Missing");
	SceneTable->AddRow(TEXT("Scene.BadDialogue"), BadDialogue);
	TestFalse(TEXT("Missing entry dialogue fails scene"), Scenes->PlayNPCScene(TEXT("Scene.BadDialogue")));
	TestEqual(TEXT("Failed dialogue exposes failed status"), Scenes->GetNPCSceneStatus(TEXT("NPC.Innkeeper")), ENPCSceneStatus::Failed);
	TestTrue(TEXT("Failed dialogue restores transform"), NPC->GetActorTransform().Equals(BeforeFailure, 0.1));
	TestEqual(TEXT("Failed dialogue restores behavior"), NPC->BehaviorMode, BehaviorBeforeFailure);
	TestEqual(TEXT("Failed dialogue restores routine"), NPC->NPCRoutineComponent->GetRoutineState(), RoutineBeforeFailure);
	TestTrue(TEXT("Failed scene can be cleaned"), Scenes->AbortNPCScene(TEXT("NPC.Innkeeper")));
	TestTrue(TEXT("Cleaning failed scene keeps restored transform"), NPC->GetActorTransform().Equals(BeforeFailure, 0.1));
	TestEqual(TEXT("Cleaning failed scene keeps restored behavior"), NPC->BehaviorMode, BehaviorBeforeFailure);
	TestEqual(TEXT("Cleaning failed scene keeps restored routine"), NPC->NPCRoutineComponent->GetRoutineState(), RoutineBeforeFailure);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneEntryDialogueVisionTest,
	"Dispatch.NPC.Scene.EntryDialogueVision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneEntryDialogueVisionTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UNPCSceneSubsystem* Scenes = World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* Dialogue = NewObject<UDialogueSubsystem>(GameInstance);
	if (!World || !Scenes || !Dialogue)
	{
		return false;
	}
	Scenes->SetDialogueSubsystemForTesting(Dialogue);

	UDataTable* DialogueTable = NewObject<UDataTable>();
	DialogueTable->RowStruct = FDialogueNodeRow::StaticStruct();
	FDialogueNodeRow EntryNode;
	EntryNode.NodeType = EDialogueNodeType::LineNode;
	EntryNode.LineText = FText::FromString(TEXT("I can see you."));
	DialogueTable->AddRow(TEXT("Dialogue.Vision.Entry"), EntryNode);
	Dialogue->SetDialogueTableForTesting(DialogueTable);

	UDataTable* SceneTable = NewObject<UDataTable>();
	SceneTable->RowStruct = FNPCSceneRow::StaticStruct();
	Scenes->SetNPCSceneTableForTesting(SceneTable);

	ANPCCharacter* NPC = World->SpawnActor<ANPCCharacter>(
		ANPCCharacter::StaticClass(),
		FTransform(FRotator(0.0, 0.0, 0.0), FVector::ZeroVector));
	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.Vision");
	APawn* PlayerPawn = World->SpawnActor<ANPCCharacter>(
		ANPCCharacter::StaticClass(),
		FTransform(FVector(700.0, 0.0, 0.0)));
	TestTrue(TEXT("Test player keeps requested spawn location"), PlayerPawn->GetActorLocation().Equals(FVector(700.0, 0.0, 0.0), 0.1));

	FNPCSceneRow Row;
	Row.NPCID = TEXT("NPC.Vision");
	Row.ArrivalMode = ENPCSceneArrivalMode::KeepPosition;
	Row.RoutineState = ENPCRoutineState::Sitting;
	Row.EntryDialogueTreeID = TEXT("Dialogue.Vision.Entry");
	Row.EntryDialoguePolicy = ENPCSceneEntryDialoguePolicy::OnSeePlayer;
	Row.EntryDialogueRadius = 500.0f;
	Row.EntryDialogueHalfAngle = 60.0f;
	Row.bRequireLineOfSight = true;
	Row.bWaitForEntryDialogue = true;
	SceneTable->AddRow(TEXT("Scene.Vision"), Row);

	TestTrue(TEXT("Vision scene starts without immediate dialogue"), Scenes->PlayNPCScene(TEXT("Scene.Vision")));
	TestEqual(TEXT("Vision scene waits for player"), Scenes->GetNPCSceneStatus(TEXT("NPC.Vision")), ENPCSceneStatus::WaitingForPlayer);
	TestFalse(TEXT("Dialogue is not active on arrival"), Dialogue->IsDialogueActive());

	Scenes->EvaluateWaitingEntryDialoguesForTesting(PlayerPawn, true);
	TestFalse(TEXT("Player outside radius does not trigger"), Dialogue->IsDialogueActive());

	PlayerPawn->SetActorLocation(FVector(-200.0, 0.0, 0.0));
	Scenes->EvaluateWaitingEntryDialoguesForTesting(PlayerPawn, true);
	TestFalse(TEXT("Player behind NPC does not trigger"), Dialogue->IsDialogueActive());

	PlayerPawn->SetActorLocation(FVector(200.0, 200.0, 0.0));
	Scenes->EvaluateWaitingEntryDialoguesForTesting(PlayerPawn, false);
	TestFalse(TEXT("Blocked player does not trigger"), Dialogue->IsDialogueActive());

	Scenes->EvaluateWaitingEntryDialoguesForTesting(PlayerPawn, true);
	TestEqual(TEXT("Visible player starts entry dialogue"), Dialogue->GetActiveDialogueID(), FName(TEXT("Dialogue.Vision.Entry")));
	TestEqual(TEXT("Visible player enters dialogue wait"), Scenes->GetNPCSceneStatus(TEXT("NPC.Vision")), ENPCSceneStatus::WaitingForEntryDialogue);
	TestTrue(TEXT("NPC faces visible player"), FMath::IsNearlyEqual(NPC->GetActorRotation().Yaw, 45.0f, 0.1f));
	TestTrue(TEXT("NPC remains upright"), FMath::IsNearlyZero(NPC->GetActorRotation().Pitch, 0.1f) && FMath::IsNearlyZero(NPC->GetActorRotation().Roll, 0.1f));

	Dialogue->EndDialogue();
	TestEqual(TEXT("Entry dialogue end activates scene"), Scenes->GetNPCSceneStatus(TEXT("NPC.Vision")), ENPCSceneStatus::Active);
	TestEqual(TEXT("Entry dialogue end restores scene routine"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);
	return true;
}

#endif
