#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/PlayerCharacter.h"
#include "Items/Item.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerInventoryAddItemTest, "Dispatch.Inventory.AddItem", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerInventoryAddItemTest::RunTest(const FString& Parameters)
{
	APlayerCharacter* TestPlayer = NewObject<APlayerCharacter>();
	TestNotNull(TEXT("Test player can be created"), TestPlayer);
	if (!TestPlayer)
	{
		return false;
	}

	FDispatchItemInfo AppleInfo;
	AppleInfo.ItemID = TEXT("Apple");
	AppleInfo.Description = FText::FromString(TEXT("A normal apple."));
	AppleInfo.Count = 1;
	AppleInfo.MaxStack = 2;

	TestPlayer->AddItem(AppleInfo);
	TestEqual(TEXT("First item creates one inventory entry"), TestPlayer->GetInventoryItems().Num(), 1);
	TestEqual(TEXT("First item count is preserved"), TestPlayer->GetInventoryItems()[0].Count, 1);
	TestEqual(TEXT("Description is preserved"), TestPlayer->GetInventoryItems()[0].Description.ToString(), FString(TEXT("A normal apple.")));

	TestPlayer->AddItem(AppleInfo);
	TestEqual(TEXT("Matching ItemID stacks into the existing entry"), TestPlayer->GetInventoryItems().Num(), 1);
	TestEqual(TEXT("Matching ItemID increments count"), TestPlayer->GetInventoryItems()[0].Count, 2);

	TestPlayer->AddItem(AppleInfo);
	TestEqual(TEXT("Full matching stack does not create overflow entry"), TestPlayer->GetInventoryItems().Num(), 1);
	TestEqual(TEXT("Full matching stack keeps max count"), TestPlayer->GetInventoryItems()[0].Count, 2);

	FDispatchItemInfo BananaInfo;
	BananaInfo.ItemID = TEXT("Banana");
	BananaInfo.Count = 1;
	BananaInfo.MaxStack = 99;

	TestPlayer->AddItem(BananaInfo);
	TestEqual(TEXT("Different ItemID creates a new entry"), TestPlayer->GetInventoryItems().Num(), 2);

	return true;
}

#endif
