#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionTypes.h"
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
	TestEqual(TEXT("Item count query returns stacked amount"), TestPlayer->GetItemCount(TEXT("Apple")), 2);
	TestEqual(TEXT("Unknown item count is zero"), TestPlayer->GetItemCount(TEXT("Missing")), 0);

	FCommissionItemAmount RemoveApple;
	RemoveApple.ItemID = TEXT("Apple");
	RemoveApple.Count = 1;
	FCommissionItemAmount GrantBanana;
	GrantBanana.ItemID = TEXT("Banana");
	GrantBanana.Count = 2;
	TestTrue(
		TEXT("Valid inventory transaction preflights"),
		TestPlayer->CanApplyItemTransaction({RemoveApple}, {GrantBanana}));
	TestTrue(
		TEXT("Valid inventory transaction commits"),
		TestPlayer->ApplyItemTransaction({RemoveApple}, {GrantBanana}));
	TestEqual(TEXT("Transaction removes exact item count"), TestPlayer->GetItemCount(TEXT("Apple")), 1);
	TestEqual(TEXT("Transaction grants exact item count"), TestPlayer->GetItemCount(TEXT("Banana")), 3);

	const TArray<FDispatchItemInfo> BeforeRejectedTransaction = TestPlayer->GetInventoryItems();
	FCommissionItemAmount RemoveMissing;
	RemoveMissing.ItemID = TEXT("Missing");
	RemoveMissing.Count = 1;
	TestFalse(
		TEXT("Missing removal fails preflight"),
		TestPlayer->CanApplyItemTransaction({RemoveMissing}, {}));
	TestFalse(
		TEXT("Missing removal rejects transaction"),
		TestPlayer->ApplyItemTransaction({RemoveMissing}, {}));
	TestEqual(TEXT("Rejected transaction preserves entry count"), TestPlayer->GetInventoryItems().Num(), BeforeRejectedTransaction.Num());
	for (int32 Index = 0; Index < BeforeRejectedTransaction.Num(); ++Index)
	{
		TestEqual(TEXT("Rejected transaction preserves item ID"), TestPlayer->GetInventoryItems()[Index].ItemID, BeforeRejectedTransaction[Index].ItemID);
		TestEqual(TEXT("Rejected transaction preserves item count"), TestPlayer->GetInventoryItems()[Index].Count, BeforeRejectedTransaction[Index].Count);
	}

	FCommissionItemAmount InvalidAmount;
	InvalidAmount.ItemID = TEXT("Apple");
	InvalidAmount.Count = 0;
	TestFalse(TEXT("Zero item amount is invalid"), TestPlayer->ApplyItemTransaction({InvalidAmount}, {}));

	return true;
}

#endif
