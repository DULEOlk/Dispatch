#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/NPCCharacter.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Engine/DataTable.h"
#include "Components/CapsuleComponent.h"
#include "Misc/AutomationTest.h"
#include "NPC/NPCSceneAnchor.h"
#include "NPC/NPCSceneSubsystem.h"
#include "NPC/NPCSceneTypes.h"
#include "Tests/AutomationEditorCommon.h"

namespace Dispatch::NPCSceneTests
{
UWorld* CreateWorld()
{
	FAutomationEditorCommonUtils::CreateNewMap();
	return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

UDataTable* CreateSceneTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FNPCSceneRow::StaticStruct();
	return Table;
}

ANPCCharacter* SpawnNPC(UWorld* World, const FName NPCID, const FTransform& Transform = FTransform::Identity)
{
	ANPCCharacter* NPC = World ? World->SpawnActor<ANPCCharacter>(ANPCCharacter::StaticClass(), Transform) : nullptr;
	if (NPC && NPC->NPCInfoComponent)
	{
		NPC->NPCInfoComponent->NPCInfo.NPCID = NPCID;
	}
	return NPC;
}

ANPCSceneAnchor* SpawnAnchor(UWorld* World, UNPCSceneSubsystem* Scenes, const FName AnchorID, const FTransform& Transform)
{
	ANPCSceneAnchor* Anchor = World ? World->SpawnActor<ANPCSceneAnchor>(ANPCSceneAnchor::StaticClass(), Transform) : nullptr;
	if (Anchor)
	{
		Anchor->AnchorID = AnchorID;
		Scenes->RegisterAnchor(Anchor);
	}
	return Anchor;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneValidationTest,
	"Dispatch.NPC.Scene.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NPCSceneTests;
	UWorld* World = CreateWorld();
	UNPCSceneSubsystem* Scenes = World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	UDataTable* Table = CreateSceneTable();
	TestNotNull(TEXT("Scene subsystem exists"), Scenes);
	if (!Scenes)
	{
		return false;
	}
	Scenes->SetNPCSceneTableForTesting(Table);
	TestFalse(TEXT("Unknown SceneID fails"), Scenes->PlayNPCScene(TEXT("Scene.Missing")));

	FNPCSceneRow MissingNPC;
	MissingNPC.NPCID = TEXT("NPC.Missing");
	MissingNPC.AnchorID = TEXT("Anchor.Missing");
	MissingNPC.ArrivalMode = ENPCSceneArrivalMode::Teleport;
	Table->AddRow(TEXT("Scene.MissingNPC"), MissingNPC);
	TestFalse(TEXT("Missing NPC fails"), Scenes->PlayNPCScene(TEXT("Scene.MissingNPC")));

	SpawnNPC(World, TEXT("NPC.Innkeeper"));
	FNPCSceneRow MissingAnchor = MissingNPC;
	MissingAnchor.NPCID = TEXT("NPC.Innkeeper");
	Table->AddRow(TEXT("Scene.MissingAnchor"), MissingAnchor);
	TestFalse(TEXT("Missing anchor fails"), Scenes->PlayNPCScene(TEXT("Scene.MissingAnchor")));

	FNPCSceneRow EmptyAnchor = MissingAnchor;
	EmptyAnchor.AnchorID = NAME_None;
	Table->AddRow(TEXT("Scene.EmptyAnchor"), EmptyAnchor);
	TestFalse(TEXT("Empty required anchor fails"), Scenes->PlayNPCScene(TEXT("Scene.EmptyAnchor")));

	SpawnAnchor(World, Scenes, TEXT("Anchor.Duplicate"), FTransform::Identity);
	SpawnAnchor(World, Scenes, TEXT("Anchor.Duplicate"), FTransform(FVector(100.0, 0.0, 0.0)));
	FNPCSceneRow DuplicateAnchor = MissingAnchor;
	DuplicateAnchor.AnchorID = TEXT("Anchor.Duplicate");
	Table->AddRow(TEXT("Scene.DuplicateAnchor"), DuplicateAnchor);
	TestFalse(TEXT("Duplicate AnchorID fails"), Scenes->PlayNPCScene(TEXT("Scene.DuplicateAnchor")));

	ANPCSceneAnchor* DestroyedAnchor = SpawnAnchor(World, Scenes, TEXT("Anchor.Destroyed"), FTransform::Identity);
	DestroyedAnchor->Destroy();
	FNPCSceneRow Destroyed = MissingAnchor;
	Destroyed.AnchorID = TEXT("Anchor.Destroyed");
	Table->AddRow(TEXT("Scene.DestroyedAnchor"), Destroyed);
	TestFalse(TEXT("Destroyed anchor fails"), Scenes->PlayNPCScene(TEXT("Scene.DestroyedAnchor")));

	SpawnNPC(World, TEXT("NPC.Innkeeper"));
	FNPCSceneRow DuplicateNPC;
	DuplicateNPC.NPCID = TEXT("NPC.Innkeeper");
	DuplicateNPC.ArrivalMode = ENPCSceneArrivalMode::KeepPosition;
	Table->AddRow(TEXT("Scene.DuplicateNPC"), DuplicateNPC);
	TestFalse(TEXT("Duplicate NPCID fails"), Scenes->PlayNPCScene(TEXT("Scene.DuplicateNPC")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneTeleportAndExitTest,
	"Dispatch.NPC.Scene.TeleportAndExit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneTeleportAndExitTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NPCSceneTests;
	UWorld* World = CreateWorld();
	UNPCSceneSubsystem* Scenes = World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	UDataTable* Table = CreateSceneTable();
	if (!Scenes)
	{
		return false;
	}
	Scenes->SetNPCSceneTableForTesting(Table);

	const FTransform Original(FRotator(0.0, 15.0, 0.0), FVector(10.0, 20.0, 30.0));
	const FTransform Target(FRotator(25.0, 120.0, 10.0), FVector(500.0, 600.0, 70.0));
	ANPCCharacter* NPC = SpawnNPC(World, TEXT("NPC.Innkeeper"), Original);
	SpawnAnchor(World, Scenes, TEXT("Anchor.Counter"), Target);
	const float CapsuleHalfHeight = NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector ExpectedActorLocation = Target.GetLocation() + FVector::UpVector * CapsuleHalfHeight;
	const FRotator ExpectedActorRotation(0.0, 120.0, 0.0);
	NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
	NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Working);
	NPC->NPCDialogueComponent->SetSceneInteractionDialogueTreeID(TEXT("Dialogue.Previous"));

	FNPCSceneRow Row;
	Row.NPCID = TEXT("NPC.Innkeeper");
	Row.AnchorID = TEXT("Anchor.Counter");
	Row.ArrivalMode = ENPCSceneArrivalMode::Teleport;
	Row.RoutineState = ENPCRoutineState::Sitting;
	Row.InteractionDialogueTreeID = TEXT("Dialogue.Scene.Short");
	Row.ExitPolicy = ENPCSceneExitPolicy::RestorePrevious;
	Table->AddRow(TEXT("Scene.Teleport"), Row);

	TestTrue(TEXT("Teleport scene starts"), Scenes->PlayNPCScene(TEXT("Scene.Teleport")));
	TestTrue(TEXT("Teleport places NPC feet at anchor"), NPC->GetActorLocation().Equals(ExpectedActorLocation, 0.1));
	TestTrue(TEXT("Teleport copies only anchor yaw"), NPC->GetActorRotation().Equals(ExpectedActorRotation, 0.1));
	TestEqual(TEXT("Scene routine is sitting"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);
	TestEqual(TEXT("Scene interaction dialogue applied"), NPC->NPCDialogueComponent->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Scene.Short")));
	TestTrue(TEXT("Restore stop succeeds"), Scenes->StopNPCScene(TEXT("NPC.Innkeeper"), true));
	TestTrue(TEXT("Original location restored"), NPC->GetActorLocation().Equals(Original.GetLocation(), 0.1));
	TestEqual(TEXT("Original behavior restored"), NPC->BehaviorMode, ENPCBehaviorMode::FreeRoam);
	TestEqual(TEXT("Original routine restored"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Working);
	TestEqual(TEXT("Original dialogue override restored"), NPC->NPCDialogueComponent->GetInteractionDialogueTreeID(), FName(TEXT("Dialogue.Previous")));

	FNPCSceneRow Keep = Row;
	Keep.AnchorID = NAME_None;
	Keep.ArrivalMode = ENPCSceneArrivalMode::KeepPosition;
	Table->AddRow(TEXT("Scene.Keep"), Keep);
	const FVector BeforeKeep = NPC->GetActorLocation();
	TestTrue(TEXT("Keep-position scene starts without anchor"), Scenes->PlayNPCScene(TEXT("Scene.Keep")));
	TestTrue(TEXT("Keep-position does not move NPC"), NPC->GetActorLocation().Equals(BeforeKeep, 0.1));
	Scenes->StopNPCScene(TEXT("NPC.Innkeeper"), true);

	TestTrue(TEXT("Teleport scene can restart"), Scenes->PlayNPCScene(TEXT("Scene.Teleport")));
	TestTrue(TEXT("Stay stop succeeds"), Scenes->StopNPCScene(TEXT("NPC.Innkeeper"), false));
	TestTrue(TEXT("Stay keeps feet at anchor"), NPC->GetActorLocation().Equals(ExpectedActorLocation, 0.1));
	TestEqual(TEXT("Stay keeps scene routine"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Sitting);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneMoveResultTest,
	"Dispatch.NPC.Scene.MoveResult",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneMoveResultTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NPCSceneTests;
	UWorld* World = CreateWorld();
	UNPCSceneSubsystem* Scenes = World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	UDataTable* Table = CreateSceneTable();
	if (!Scenes)
	{
		return false;
	}
	Scenes->SetNPCSceneTableForTesting(Table);
	Scenes->SetDeferMovesForTesting(true);
	ANPCCharacter* NPC = SpawnNPC(World, TEXT("NPC.Guard"), FTransform(FVector(25.0, 0.0, 0.0)));
	SpawnAnchor(World, Scenes, TEXT("Anchor.Gate"), FTransform(FRotator(0.0, 90.0, 0.0), FVector(300.0, 0.0, 0.0)));

	FNPCSceneRow Row;
	Row.NPCID = TEXT("NPC.Guard");
	Row.AnchorID = TEXT("Anchor.Gate");
	Row.ArrivalMode = ENPCSceneArrivalMode::Move;
	Row.RoutineState = ENPCRoutineState::Wandering;
	Table->AddRow(TEXT("Scene.Move"), Row);

	TestTrue(TEXT("Deferred move starts"), Scenes->PlayNPCScene(TEXT("Scene.Move")));
	TestEqual(TEXT("Move reports pending"), Scenes->GetNPCSceneStatus(TEXT("NPC.Guard")), ENPCSceneStatus::Moving);
	Scenes->CompleteMoveForTesting(TEXT("NPC.Guard"), true);
	TestEqual(TEXT("Successful move activates scene"), Scenes->GetNPCSceneStatus(TEXT("NPC.Guard")), ENPCSceneStatus::Active);
	TestTrue(
		TEXT("Completed move leaves NPC feet at anchor"),
		FMath::IsNearlyEqual(
			NPC->GetActorLocation().Z - NPC->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
			0.0f,
			0.1f));
	TestEqual(TEXT("Arrival applies wandering"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Wandering);

	Scenes->StopNPCScene(TEXT("NPC.Guard"), true);
	TestTrue(TEXT("Second deferred move starts"), Scenes->PlayNPCScene(TEXT("Scene.Move")));
	Scenes->CompleteMoveForTesting(TEXT("NPC.Guard"), false);
	TestEqual(TEXT("Failed move is visible"), Scenes->GetNPCSceneStatus(TEXT("NPC.Guard")), ENPCSceneStatus::Failed);
	TestTrue(TEXT("Failed move restores location"), NPC->GetActorLocation().Equals(FVector(25.0, 0.0, 0.0), 0.1));
	return true;
}

#endif
