#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Engine/Texture2D.h"
#include "Items/Item.h"
#include "Quest/LetterDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLetterDefinitionValidationTest,
	"Dispatch.Inventory.LetterDefinition.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLetterDefinitionValidationTest::RunTest(const FString& Parameters)
{
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	TestFalse(TEXT("An empty letter definition is invalid"), Letter->IsDefinitionValid());

	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	TestFalse(TEXT("A letter without a title is invalid"), Letter->IsDefinitionValid());

	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	TestTrue(TEXT("A letter with an ID and title is valid"), Letter->IsDefinitionValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLetterDefinitionInventoryEntryTest,
	"Dispatch.Inventory.LetterDefinition.InventoryEntry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLetterDefinitionInventoryEntryTest::RunTest(const FString& Parameters)
{
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	Letter->InventorySummary = FText::FromString(TEXT("A sealed letter from the merchant."));
	Letter->InventoryIcon = NewObject<UTexture2D>();

	const FDispatchItemInfo Item = Letter->MakeInventoryItemInfo();
	TestEqual(TEXT("The inventory ID comes from the letter ID"), Item.ItemID, Letter->LetterID);
	TestEqual(TEXT("The inventory name comes from the title"), Item.ItemName.ToString(), Letter->Title.ToString());
	TestEqual(TEXT("The inventory description uses the short summary"),
		Item.Description.ToString(), Letter->InventorySummary.ToString());
	TestEqual(TEXT("The inventory icon comes from the definition"), Item.Icon, Letter->InventoryIcon.Get());
	TestEqual(TEXT("A collected letter has one copy"), Item.Count, 1);
	TestEqual(TEXT("Letters cannot stack"), Item.MaxStack, 1);
	TestEqual(TEXT("The inventory entry keeps its source definition"),
		AItem::GetLetterDefinitionFromItemInfo(Item), Letter);

	FDispatchItemInfo Material;
	TestNull(TEXT("Ordinary material entries do not resolve as letters"),
		AItem::GetLetterDefinitionFromItemInfo(Material));
	return true;
}

#endif
