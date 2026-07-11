#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"
#include "Widget/PlayerHUDWidget.h"

namespace Dispatch::Tests
{
static UTextBlock* AssignTextBlock(UUserWidget* Widget, const FName PropertyName)
{
	FObjectPropertyBase* TextBlockProperty = FindFProperty<FObjectPropertyBase>(Widget->GetClass(), PropertyName);
	if (!TextBlockProperty || !TextBlockProperty->PropertyClass->IsChildOf(UTextBlock::StaticClass()))
	{
		return nullptr;
	}

	UTextBlock* TextBlock = NewObject<UTextBlock>(Widget);
	TextBlockProperty->SetObjectPropertyValue_InContainer(Widget, TextBlock);
	return TextBlock;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerHUDWidgetDayNightApiTest, "Dispatch.Widget.PlayerHUD.DayNight.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerHUDWidgetDayNightApiTest::RunTest(const FString& Parameters)
{
	const UClass* WidgetClass = UPlayerHUDWidget::StaticClass();

	for (const FName PropertyName : {TEXT("Text_Day"), TEXT("Text_Time")})
	{
		FObjectPropertyBase* TextBlockProperty = FindFProperty<FObjectPropertyBase>(WidgetClass, PropertyName);
		TestNotNull(FString::Printf(TEXT("%s text block binding exists"), *PropertyName.ToString()), TextBlockProperty);
		if (TextBlockProperty)
		{
			TestTrue(FString::Printf(TEXT("%s binds a UTextBlock"), *PropertyName.ToString()), TextBlockProperty->PropertyClass->IsChildOf(UTextBlock::StaticClass()));
			TestTrue(FString::Printf(TEXT("%s is blueprint visible"), *PropertyName.ToString()), TextBlockProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
		}
	}

	UFunction* UpdateFunction = WidgetClass->FindFunctionByName(TEXT("UpdateDayNightDisplay"));
	TestNotNull(TEXT("UpdateDayNightDisplay exists"), UpdateFunction);
	if (UpdateFunction)
	{
		TestTrue(TEXT("UpdateDayNightDisplay is blueprint callable"), UpdateFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerHUDWidgetDayNightBehaviorTest, "Dispatch.Widget.PlayerHUD.DayNight.Behavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerHUDWidgetDayNightBehaviorTest::RunTest(const FString& Parameters)
{
	UFunction* UpdateFunction = UPlayerHUDWidget::StaticClass()->FindFunctionByName(TEXT("UpdateDayNightDisplay"));
	TestNotNull(TEXT("UpdateDayNightDisplay exists for behavior test"), UpdateFunction);
	if (!UpdateFunction)
	{
		return false;
	}

	UPlayerHUDWidget* Widget = NewObject<UPlayerHUDWidget>();
	TestNotNull(TEXT("HUD widget can be created"), Widget);
	if (!Widget)
	{
		return false;
	}

	UTextBlock* DayText = Dispatch::Tests::AssignTextBlock(Widget, TEXT("Text_Day"));
	UTextBlock* TimeText = Dispatch::Tests::AssignTextBlock(Widget, TEXT("Text_Time"));
	TestNotNull(TEXT("Text_Day text block can be assigned"), DayText);
	TestNotNull(TEXT("Text_Time text block can be assigned"), TimeText);
	if (!DayText || !TimeText)
	{
		return false;
	}

	struct FUpdateDayNightDisplayParams
	{
		int32 NewCurrentDay;
		bool bNewIsDay;
	};

	FUpdateDayNightDisplayParams NightParams{3, false};
	Widget->ProcessEvent(UpdateFunction, &NightParams);

	TestEqual(TEXT("HUD day text shows the current day number"), DayText->GetText().ToString(), FString(TEXT("3")));
	TestEqual(TEXT("HUD time text shows night"), TimeText->GetText().ToString(), FString(TEXT("黑夜")));

	FUpdateDayNightDisplayParams DayParams{4, true};
	Widget->ProcessEvent(UpdateFunction, &DayParams);

	TestEqual(TEXT("HUD day text updates to the next day number"), DayText->GetText().ToString(), FString(TEXT("4")));
	TestEqual(TEXT("HUD time text shows day"), TimeText->GetText().ToString(), FString(TEXT("白天")));

	return true;
}

#endif

