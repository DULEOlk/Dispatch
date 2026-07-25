#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/ReadableContentTypes.h"
#include "Widget/ClueRichTextBlock.h"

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
		Widget->GetCurrentDefaultTextStyle().ColorAndOpacity.GetSpecifiedColor());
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

#endif
