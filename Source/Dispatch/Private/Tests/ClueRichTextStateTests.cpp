#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/ReadableContentTypes.h"
#include "Widget/ClueRichTextBlock.h"
#include "Widgets/SWidget.h"

namespace Dispatch::ClueRichTextStateTests
{
int32 CountHyperlinkWidgets(const TSharedRef<SWidget>& Widget)
{
	int32 Count = Widget->GetTypeAsString().Contains(TEXT("Hyperlink")) ? 1 : 0;
	FChildren* Children = Widget->GetChildren();
	if (!Children)
	{
		return Count;
	}

	for (int32 ChildIndex = 0; ChildIndex < Children->Num(); ++ChildIndex)
	{
		Count += CountHyperlinkWidgets(Children->GetChildAt(ChildIndex));
	}
	return Count;
}

UClueSubsystem* MakeClueSubsystem()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow Definition;
	Definition.Title = FText::FromString(TEXT("Merchant did not return"));
	Table->AddRow(TEXT("Clue.Day01.MerchantMissing"), Definition);

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* ClueSubsystem = NewObject<UClueSubsystem>(GameInstance);
	ClueSubsystem->SetClueTableForTesting(Table);
	return ClueSubsystem;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueRichTextStateStyleTest,
	"Dispatch.Widget.ClueRichTextBlock.StateStyle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueRichTextStateStyleTest::RunTest(const FString& Parameters)
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow Definition;
	Definition.Title = FText::FromString(TEXT("Merchant did not return"));
	Table->AddRow(TEXT("Clue.Day01.MerchantMissing"), Definition);

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* ClueSubsystem = NewObject<UClueSubsystem>(GameInstance);
	ClueSubsystem->SetClueTableForTesting(Table);

	UClueRichTextBlock* Widget = NewObject<UClueRichTextBlock>();
	Widget->SetClueSubsystemForTesting(ClueSubsystem);

	const FHyperlinkStyle UndiscoveredStyle = Widget->BuildUndiscoveredClueStyle();
	TestEqual(
		TEXT("Undiscovered clue uses the current body text color"),
		UndiscoveredStyle.TextStyle.ColorAndOpacity.GetSpecifiedColor(),
		Widget->GetSafeDefaultTextStyle().ColorAndOpacity.GetSpecifiedColor());
	TestTrue(TEXT("Known uncollected clue is collectible"), Widget->CanCollectClue(TEXT("Clue.Day01.MerchantMissing")));
	TestTrue(TEXT("Known clue collects through clue subsystem"), Widget->CollectClue(TEXT("Clue.Day01.MerchantMissing")));
	TestTrue(TEXT("Widget sees collected state"), Widget->IsClueCollected(TEXT("Clue.Day01.MerchantMissing")));
	TestFalse(TEXT("Collected clue is no longer collectible by its text run"), Widget->CanCollectClue(TEXT("Clue.Day01.MerchantMissing")));

	const FTextBlockStyle CollectedStyle = Widget->BuildCollectedClueStyle();
	TestEqual(
		TEXT("Collected clue uses configured grey color"),
		CollectedStyle.ColorAndOpacity.GetSpecifiedColor(),
		Widget->CollectedClueColor.GetSpecifiedColor());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueRichTextExternalCollectionRefreshTest,
	"Dispatch.Widget.ClueRichTextBlock.ExternalCollectionRefresh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueRichTextExternalCollectionRefreshTest::RunTest(const FString& Parameters)
{
	UClueSubsystem* ClueSubsystem = Dispatch::ClueRichTextStateTests::MakeClueSubsystem();
	UClueRichTextBlock* Widget = NewObject<UClueRichTextBlock>();
	Widget->SetClueSubsystemForTesting(ClueSubsystem);
	Widget->SetText(FText::FromString(FString::Printf(
		TEXT("Read <clue id=%cClue.Day01.MerchantMissing%c>the final sighting</> now."),
		TCHAR(34),
		TCHAR(34))));

	const TSharedRef<SWidget> SlateWidget = Widget->TakeWidget();
	SlateWidget->SlatePrepass();
	TestEqual(
		TEXT("Uncollected known clue renders as one clickable hyperlink"),
		Dispatch::ClueRichTextStateTests::CountHyperlinkWidgets(SlateWidget),
		1);

	TestTrue(
		TEXT("The same clue can be collected by another readable surface"),
		ClueSubsystem->CollectClue(TEXT("Clue.Day01.MerchantMissing")));
	SlateWidget->SlatePrepass();
	TestEqual(
		TEXT("External collection refreshes this widget into non-clickable collected text"),
		Dispatch::ClueRichTextStateTests::CountHyperlinkWidgets(SlateWidget),
		0);
	return true;
}

#endif
