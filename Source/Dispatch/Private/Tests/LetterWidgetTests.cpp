#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/PlayerCharacter.h"
#include "Items/Mailbox.h"
#include "Quest/LetterDefinition.h"
#include "Tests/DispatchTestUserWidget.h"
#include "Widget/LetterWidgetBase.h"

#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLetterWidgetBodyFormattingTest,
	"Dispatch.UI.LetterWidget.BodyFormatting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLetterWidgetBodyFormattingTest::RunTest(const FString& Parameters)
{
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->InventorySummary = FText::FromString(TEXT("Fallback summary"));
	TestEqual(
		TEXT("A letter without content uses its inventory summary"),
		ULetterWidgetBase::BuildLetterBody(Letter).ToString(),
		FString(TEXT("Fallback summary")));

	FLetterContentSegment FirstSegment;
	FirstSegment.Text = FText::FromString(TEXT("First paragraph"));
	FLetterContentSegment EmptySegment;
	FLetterContentSegment SecondSegment;
	SecondSegment.Text = FText::FromString(TEXT("Second paragraph"));
	Letter->ContentSegments = {FirstSegment, EmptySegment, SecondSegment};
	TestEqual(
		TEXT("Readable segments are separated by one blank line"),
		ULetterWidgetBase::BuildLetterBody(Letter).ToString(),
		FString(TEXT("First paragraph\n\nSecond paragraph")));
	TestTrue(
		TEXT("A null letter produces empty body text"),
		ULetterWidgetBase::BuildLetterBody(nullptr).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLetterWidgetInitializationTest,
	"Dispatch.UI.LetterWidget.Initialization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLetterWidgetInitializationTest::RunTest(const FString& Parameters)
{
	ULetterWidgetBase* Widget = NewObject<ULetterWidgetBase>();
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	TestFalse(
		TEXT("An invalid letter cannot initialize the reader"),
		Widget->InitializeLetter(Letter, nullptr, nullptr));
	TestNull(TEXT("Rejected initialization stores no letter"), Widget->GetCurrentLetter());

	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	TestTrue(
		TEXT("A collected-letter presentation does not require a mailbox"),
		Widget->InitializeLetter(Letter, nullptr, nullptr));
	TestEqual(TEXT("Initialization stores the source definition"), Widget->GetCurrentLetter(), Letter);
	UDispatchTestUserWidget* ReturnWidget = NewObject<UDispatchTestUserWidget>();
	Widget->SetReturnWidget(ReturnWidget);
	TestEqual(TEXT("Inventory readers retain their return widget"),
		Widget->GetReturnWidget(), static_cast<UUserWidget*>(ReturnWidget));
	TestTrue(TEXT("An inventory reader closes without mailbox collection"),
		Widget->CloseLetter());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLetterWidgetReturnToNotebookInputModeTest,
	"Dispatch.UI.LetterWidget.ReturnToNotebookInputMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLetterWidgetReturnToNotebookInputModeTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADispatchTestPlayerController* Controller = TestWorld
		? TestWorld->SpawnActor<ADispatchTestPlayerController>()
		: nullptr;
	UDispatchTestUserWidget* Notebook = NewObject<UDispatchTestUserWidget>();
	UDispatchTestLetterWidget* LetterWidget =
		NewObject<UDispatchTestLetterWidget>();
	TestNotNull(TEXT("Test world exists"), TestWorld);
	TestNotNull(TEXT("Recording player controller exists"), Controller);
	TestNotNull(TEXT("Return notebook exists"), Notebook);
	TestNotNull(TEXT("Letter widget exists"), LetterWidget);
	if (!TestWorld || !Controller || !Notebook || !LetterWidget)
	{
		return false;
	}

	ULetterDefinition* Letter = NewObject<ULetterDefinition>(LetterWidget);
	Letter->LetterID = TEXT("Letter.InputMode.Return");
	Letter->Title = FText::FromString(TEXT("Input mode test"));
	TestTrue(TEXT("Letter reader initializes"),
		LetterWidget->InitializeLetter(Letter, nullptr, nullptr));
	Notebook->SetIsFocusable(true);
	LetterWidget->SetIsFocusable(true);
	LetterWidget->SetReturnWidget(Notebook);
	LetterWidget->SetPlayerControllerForTest(Controller);
	LetterWidget->SetReturnWidgetActiveForTest(true);
	LetterWidget->ActivateInputModeForTest();
	TestTrue(TEXT("Letter reader closes back to its notebook"),
		LetterWidget->CloseLetter());
	TestEqual(
		TEXT("Returning to the notebook keeps gameplay actions such as J enabled"),
		Controller->GetLastInputModeDebugName(),
		FString(TEXT("Game and UI")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLetterWidgetMailboxCloseTest,
	"Dispatch.UI.LetterWidget.MailboxClose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLetterWidgetMailboxCloseTest::RunTest(const FString& Parameters)
{
	AMailbox* Mailbox = NewObject<AMailbox>();
	APlayerCharacter* Player = NewObject<APlayerCharacter>();
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	TestTrue(TEXT("Fixture mailbox accepts the letter"), Mailbox->DeliverLetter(Letter));

	ULetterWidgetBase* Widget = NewObject<ULetterWidgetBase>();
	TestTrue(
		TEXT("Mailbox presentation initializes with its reader"),
		Widget->InitializeLetter(Letter, Mailbox, Player));
	TestTrue(TEXT("Closing completes mailbox reading"), Widget->CloseLetter());
	TestEqual(
		TEXT("Closing collects the source definition"),
		Player->FindCollectedLetter(Letter->LetterID),
		Letter);
	TestFalse(TEXT("Closing empties the mailbox"), Mailbox->bHasLetter);
	TestFalse(TEXT("A completed widget cannot close twice"), Widget->CloseLetter());
	TestEqual(TEXT("Repeated close creates no duplicate"), Player->GetInventoryItems().Num(), 1);

	AMailbox* ChangedMailbox = NewObject<AMailbox>();
	APlayerCharacter* ChangedPlayer = NewObject<APlayerCharacter>();
	ULetterDefinition* OriginallyDisplayed = NewObject<ULetterDefinition>();
	OriginallyDisplayed->LetterID = TEXT("Letter.OriginallyDisplayed");
	OriginallyDisplayed->Title = FText::FromString(TEXT("Original"));
	ULetterDefinition* Replacement = NewObject<ULetterDefinition>();
	Replacement->LetterID = TEXT("Letter.Replacement");
	Replacement->Title = FText::FromString(TEXT("Replacement"));
	TestTrue(TEXT("Second fixture mailbox accepts its original letter"),
		ChangedMailbox->DeliverLetter(OriginallyDisplayed));
	ULetterWidgetBase* MismatchedWidget = NewObject<ULetterWidgetBase>();
	TestFalse(TEXT("A widget cannot initialize with a letter not held by its mailbox"),
		MismatchedWidget->InitializeLetter(Replacement, ChangedMailbox, ChangedPlayer));
	ULetterWidgetBase* ChangedWidget = NewObject<ULetterWidgetBase>();
	TestTrue(TEXT("Second widget initializes against the original letter"),
		ChangedWidget->InitializeLetter(OriginallyDisplayed, ChangedMailbox, ChangedPlayer));
	TestTrue(TEXT("Mailbox can receive a later replacement"),
		ChangedMailbox->DeliverLetter(Replacement));
	TestFalse(TEXT("Closing refuses to collect a letter different from the displayed one"),
		ChangedWidget->CloseLetter());
	TestNull(TEXT("A mismatched close collects neither definition"),
		ChangedPlayer->FindCollectedLetter(Replacement->LetterID));
	TestEqual(TEXT("A mismatched close preserves the replacement in the mailbox"),
		ChangedMailbox->CurrentLetter.Get(), Replacement);
	return true;
}

#endif
