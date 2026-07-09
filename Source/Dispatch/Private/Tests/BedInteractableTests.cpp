#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DayNight/ADayNightManager.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Interface/InteractInterface.h"
#include "Items/ABedInteractable.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBedInteractableApiTest, "Dispatch.Items.Bed.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableApiTest::RunTest(const FString& Parameters)
{
	const ABedInteractable* Defaults = GetDefault<ABedInteractable>();

	TestTrue(TEXT("Bed implements the interaction interface"), ABedInteractable::StaticClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestNotNull(TEXT("Bed has a static mesh component"), Defaults->FindComponentByClass<UStaticMeshComponent>());
	TestNotNull(TEXT("Bed has an interaction box component"), Defaults->FindComponentByClass<UBoxComponent>());
	TestFalse(TEXT("Bed does not tick by default"), Defaults->PrimaryActorTick.bCanEverTick);
	TestEqual(TEXT("Bed interact prompt"), Defaults->GetInteractText_Implementation().ToString(), FString(TEXT("E \u7761\u89C9")));

	UFunction* InteractFunction = ABedInteractable::StaticClass()->FindFunctionByName(TEXT("Interact"));
	TestNotNull(TEXT("Bed exposes Interact"), InteractFunction);
	if (InteractFunction)
	{
		TestTrue(TEXT("Interact is blueprint callable"), InteractFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBedInteractableDayNightBehaviorTest, "Dispatch.Items.Bed.DayNightBehavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableDayNightBehaviorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADayNightManager* DayNightManager = TestWorld->SpawnActor<ADayNightManager>();
	ABedInteractable* Bed = TestWorld->SpawnActor<ABedInteractable>();
	TestNotNull(TEXT("Day night manager spawned"), DayNightManager);
	TestNotNull(TEXT("Bed spawned"), Bed);
	if (!DayNightManager || !Bed)
	{
		return false;
	}

	DayNightManager->CurrentDay = 1;
	DayNightManager->SetDayNight(true);
	Bed->Interact(nullptr);

	TestFalse(TEXT("Using bed during day ends the current day"), DayNightManager->bIsDay);
	TestEqual(TEXT("Ending the current day does not increment CurrentDay"), DayNightManager->CurrentDay, 1);

	Bed->Interact(nullptr);

	TestTrue(TEXT("Using bed during night starts the next day"), DayNightManager->bIsDay);
	TestEqual(TEXT("Starting the next day increments CurrentDay"), DayNightManager->CurrentDay, 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBedInteractableMissingManagerTest, "Dispatch.Items.Bed.MissingManager", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableMissingManagerTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ABedInteractable* Bed = TestWorld->SpawnActor<ABedInteractable>();
	TestNotNull(TEXT("Bed spawned without a manager"), Bed);
	if (!Bed)
	{
		return false;
	}

	Bed->Interact(nullptr);

	return true;
}

#endif


