#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"
#include "Widget/PlayerHUDWidget.h"
#include "Widget/StoryHUDMessageWidget.h"

namespace Dispatch::StoryHUDMessageTests
{
template <typename TObjectType>
static TObjectType* AssignObjectProperty(UObject* Owner, const FName PropertyName)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Owner->GetClass(), PropertyName);
	if (!Property || !Property->PropertyClass->IsChildOf(TObjectType::StaticClass()))
	{
		return nullptr;
	}

	TObjectType* Object = NewObject<TObjectType>(Owner);
	Property->SetObjectPropertyValue_InContainer(Owner, Object);
	return Object;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDMessageWidgetApiTest,
	"Dispatch.Story.HUDMessage.Widget.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDMessageWidgetApiTest::RunTest(const FString& Parameters)
{
	const UClass* MessageWidgetClass = UStoryHUDMessageWidget::StaticClass();
	const UClass* PlayerHUDClass = UPlayerHUDWidget::StaticClass();

	TestNotNull(TEXT("Message widget binds one replaceable text block"),
		FindFProperty<FObjectPropertyBase>(MessageWidgetClass, TEXT("Text_Message")));
	for (const FName FunctionName : {TEXT("ShowMessage"), TEXT("BeginHideMessage"), TEXT("FinishHideMessage")})
	{
		TestNotNull(*FString::Printf(TEXT("Message widget exposes %s"), *FunctionName.ToString()),
			MessageWidgetClass->FindFunctionByName(FunctionName));
	}

	for (const FName PropertyName : {TEXT("TutorialCardWidget"), TEXT("StoryBannerWidget")})
	{
		const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(PlayerHUDClass, PropertyName);
		TestNotNull(*FString::Printf(TEXT("Player HUD binds %s"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(TEXT("Player HUD message slots use the common message widget base"),
				Property->PropertyClass->IsChildOf(UStoryHUDMessageWidget::StaticClass()));
			TestEqual(TEXT("Player HUD message slots share one editor category"),
				Property->GetMetaData(TEXT("Category")), FString(TEXT("HUD|Story Messages")));
		}
	}

	for (const FName FunctionName :
		{TEXT("ShowTutorialText"), TEXT("BeginHideTutorialText"), TEXT("FinishHideTutorialText"),
		 TEXT("ShowStoryBanner"), TEXT("BeginHideStoryBanner"), TEXT("FinishHideStoryBanner")})
	{
		const UFunction* Function = PlayerHUDClass->FindFunctionByName(FunctionName);
		TestNotNull(*FString::Printf(TEXT("Player HUD exposes %s"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestEqual(TEXT("Player HUD message functions share one editor category"),
				Function->GetMetaData(TEXT("Category")), FString(TEXT("HUD|Story Messages")));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDMessageWidgetBehaviorTest,
	"Dispatch.Story.HUDMessage.Widget.Behavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDMessageWidgetBehaviorTest::RunTest(const FString& Parameters)
{
	UStoryHUDMessageWidget* Widget = NewObject<UStoryHUDMessageWidget>();
	TestNotNull(TEXT("Message widget can be created"), Widget);
	if (!Widget)
	{
		return false;
	}

	UTextBlock* MessageText =
		Dispatch::StoryHUDMessageTests::AssignObjectProperty<UTextBlock>(Widget, TEXT("Text_Message"));
	TestNotNull(TEXT("Message text block can be assigned"), MessageText);
	if (!MessageText)
	{
		return false;
	}

	const FText ExpectedText = FText::FromString(TEXT("晚宴倒计时——七日"));
	Widget->ShowMessage(ExpectedText, 0.0f);
	TestEqual(TEXT("ShowMessage replaces the displayed sentence"), MessageText->GetText().ToString(), ExpectedText.ToString());
	TestEqual(TEXT("ShowMessage makes the card non-interactive and visible"),
		Widget->GetVisibility(), ESlateVisibility::HitTestInvisible);

	Widget->BeginHideMessage(0.0f);
	TestEqual(TEXT("BeginHideMessage leaves the widget visible while Blueprint fades it"),
		Widget->GetVisibility(), ESlateVisibility::HitTestInvisible);

	Widget->FinishHideMessage();
	TestEqual(TEXT("FinishHideMessage collapses the card"), Widget->GetVisibility(), ESlateVisibility::Collapsed);
	return true;
}

#endif
