#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Items/Pickup/PickupItems.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPickupItemsInteractTextTest, "Dispatch.Items.Pickup.InteractText", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPickupItemsInteractTextTest::RunTest(const FString& Parameters)
{
	const APickupItems* PickupDefaults = GetDefault<APickupItems>();

	TestEqual(TEXT("Pickup item interact prompt"), PickupDefaults->GetInteractText_Implementation().ToString(), FString(TEXT("E \u62FE\u53D6")));

	return true;
}

#endif