#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DayNight/ADayNightManager.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Interface/InteractInterface.h"
#include "Items/ABedInteractable.h"
#include "Story/StoryDirector.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBedInteractableApiTest,
	"Dispatch.Items.Bed.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableApiTest::RunTest(const FString& Parameters)
{
	const ABedInteractable* Defaults = GetDefault<ABedInteractable>();
	TestTrue(TEXT("Bed implements the interaction interface"),
		ABedInteractable::StaticClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestNotNull(TEXT("Bed has a static mesh component"), Defaults->FindComponentByClass<UStaticMeshComponent>());
	TestNotNull(TEXT("Bed has an interaction box component"), Defaults->FindComponentByClass<UBoxComponent>());
	TestFalse(TEXT("Bed does not tick"), Defaults->PrimaryActorTick.bCanEverTick);
	TestNotNull(TEXT("Bed exposes Interact"), ABedInteractable::StaticClass()->FindFunctionByName(TEXT("Interact")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBedInteractableStorySignalTest,
	"Dispatch.Items.Bed.SubmitsSleepSignal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableStorySignalTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	ADayNightManager* Environment = TestWorld->SpawnActor<ADayNightManager>();
	AStoryDirector* Director = TestWorld->SpawnActor<AStoryDirector>();
	ABedInteractable* Bed = TestWorld->SpawnActor<ABedInteractable>();
	if (!Environment || !Director || !Bed)
	{
		return false;
	}
	Environment->SetDayNight(false);
	Bed->Interact(nullptr);
	TestFalse(TEXT("Sleeping does not force a day/night change"), Environment->bIsDay);
	TestEqual(TEXT("Bed submits the sleep story trigger"),
		Director->LastSubmittedSignal.Trigger,
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.SleepRequested"), false));
	TestEqual(TEXT("Bed identifies itself as the source"),
		Director->LastSubmittedSignal.SourceID, FName(TEXT("Bed")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBedInteractableMissingDirectorTest,
	"Dispatch.Items.Bed.MissingStoryDirector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableMissingDirectorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!TestWorld)
	{
		return false;
	}
	ABedInteractable* Bed = TestWorld->SpawnActor<ABedInteractable>();
	TestNotNull(TEXT("Bed can exist without a director"), Bed);
	if (Bed)
	{
		Bed->Interact(nullptr);
	}
	return true;
}

#endif
