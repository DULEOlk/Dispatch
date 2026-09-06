#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDispatchPresentationTest,
	"Dispatch.Widget.CommissionDispatch.Presentation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDispatchPresentationTest::RunTest(const FString& Parameters)
{
	auto* UI = NewObject<UCommissionDispatchUIBase>();
	UI->WidgetTree = NewObject<UWidgetTree>(UI);
	auto* Root = UI->WidgetTree->ConstructWidget<UCanvasPanel>();
	UI->WidgetTree->RootWidget = Root;
	const TArray<FName> Names = {TEXT("Text_CommissionTitle"), TEXT("Text_CommissionDescription"), TEXT("Text_SpecialRequirements"),
		TEXT("Text_NPCName"), TEXT("Text_NPCDescription"), TEXT("Text_NPCStatus"), TEXT("Text_NPCReaction")};
	for (FName Name : Names)
	{
		auto* Text = UI->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Root->AddChild(Text);
		Text->SetText(FText::FromString(TEXT("Designer sample")));
		FindFProperty<FObjectPropertyBase>(UI->GetClass(), Name)->SetObjectPropertyValue_InContainer(UI, Text);
	}
	for (FName Name : {FName(TEXT("Image_Commission")), FName(TEXT("Image_NPCPortrait"))})
	{
		auto* Image = UI->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
		Root->AddChild(Image);
		FindFProperty<FObjectPropertyBase>(UI->GetClass(), Name)->SetObjectPropertyValue_InContainer(UI, Image);
	}
	auto* Title = CastChecked<UTextBlock>(UI->WidgetTree->FindWidget(Names[0]));
	const auto Font = Title->GetFont();
	const auto Color = Title->GetColorAndOpacity();
	FCommissionDispatchPresentation Data;
	Data.CommissionTitle = FText::FromString(TEXT("Changed title"));
	Data.CommissionDescription = FText::FromString(TEXT("Changed description"));
	Data.SpecialRequirements = FText::FromString(TEXT("Changed requirement"));
	Data.NPCName = FText::FromString(TEXT("Changed NPC"));
	Data.NPCDescription = FText::FromString(TEXT("Changed biography"));
	Data.NPCStatus = FText::FromString(TEXT("Changed status"));
	Data.NPCReaction = FText::FromString(TEXT("Changed reaction"));
	Data.CommissionImage = NewObject<UTexture2D>(UI);
	Data.NPCPortrait = NewObject<UTexture2D>(UI);
	UI->ApplyPresentation(Data);
	const TArray<FString> Expected = {TEXT("Changed title"), TEXT("Changed description"), TEXT("Changed requirement"),
		TEXT("Changed NPC"), TEXT("Changed biography"), TEXT("Changed status"), TEXT("Changed reaction")};
	for (int32 I = 0; I < Names.Num(); ++I)
		TestEqual(*Names[I].ToString(), CastChecked<UTextBlock>(UI->WidgetTree->FindWidget(Names[I]))->GetText().ToString(), Expected[I]);
	TestTrue(TEXT("Font preserved"), Title->GetFont() == Font);
	TestTrue(TEXT("Color preserved"), Title->GetColorAndOpacity() == Color);
	TestEqual(TEXT("Commission artwork updates"), CastChecked<UImage>(UI->WidgetTree->FindWidget(TEXT("Image_Commission")))->GetBrush().GetResourceObject(), static_cast<UObject*>(Data.CommissionImage));
	TestEqual(TEXT("Portrait updates"), CastChecked<UImage>(UI->WidgetTree->FindWidget(TEXT("Image_NPCPortrait")))->GetBrush().GetResourceObject(), static_cast<UObject*>(Data.NPCPortrait));
	UI->ApplyPresentation(FCommissionDispatchPresentation());
	TestTrue(TEXT("Next empty data clears previous title"), Title->GetText().IsEmpty());
	TestNull(TEXT("Next empty data clears previous artwork"), CastChecked<UImage>(UI->WidgetTree->FindWidget(TEXT("Image_Commission")))->GetBrush().GetResourceObject());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDispatchAuthoredBindingsTest,
	"Dispatch.Widget.CommissionDispatch.AuthoredBindings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDispatchAuthoredBindingsTest::RunTest(const FString& Parameters)
{
	UClass* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
	if (!TestNotNull(TEXT("Dispatch asset loads"), Class)) return false;
	if (!TestTrue(TEXT("Dispatch uses presentation parent"), Class->IsChildOf(UCommissionDispatchUIBase::StaticClass()))) return false;
	auto* UI = NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class);
	UI->Initialize();
	for (const TCHAR* Name : {TEXT("Text_CommissionTitle"),TEXT("Text_CommissionDescription"),TEXT("Text_SpecialRequirements"),TEXT("Image_Commission"),
		TEXT("Text_NPCName"),TEXT("Text_NPCDescription"),TEXT("Text_NPCStatus"),TEXT("Text_NPCReaction"),TEXT("Image_NPCPortrait")})
	{
		auto* P = FindFProperty<FObjectPropertyBase>(Class, Name);
		TestNotNull(Name, P ? P->GetObjectPropertyValue_InContainer(UI) : nullptr);
	}
	auto* Title = CastChecked<UTextBlock>(UI->GetWidgetFromName(TEXT("Text_CommissionTitle")));
	const FText DesignerTitle = Title->GetText();
	UI->TakeWidget();
	TestTrue(TEXT("No initialization preserves designer placeholder"), Title->GetText().EqualTo(DesignerTitle));
	FCommissionDispatchPresentation Data;
	Data.CommissionTitle = FText::FromString(TEXT("Runtime replacement"));
	UI->ApplyPresentation(Data);
	TestEqual(TEXT("Real asset refreshes through native parent"), Title->GetText().ToString(), FString(TEXT("Runtime replacement")));
	return true;
}
#endif
