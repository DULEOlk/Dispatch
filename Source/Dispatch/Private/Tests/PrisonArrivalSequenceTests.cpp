#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Story/PrisonArrival/BlinkTransitionWidget.h"

#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPrisonArrivalBlinkWidgetTest,
	"Dispatch.Story.PrisonArrival.Blink.ApiAndImmediateTransitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPrisonArrivalBlinkWidgetTest::RunTest(const FString& Parameters)
{
	const UClass* WidgetClass = UBlinkTransitionWidget::StaticClass();
	TestNotNull(TEXT("Blink widget class exists"), WidgetClass);

	for (const FName FunctionName : {
		TEXT("OpenEyes"),
		TEXT("CloseEyes"),
		TEXT("SetEyesOpenAmount"),
		TEXT("SetBlurStrength"),
		TEXT("IsFullyClosed"),
		TEXT("IsFullyOpen")})
	{
		TestNotNull(*FString::Printf(TEXT("%s is exposed"), *FunctionName.ToString()),
			WidgetClass->FindFunctionByName(FunctionName));
	}

	const FProperty* CurveDepthProperty =
		FindFProperty<FProperty>(WidgetClass, TEXT("EyelidCurveDepth"));
	TestNotNull(TEXT("Blink widget exposes a configurable eyelid curve depth"), CurveDepthProperty);
	if (CurveDepthProperty)
	{
		TestTrue(TEXT("Eyelid curve depth is editor assignable"),
			CurveDepthProperty->HasAnyPropertyFlags(CPF_Edit));
	}

	for (const FName DelegateName : {TEXT("OnEyesOpened"), TEXT("OnEyesClosed")})
	{
		const FMulticastDelegateProperty* DelegateProperty =
			FindFProperty<FMulticastDelegateProperty>(WidgetClass, DelegateName);
		TestNotNull(*FString::Printf(TEXT("%s delegate exists"), *DelegateName.ToString()), DelegateProperty);
		if (DelegateProperty)
		{
			TestTrue(TEXT("Blink completion delegate is Blueprint assignable"),
				DelegateProperty->HasAnyPropertyFlags(CPF_BlueprintAssignable));
		}
	}

	UBlinkTransitionWidget* Widget = NewObject<UBlinkTransitionWidget>();
	TestTrue(TEXT("Blink overlay starts fully closed"), Widget->IsFullyClosed());

	Widget->OpenEyes(0.0f, 1.0f);
	TestTrue(TEXT("Zero-duration opening finishes immediately"), Widget->IsFullyOpen());

	Widget->SetEyesOpenAmount(2.0f);
	TestTrue(TEXT("Open amount clamps above one"), Widget->IsFullyOpen());

	Widget->CloseEyes(0.0f);
	TestTrue(TEXT("Zero-duration closing finishes immediately"), Widget->IsFullyClosed());

	Widget->SetEyesOpenAmount(-1.0f);
	TestTrue(TEXT("Open amount clamps below zero"), Widget->IsFullyClosed());

	return true;
}

#endif
