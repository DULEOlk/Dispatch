#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Items/Mailbox.h"
#include "Story/Navigation/StoryNavigationTargetComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMailboxNavigationTargetTest,
	"Dispatch.Items.Mailbox.NavigationTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxNavigationTargetTest::RunTest(const FString& Parameters)
{
	const AMailbox* Mailbox = GetDefault<AMailbox>();
	TestNotNull(TEXT("Mailbox owns a fixed story navigation target"), Mailbox->StoryNavigationTarget.Get());
	if (Mailbox->StoryNavigationTarget)
	{
		TestEqual(TEXT("Mailbox target has the stable default ID"),
			Mailbox->StoryNavigationTarget->TargetID, FName(TEXT("Location.Mailbox.Main")));
	}
	return true;
}

#endif
