#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Editor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Items/WritingDesk.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::DailyWritingFlowTests
{
FDailyWritingOption MakeDefaultOption(const TCHAR* ID)
{
	FDailyWritingOption Option;
	Option.OptionID = ID;
	Option.bDefaultOption = true;
	return Option;
}

UDayDefinition* MakeDay()
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = 1;
	Day->RequiredWorkCount = 0;
	for (const FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		FDailyWritingSection Section;
		Section.SectionID = SectionID;
		Section.Options.Add(MakeDefaultOption(*FString::Printf(TEXT("%s.Default"), *SectionID.ToString())));
		Day->DailyWriting.Sections.Add(Section);
	}
	return Day;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDailyWritingDayFlowTest,
	"Dispatch.Writing.DayFlow.SubmissionGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDailyWritingDayFlowTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay();
	TestNotNull(TEXT("Day flow manager spawns"), Flow);
	if (!Flow || !Writing || !Day)
	{
		return false;
	}

	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions.Add(TSoftObjectPtr<UDayDefinition>(Day));
	TestTrue(TEXT("Starting a day activates its writing template"), Flow->StartDayFlow(1));
	TestEqual(TEXT("Writing subsystem follows the active day"), Writing->GetCurrentDay(), 1);
	TestFalse(TEXT("Unsubmitted writing blocks day transition"), Flow->CanEndCurrentDay());

	TestTrue(TEXT("Select event default"), Writing->SelectOption(TEXT("Event"), TEXT("Event.Default")));
	TestTrue(TEXT("Select people default"), Writing->SelectOption(TEXT("People"), TEXT("People.Default")));
	TestTrue(TEXT("Select judgement default"), Writing->SelectOption(TEXT("Judgement"), TEXT("Judgement.Default")));
	FSubmittedDailyRecord Record;
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	TestTrue(TEXT("Writing submits"), Writing->SubmitCurrentDay(Record));
	TestTrue(TEXT("Submitted writing unlocks day transition"), Flow->CanEndCurrentDay());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDailyWritingStateTreeApiTest,
	"Dispatch.Writing.StateTree.DirectDayDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDailyWritingStateTreeApiTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* Data = FStoryStateTreePublishWritingTaskInstanceData::StaticStruct();
	TestNull(TEXT("Writing StateTree task no longer exposes legacy QuestID"),
		FindFProperty<FNameProperty>(Data, TEXT("QuestID")));
	const FObjectPropertyBase* DayProperty = FindFProperty<FObjectPropertyBase>(Data, TEXT("DayDefinition"));
	TestNotNull(TEXT("Writing StateTree task exposes the day definition directly"), DayProperty);
	if (DayProperty)
	{
		TestEqual(TEXT("Writing task accepts day definitions"),
			DayProperty->PropertyClass.Get(), UDayDefinition::StaticClass());
	}
	const UClass* DeskClass = AWritingDesk::StaticClass();
	TestNotNull(TEXT("Writing desk exposes the authoritative daily submit action"),
		DeskClass->FindFunctionByName(TEXT("SubmitDailyWriting")));
	TestNull(TEXT("Writing desk no longer stores a legacy QuestID"),
		FindFProperty<FNameProperty>(DeskClass, TEXT("QuestID")));
	return true;
}

#endif
