#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "UObject/UnrealType.h"
#include "Widget/CompassWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCompassWidgetBindingTest,
	"Dispatch.Widget.Compass.Bindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCompassWidgetBindingTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("Compass root can host a runtime marker fallback"),
		FindFProperty<FObjectPropertyBase>(UCompassWidget::StaticClass(), TEXT("CompassRootWidget")));
	TestNotNull(TEXT("Optional objective marker binding exists"),
		FindFProperty<FObjectPropertyBase>(UCompassWidget::StaticClass(), TEXT("ObjectiveMarkerImage")));
	return true;
}

#endif
