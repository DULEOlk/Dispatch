#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"
#include "Widget/GuideCommentWidget.h"

namespace Dispatch::Tests
{
template <typename TObjectType>
static TObjectType* AssignObjectProperty(UObject* Object, const FName PropertyName)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Object->GetClass(), PropertyName);
	if (!Property || !Property->PropertyClass->IsChildOf(TObjectType::StaticClass()))
	{
		return nullptr;
	}
	TObjectType* Value = NewObject<TObjectType>(Object);
	Property->SetObjectPropertyValue_InContainer(Object, Value);
	return Value;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideCommentWidgetApiTest,
	"Dispatch.GuideComment.Widget.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentWidgetApiTest::RunTest(const FString& Parameters)
{
	const UClass* WidgetClass = UGuideCommentWidget::StaticClass();
	for (const FName PropertyName : {
		TEXT("Text_Comment"),
		TEXT("Text_Line01"), TEXT("Text_Line02"), TEXT("Text_Line03"),
		TEXT("Text_Line04"), TEXT("Text_Line05"),
		TEXT("Border_CommentBox")})
	{
		TestNotNull(*FString::Printf(TEXT("%s exists"), *PropertyName.ToString()),
			FindFProperty<FProperty>(WidgetClass, PropertyName));
	}
	for (const FName RemovedDefault : {
		TEXT("DefaultTypeSpeed"), TEXT("DefaultTypeSound"),
		TEXT("DefaultSoundEveryChars"), TEXT("DefaultTypeSoundVolume")})
	{
		TestNull(*FString::Printf(TEXT("%s moved off the widget"), *RemovedDefault.ToString()),
			FindFProperty<FProperty>(WidgetClass, RemovedDefault));
	}
	for (const FName FunctionName : {
		TEXT("PresentComment"),
		TEXT("DismissComment"),
		TEXT("AdvanceTypewriter"),
		TEXT("IsTypewriterActive")})
	{
		TestNotNull(*FString::Printf(TEXT("%s exists"), *FunctionName.ToString()),
			WidgetClass->FindFunctionByName(FunctionName));
	}
	const UFunction* PresentFunction = WidgetClass->FindFunctionByName(TEXT("PresentComment"));
	TestNotNull(TEXT("PresentComment exists"), PresentFunction);
	TestNotNull(TEXT("PresentComment receives global type-sound volume"),
		PresentFunction ? FindFProperty<FFloatProperty>(PresentFunction, TEXT("TypeSoundVolume")) : nullptr);	TestNull(TEXT("PresentComment has no per-character sound interval"),
		PresentFunction ? FindFProperty<FIntProperty>(PresentFunction, TEXT("SoundEveryChars")) : nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideCommentWidgetIrregularFlowTest,
	"Dispatch.GuideComment.Widget.IrregularFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentWidgetIrregularFlowTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Lines = UGuideCommentWidget::DistributeTextByCapacities(
		TEXT("ABCDEFGHIJKLM"),
		{ 3, 5, 4 });
	TestEqual(TEXT("Uses all designer-defined lines"), Lines.Num(), 3);
	TestEqual(TEXT("First line follows its width capacity"), Lines[0], FString(TEXT("ABC")));
	TestEqual(TEXT("Second line continues the same logical comment"), Lines[1], FString(TEXT("DEFGH")));
	TestEqual(TEXT("Final line marks clipped overflow"), Lines[2], FString(TEXT("IJK…")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideCommentWidgetBehaviorTest,
	"Dispatch.GuideComment.Widget.Typewriter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentWidgetBehaviorTest::RunTest(const FString& Parameters)
{
	UGuideCommentWidget* Widget = NewObject<UGuideCommentWidget>();
	UTextBlock* Text = Dispatch::Tests::AssignObjectProperty<UTextBlock>(Widget, TEXT("Text_Comment"));
	UBorder* Border = Dispatch::Tests::AssignObjectProperty<UBorder>(Widget, TEXT("Border_CommentBox"));
	TestNotNull(TEXT("Text binding can be assigned"), Text);
	TestNotNull(TEXT("Border binding can be assigned"), Border);
	if (!Widget || !Text || !Border)
	{
		return false;
	}

	Widget->PresentComment(FText::FromString(TEXT("Old house")), 1.0f, nullptr, 0.45f);
	TestEqual(TEXT("Comment begins empty"), Text->GetText().ToString(), FString());
	TestTrue(TEXT("Typewriter is active"), Widget->IsTypewriterActive());
	Widget->AdvanceTypewriter();
	TestEqual(TEXT("One call reveals one character"), Text->GetText().ToString(), FString(TEXT("O")));
	while (Widget->IsTypewriterActive())
	{
		Widget->AdvanceTypewriter();
	}
	TestEqual(TEXT("Typewriter reveals the full sentence"),
		Text->GetText().ToString(), FString(TEXT("Old house")));

	Widget->DismissComment();
	TestEqual(TEXT("Dismiss keeps the intentionally persistent frame visible"),
		Widget->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual(TEXT("Dismiss clears the rendered sentence"), Text->GetText().ToString(), FString());
	return true;
}

#endif
