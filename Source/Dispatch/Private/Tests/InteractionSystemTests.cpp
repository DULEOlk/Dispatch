#if WITH_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Actors/InteractableDoor.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Interactable/DoorTeleportActor.h"
#include "Interface/InteractInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractableDoorTest, "Dispatch.Interaction.InteractableDoor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInteractableDoorTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	AInteractableDoor* Door = World->SpawnActor<AInteractableDoor>();
	TestNotNull(TEXT("Door should be spawned"), Door);
	if (!Door)
	{
		return false;
	}

	const FString ExpectedPrompt = FString(TEXT("\u6309 E \u8fdb\u5165"));
	TestTrue(TEXT("Door should implement IInteractInterface"), Door->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestEqual(TEXT("Door prompt text"), IInteractInterface::GetInteractTextFromObject(Door).ToString(), ExpectedPrompt);

	Door->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoorTeleportActorSetupTest, "Dispatch.Interaction.DoorTeleportActor.Setup", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoorTeleportActorSetupTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	ADoorTeleportActor* Door = World->SpawnActor<ADoorTeleportActor>();
	TestNotNull(TEXT("Door teleport actor should be spawned"), Door);
	if (!Door)
	{
		return false;
	}

	TestTrue(TEXT("Door teleport actor should implement IInteractInterface"), Door->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestNotNull(TEXT("Door teleport actor should have a root scene component"), Door->Root);
	TestNotNull(TEXT("Door teleport actor should have an interaction box"), Door->InteractionBox);
	TestEqual(TEXT("Interaction box should attach to root"), Door->InteractionBox->GetAttachParent(), Door->Root);

	Door->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCurrentInteractableTest, "Dispatch.Interaction.PlayerCurrentInteractable", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCurrentInteractableTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	ADoorTeleportActor* Door = World->SpawnActor<ADoorTeleportActor>();
	AActor* UnrelatedActor = World->SpawnActor<AActor>();
	TestNotNull(TEXT("Player should be spawned"), Player);
	TestNotNull(TEXT("Door should be spawned"), Door);
	TestNotNull(TEXT("Unrelated actor should be spawned"), UnrelatedActor);
	if (!Player || !Door || !UnrelatedActor)
	{
		return false;
	}

	Player->SetCurrentInteractable(Door);
	TestTrue(TEXT("Player should store the current interactable object"), Player->GetCurrentInteractableActor() == Door);

	Player->ClearCurrentInteractable(UnrelatedActor);
	TestTrue(TEXT("Unrelated object should not clear current interactable"), Player->GetCurrentInteractableActor() == Door);

	Player->ClearCurrentInteractable(Door);
	TestNull(TEXT("Matching object should clear current interactable"), Player->GetCurrentInteractableActor());

	UnrelatedActor->Destroy();
	Door->Destroy();
	Player->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoorTeleportActorTargetActorTest, "Dispatch.Interaction.DoorTeleportActor.TargetActor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoorTeleportActorTargetActorTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	ADoorTeleportActor* Door = World->SpawnActor<ADoorTeleportActor>();
	APlayerCharacter* Interactor = World->SpawnActor<APlayerCharacter>();
	APlayerCharacter* Target = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Door should be spawned"), Door);
	TestNotNull(TEXT("Interactor should be spawned"), Interactor);
	TestNotNull(TEXT("Target should be spawned"), Target);
	if (!Door || !Interactor || !Target)
	{
		return false;
	}

	const FVector TargetLocation(120.0f, -340.0f, 56.0f);
	const FRotator TargetRotation(0.0f, 135.0f, 0.0f);
	Target->TeleportTo(TargetLocation, TargetRotation, false, true);

	Door->bUseLevelTravel = false;
	Door->TargetActor = Target;

	IInteractInterface::Execute_Interact(Door, Interactor);

	TestEqual(TEXT("Interactor should move to target actor location"), Interactor->GetActorLocation(), TargetLocation, 0.1f);
	TestTrue(TEXT("Interactor should rotate to target actor rotation"), Interactor->GetActorRotation().Equals(TargetRotation, 0.1f));

	Target->Destroy();
	Interactor->Destroy();
	Door->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoorTeleportActorFallbackLocationTest, "Dispatch.Interaction.DoorTeleportActor.TargetLocation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoorTeleportActorFallbackLocationTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	ADoorTeleportActor* Door = World->SpawnActor<ADoorTeleportActor>();
	APlayerCharacter* Interactor = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Door should be spawned"), Door);
	TestNotNull(TEXT("Interactor should be spawned"), Interactor);
	if (!Door || !Interactor)
	{
		return false;
	}

	const FVector TargetLocation(-25.0f, 410.0f, 80.0f);
	Door->bUseLevelTravel = false;
	Door->TargetActor = nullptr;
	Door->TargetLocation = TargetLocation;

	IInteractInterface::Execute_Interact(Door, Interactor);

	TestEqual(TEXT("Interactor should move to fallback target location"), Interactor->GetActorLocation(), TargetLocation, 0.1f);

	Interactor->Destroy();
	Door->Destroy();
	return true;
}

#endif