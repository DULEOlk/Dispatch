#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Widget/CompassWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCompassWidgetAngleMappingTest,
	"Dispatch.Widget.Compass.AngleMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCompassWidgetAngleMappingTest::RunTest(const FString& Parameters)
{
	bool bVisible = false;
	TestEqual(TEXT("Forward direction is centered"),
		UCompassWidget::CalculateHorizontalOffset(0.0f, 0.0f, 250.0f, 120.0f, bVisible), 0.0f);
	TestTrue(TEXT("Forward direction is visible"), bVisible);
	TestEqual(TEXT("East maps to the right"),
		UCompassWidget::CalculateHorizontalOffset(90.0f, 0.0f, 250.0f, 120.0f, bVisible), 187.5f);
	TestTrue(TEXT("East remains visible"), bVisible);
	UCompassWidget::CalculateHorizontalOffset(-179.0f, 179.0f, 250.0f, 120.0f, bVisible);
	TestTrue(TEXT("Angle mapping wraps across 180 degrees"), bVisible);
	UCompassWidget::CalculateHorizontalOffset(180.0f, 0.0f, 250.0f, 120.0f, bVisible);
	TestFalse(TEXT("Cardinal direction behind the player is hidden"), bVisible);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCompassWidgetMarkerMappingTest,
	"Dispatch.Widget.Compass.MarkerMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCompassWidgetMarkerMappingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Behind-right marker clamps to right edge"),
		UCompassWidget::CalculateClampedMarkerOffset(170.0f, 0.0f, 250.0f, 120.0f), 250.0f);
	TestEqual(TEXT("Behind-left marker clamps to left edge"),
		UCompassWidget::CalculateClampedMarkerOffset(-170.0f, 0.0f, 250.0f, 120.0f), -250.0f);
	return true;
}

#endif
