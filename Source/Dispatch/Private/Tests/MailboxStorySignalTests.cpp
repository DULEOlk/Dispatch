#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Items/Mailbox.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMailboxStorySignalTest,
	"Dispatch.Items.Mailbox.StorySignal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxStorySignalTest::RunTest(const FString& Parameters)
{
	const FStorySignal Signal = AMailbox::BuildLetterOpenedSignal(TEXT("Letter_Day01_Intro"));
	TestTrue(TEXT("Mail-open tag is registered"), Signal.Trigger.IsValid());
	TestEqual(TEXT("Mailbox is the generic signal source"), Signal.SourceID, FName(TEXT("Mailbox")));
	TestEqual(TEXT("Letter ID is preserved as context"),
		Signal.ContextName, FName(TEXT("Letter_Day01_Intro")));
	return true;
}

#endif
