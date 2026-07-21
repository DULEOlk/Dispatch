#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"
#include "Widget/PlayerHUDWidget.h"

namespace Dispatch::Tests
{
template <typename TObjectType>
static TObjectType* AssignHUDObject(UPlayerHUDWidget* Widget, const FName PropertyName)
{
	FObjectPropertyBase* Property =
		FindFProperty<FObjectPropertyBase>(Widget->GetClass(), PropertyName);
	if (!Property || !TObjectType::StaticClass()->IsChildOf(Property->PropertyClass))
	{
		return nullptr;
	}
	TObjectType* Value = NewObject<TObjectType>(Widget);
	Property->SetObjectPropertyValue_InContainer(Widget, Value);
	return Value;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerHUDStoryStatusApiTest,
	"Dispatch.Widget.PlayerHUD.StoryStatus.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerHUDStoryStatusApiTest::RunTest(const FString& Parameters)
{
	const UClass* WidgetClass = UPlayerHUDWidget::StaticClass();
	TestNotNull(TEXT("Countdown text binding exists"),
		FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("Text_Day")));
	TestNotNull(TEXT("Objective text binding exists"),
		FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("Text_Objective")));
	TestNotNull(TEXT("Optional day panel binding exists"),
		FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("DayTimePanel")));
	TestNull(TEXT("HUD no longer owns day/night label"),
		FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("Text_Time")));
	TestNull(TEXT("HUD no longer exposes coupled day/night update"),
		WidgetClass->FindFunctionByName(TEXT("UpdateDayNightDisplay")));
	for (const FName Name : {
		TEXT("UpdateStoryDayDisplay"),
		TEXT("SetCurrentObjective"),
		TEXT("ClearCurrentObjective")})
	{
		TestNotNull(*FString::Printf(TEXT("%s exists"), *Name.ToString()),
			WidgetClass->FindFunctionByName(Name));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerHUDStoryStatusBehaviorTest,
	"Dispatch.Widget.PlayerHUD.StoryStatus.Behavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerHUDStoryStatusBehaviorTest::RunTest(const FString& Parameters)
{
	UPlayerHUDWidget* Widget = NewObject<UPlayerHUDWidget>();
	UTextBlock* DayText =
		Dispatch::Tests::AssignHUDObject<UTextBlock>(Widget, TEXT("Text_Day"));
	UTextBlock* ObjectiveText =
		Dispatch::Tests::AssignHUDObject<UTextBlock>(Widget, TEXT("Text_Objective"));
	UBorder* Panel =
		Dispatch::Tests::AssignHUDObject<UBorder>(Widget, TEXT("DayTimePanel"));
	if (!Widget || !DayText || !ObjectiveText || !Panel)
	{
		return false;
	}

	Widget->UpdateStoryDayDisplay(1, 7);
	TestEqual(TEXT("Day one shows seven remaining days"),
		DayText->GetText().ToString(), FString(TEXT("07")));
	TestEqual(TEXT("Countdown panel is visible after story starts"),
		Panel->GetVisibility(), ESlateVisibility::HitTestInvisible);

	Widget->UpdateStoryDayDisplay(7, 7);
	TestEqual(TEXT("Day seven shows one remaining day"),
		DayText->GetText().ToString(), FString(TEXT("01")));

	Widget->UpdateStoryDayDisplay(0, 7);
	TestEqual(TEXT("Countdown is hidden before story day one"),
		DayText->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual(TEXT("Countdown panel is hidden before story day one"),
		Panel->GetVisibility(), ESlateVisibility::Collapsed);

	Widget->SetCurrentObjective(FText::FromString(TEXT("Read the letter")));
	TestEqual(TEXT("Objective replaces the persistent instruction"),
		ObjectiveText->GetText().ToString(), FString(TEXT("Read the letter")));
	TestEqual(TEXT("Objective becomes visible"),
		ObjectiveText->GetVisibility(), ESlateVisibility::HitTestInvisible);
	Widget->ClearCurrentObjective();
	TestEqual(TEXT("Clearing objective collapses its text"),
		ObjectiveText->GetVisibility(), ESlateVisibility::Collapsed);
	return true;
}

#endif
