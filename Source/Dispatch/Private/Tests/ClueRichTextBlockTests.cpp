#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/RichTextBlock.h"
#include "UObject/UnrealType.h"
#include "Widget/ClueRichTextBlock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueRichTextMetadataTest,
	"Dispatch.Widget.ClueRichTextBlock.Metadata",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueRichTextMetadataTest::RunTest(const FString& Parameters)
{
	FName ClueID = NAME_None;
	const TMap<FString, FString> ValidMetadata = {
		{TEXT("id"), TEXT("Clue.Day01.MerchantMissing")}
	};
	TestTrue(
		TEXT("Non-empty clue metadata is accepted"),
		Dispatch::ClueText::TryGetClueID(ValidMetadata, ClueID));
	TestEqual(
		TEXT("Parsed clue metadata preserves the ID"),
		ClueID,
		FName(TEXT("Clue.Day01.MerchantMissing")));

	ClueID = TEXT("Stale.Value");
	TestFalse(
		TEXT("Missing clue ID is rejected"),
		Dispatch::ClueText::TryGetClueID(TMap<FString, FString>(), ClueID));
	TestTrue(TEXT("Missing clue ID clears output"), ClueID.IsNone());

	ClueID = TEXT("Stale.Value");
	const TMap<FString, FString> EmptyMetadata = {
		{TEXT("id"), FString()}
	};
	TestFalse(
		TEXT("Empty clue ID is rejected"),
		Dispatch::ClueText::TryGetClueID(EmptyMetadata, ClueID));
	TestTrue(TEXT("Empty clue ID clears output"), ClueID.IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueRichTextApiTest,
	"Dispatch.Widget.ClueRichTextBlock.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueRichTextApiTest::RunTest(const FString& Parameters)
{
	TestTrue(
		TEXT("Clue text control remains a standard rich text block"),
		UClueRichTextBlock::StaticClass()->IsChildOf(URichTextBlock::StaticClass()));
	TestNotNull(
		TEXT("Blueprint receives clue click results"),
		FindFProperty<FMulticastDelegateProperty>(UClueRichTextBlock::StaticClass(), TEXT("OnClueClicked")));
	TestNotNull(
		TEXT("Blueprint can route a clue ID through the control"),
		UClueRichTextBlock::StaticClass()->FindFunctionByName(TEXT("CollectClue")));
	TestNotNull(
		TEXT("Designer can configure clue color"),
		FindFProperty<FStructProperty>(UClueRichTextBlock::StaticClass(), TEXT("ClueColor")));
	TestNotNull(
		TEXT("Designer can configure clue underline"),
		FindFProperty<FStructProperty>(UClueRichTextBlock::StaticClass(), TEXT("ClueUnderlineStyle")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueRichTextBlueprintStyleTest,
	"Dispatch.Widget.ClueRichTextBlock.BlueprintStyle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueRichTextBlueprintStyleTest::RunTest(const FString& Parameters)
{
	UClueRichTextBlock* Widget = NewObject<UClueRichTextBlock>();
	TestNotNull(TEXT("Clue rich text block can be created"), Widget);
	if (!Widget)
	{
		return false;
	}

	FTextBlockStyle BlueprintStyle;
	BlueprintStyle.SetFont(FSlateFontInfo(nullptr, 37, TEXT("Chinese")));
	BlueprintStyle.SetColorAndOpacity(FLinearColor(0.9f, 0.8f, 0.7f, 1.0f));
	Widget->SetDefaultTextStyle(BlueprintStyle);

	const FTextBlockStyle UndiscoveredStyle = Widget->BuildUndiscoveredClueStyle().TextStyle;
	TestEqual(
		TEXT("Undiscovered clue inherits the Blueprint font size"),
		UndiscoveredStyle.Font.Size,
		37.0f);
	TestEqual(
		TEXT("Undiscovered clue inherits the Blueprint typeface"),
		UndiscoveredStyle.Font.TypefaceFontName,
		FName(TEXT("Chinese")));

	const FTextBlockStyle CollectedStyle = Widget->BuildCollectedClueStyle();
	TestEqual(
		TEXT("Collected clue inherits the Blueprint font size"),
		CollectedStyle.Font.Size,
		37.0f);

	const FTextBlockStyle SafeStyle = Widget->GetSafeDefaultTextStyle();
	TestEqual(
		TEXT("Fallback clue inherits the Blueprint font size"),
		SafeStyle.Font.Size,
		37.0f);
	return true;
}

#endif

