#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "UObject/UnrealType.h"
#include "Components/Widget.h"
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
	for (const FName PropertyName : { FName(TEXT("CompassTextWest")), FName(TEXT("CompassTextSouth")),
		FName(TEXT("CompassTextNorth")), FName(TEXT("CompassTextEast")) })
	{
		const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(UCompassWidget::StaticClass(), PropertyName);
		TestNotNull(*FString::Printf(TEXT("%s binding exists"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(*FString::Printf(TEXT("%s accepts image or text widgets"), *PropertyName.ToString()),
				Property->PropertyClass.Get() == UWidget::StaticClass());
		}
	}
	TestNull(TEXT("Objective marker keeps the designer vertical position"),
		FindFProperty<FFloatProperty>(UCompassWidget::StaticClass(), TEXT("MarkerVerticalOffset")));
	TestNotNull(TEXT("Objective marker fade-in duration is designer adjustable"),
		FindFProperty<FFloatProperty>(UCompassWidget::StaticClass(), TEXT("MarkerFadeInDuration")));
	TestNotNull(TEXT("Objective marker fade-out duration is designer adjustable"),
		FindFProperty<FFloatProperty>(UCompassWidget::StaticClass(), TEXT("MarkerFadeOutDuration")));
	TestNotNull(TEXT("Compass edge padding is designer adjustable"),
		FindFProperty<FFloatProperty>(UCompassWidget::StaticClass(), TEXT("CompassEdgePadding")));
	TestNotNull(TEXT("Cardinal fade-in duration is designer adjustable"),
		FindFProperty<FFloatProperty>(UCompassWidget::StaticClass(), TEXT("CardinalFadeInDuration")));
	TestNotNull(TEXT("Cardinal fade-out duration is designer adjustable"),
		FindFProperty<FFloatProperty>(UCompassWidget::StaticClass(), TEXT("CardinalFadeOutDuration")));
	return true;
}

#endif
