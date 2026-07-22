#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Story/Flow/StoryStateTreeNodes.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDeliverLetterResponsibilityTest,
	"Dispatch.Story.DeliverLetter.Responsibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDeliverLetterResponsibilityTest::RunTest(const FString& Parameters)
{
	TestNull(TEXT("Deliver letter does not own wait-until-opened state"),
		FindFProperty<FBoolProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("bWaitUntilOpened")));
	TestNull(TEXT("Deliver letter does not own a compass target"),
		FindFProperty<FNameProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("TargetID")));
	TestFalse(TEXT("Deliver letter completes immediately without ticking"),
		FStoryStateTreeDeliverLetterTask().bShouldCallTick);
	return true;
}

#endif
