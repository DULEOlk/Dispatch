#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Story/Flow/StoryStateTreeNodes.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDeliverLetterBlockingApiTest,
	"Dispatch.Story.DeliverLetter.BlockingApi",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDeliverLetterBlockingApiTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("Deliver letter exposes wait-until-opened option"),
		FindFProperty<FBoolProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("bWaitUntilOpened")));
	TestNotNull(TEXT("Deliver letter exposes fixed target ID"),
		FindFProperty<FNameProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("TargetID")));
	TestTrue(TEXT("Deliver letter can tick while waiting for gameplay"),
		FStoryStateTreeDeliverLetterTask().bShouldCallTick);
	return true;
}

#endif
