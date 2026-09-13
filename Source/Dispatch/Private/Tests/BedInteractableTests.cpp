#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DayNight/ADayNightManager.h"
#include "Editor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Interface/InteractInterface.h"
#include "Items/ABedInteractable.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"
#include "Tests/AutomationEditorCommon.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::BedInteractableTests
{
UDayDefinition* MakeWritingDay(const int32 DayNumber)
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = DayNumber;
	for (const FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		FDailyWritingSection Section;
		Section.SectionID = SectionID;
		FDailyWritingOption Option;
		Option.OptionID = FName(*(SectionID.ToString() + TEXT(".Default")));
		Option.bDefaultOption = true;
		Section.Options.Add(Option);
		Day->DailyWriting.Sections.Add(Section);
	}
	return Day;
}
}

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
	FBedInteractableSleepTransactionTest,
	"Dispatch.Items.Bed.SleepTransaction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBedInteractableSleepTransactionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::BedInteractableTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	AStoryDirector* Director = World ? World->SpawnActor<AStoryDirector>() : nullptr;
	ABedInteractable* Bed = World ? World->SpawnActor<ABedInteractable>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	if (!Flow || !Director || !Bed || !Writing || !State)
	{
		return false;
	}

	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions = {MakeWritingDay(1), MakeWritingDay(2)};
	Flow->MaxDays = 2;
	TestTrue(TEXT("Bed transaction day starts"), Flow->StartDayFlow(1));
	TestTrue(TEXT("Bed transaction requests end day"), Flow->RequestEndCurrentDay());
	for (const FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		TestTrue(TEXT("Default writing option selects"), Writing->SelectOption(
			SectionID, FName(*(SectionID.ToString() + TEXT(".Default")))));
	}
	FSubmittedDailyRecord Record;
	TestTrue(TEXT("Bed transaction writing submits"), Writing->SubmitCurrentDay(Record));

	Bed->Interact(nullptr);
	TestEqual(TEXT("Bed advances the submitted end-day transaction"), Flow->CurrentDay, 2);
	TestEqual(TEXT("Bed restores free-play on the new day"), Flow->Phase, EStoryDayPhase::PlayingDay);
	Bed->Interact(nullptr);
	TestEqual(TEXT("Repeated bed interaction cannot advance twice"), Flow->CurrentDay, 2);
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
