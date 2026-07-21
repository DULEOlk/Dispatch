#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"

#include "Story/Flow/StoryStateTreeNodes.h"
#include "Story/StoryDirector.h"

namespace
{
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_StorySignalWaitTest, "Story.Test.SignalWait");

FStorySignal MakeSignal(const TCHAR* Trigger, const FName SourceID, const FName ContextName, const int32 ContextValue)
{
	FStorySignal Signal;
	Signal.Trigger = TAG_StorySignalWaitTest;
	Signal.SourceID = SourceID;
	Signal.ContextName = ContextName;
	Signal.ContextValue = ContextValue;
	return Signal;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStorySignalWaitMatchingTest,
	"Dispatch.Story.SignalWait.Matching",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStorySignalWaitMatchingTest::RunTest(const FString& Parameters)
{
	FStoryStateTreeWaitForSignalTaskInstanceData Filter;
	Filter.Trigger = TAG_StorySignalWaitTest;
	const FStorySignal Signal = MakeSignal(
		TEXT("Story.Trigger.MailRead"), TEXT("Mailbox"), TEXT("Letter_Day01_Intro"), 7);

	TestTrue(TEXT("Trigger alone matches"), FStoryStateTreeWaitForSignalTask::Matches(Signal, Filter));
	Filter.SourceID = TEXT("OtherSource");
	TestFalse(TEXT("Configured source must match"), FStoryStateTreeWaitForSignalTask::Matches(Signal, Filter));
	Filter.SourceID = TEXT("Mailbox");
	Filter.ContextName = TEXT("OtherLetter");
	TestFalse(TEXT("Configured context name must match"), FStoryStateTreeWaitForSignalTask::Matches(Signal, Filter));
	Filter.ContextName = TEXT("Letter_Day01_Intro");
	Filter.bMatchContextValue = true;
	Filter.ContextValue = 6;
	TestFalse(TEXT("Enabled context value must match"), FStoryStateTreeWaitForSignalTask::Matches(Signal, Filter));
	Filter.ContextValue = 7;
	TestTrue(TEXT("All configured filters match"), FStoryStateTreeWaitForSignalTask::Matches(Signal, Filter));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStorySignalWaitHistoryTest,
	"Dispatch.Story.SignalWait.History",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStorySignalWaitHistoryTest::RunTest(const FString& Parameters)
{
	AStoryDirector* Director = NewObject<AStoryDirector>();
	const uint64 StartingSerial = Director->GetSubmittedSignalSerial();
	const FStorySignal Signal = MakeSignal(
		TEXT("Story.Trigger.MailRead"), TEXT("Mailbox"), TEXT("Letter_Day01_Intro"), 0);
	TestTrue(TEXT("Valid signal is submitted"), Director->SubmitStorySignal(Signal));
	TestEqual(TEXT("Signal serial advances"), Director->GetSubmittedSignalSerial(), StartingSerial + 1);
	TestTrue(TEXT("Matching signal is found after starting serial"),
		Director->HasMatchingSignalSince(
			StartingSerial, Signal.Trigger, Signal.SourceID, Signal.ContextName, false, 0));
	TestFalse(TEXT("Earlier signal is not reused by a later wait"),
		Director->HasMatchingSignalSince(
			Director->GetSubmittedSignalSerial(), Signal.Trigger, Signal.SourceID, Signal.ContextName, false, 0));
	return true;
}

#endif
