#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Engine/Texture2D.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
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
	const auto Slate = UI->TakeWidget();
	TestTrue(TEXT("No initialization preserves designer placeholder"), Title->GetText().EqualTo(DesignerTitle));
	for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
	{
		auto* Row = Cast<UHorizontalBox>(UI->GetWidgetFromName(TEXT("Box_PreparationSlots")));
		auto* Child = Row ? Cast<UPreparationSlotWidgetBase>(Row->GetChildAt(SlotIndex)) : nullptr;
		if (TestNotNull(TEXT("Authored slot uses reusable interactive widget"), Child))
		{
			auto* Button = Cast<UButton>(Child->GetWidgetFromName(TEXT("Button_PreparationSlot")));
			if (TestNotNull(TEXT("Real child button replaces obsolete overlay"), Button))
				TestTrue(TEXT("Button click is bound"), Button->OnClicked.IsBound());
			TestTrue(TEXT("Slot click is forwarded to dossier"), Child->OnSlotClickedNative.IsBound());
		}
	}
	FCommissionDispatchPresentation Data;
	Data.CommissionTitle = FText::FromString(TEXT("Runtime replacement"));
	UI->ApplyPresentation(Data);
	TestEqual(TEXT("Real asset refreshes through native parent"), Title->GetText().ToString(), FString(TEXT("Runtime replacement")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDispatchInteractionStateTest,
	"Dispatch.Widget.CommissionDispatch.InteractionState", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDispatchInteractionStateTest::RunTest(const FString& Parameters)
{
	auto* Commission = NewObject<UCommissionDefinition>();
	Commission->CommissionID = TEXT("Interaction.Commission");
	Commission->MaxPreparationSlots = 3;
	Commission->DefaultPreviewReactionText = FText::FromString(TEXT("reaction"));

	auto* NPC = NewObject<UNPCDefinition>();
	NPC->NPCID = TEXT("Interaction.NPC");
	NPC->DisplayName = FText::FromString(TEXT("NPC"));

	TArray<FCommissionPreparationViewData> Available;
	{
		FCommissionPreparationViewData Rope;
		Rope.Preparation.Type = ECommissionPreparationType::Item;
		Rope.Preparation.ContentID = TEXT("Rope");
		Rope.DisplayName = FText::FromString(TEXT("Rope"));
		Rope.AvailableCount = 1;
		Available.Add(Rope);

		FCommissionPreparationViewData Lantern;
		Lantern.Preparation.Type = ECommissionPreparationType::Item;
		Lantern.Preparation.ContentID = TEXT("Lantern");
		Lantern.DisplayName = FText::FromString(TEXT("Lantern"));
		Lantern.AvailableCount = 2;
		Available.Add(Lantern);
	}

	auto* UI = NewObject<UCommissionDispatchUIBase>();
	UI->WidgetTree = NewObject<UWidgetTree>(UI);
	UI->WidgetTree->RootWidget = UI->WidgetTree->ConstructWidget<UCanvasPanel>();

	int32 ReturnCount = 0;
	int32 ConfirmCount = 0;
	FCommissionDispatchPreviewResult LastConfirmed;
	UI->OnCommissionDispatchReturnRequestedNative.AddLambda([&]() { ++ReturnCount; });
	UI->OnCommissionDispatchPreviewConfirmedNative.AddLambda(
		[&](const FCommissionDispatchPreviewResult& Result) { ++ConfirmCount; LastConfirmed = Result; });

	TestTrue(TEXT("Null commission rejects preview draft"),
		!UI->InitializePreviewDraft(nullptr, NPC, Available));
	TestTrue(TEXT("Null NPC rejects preview draft"),
		!UI->InitializePreviewDraft(Commission, nullptr, Available));
	TestTrue(TEXT("Valid commission/NPC initializes preview draft"),
		UI->InitializePreviewDraft(Commission, NPC, Available));

	TestEqual(TEXT("Draft starts with three empty slots"),
		UI->GetPreviewDraftSlots().Num(), 3);
	for (int32 I = 0; I < 3; ++I)
	{
		TestTrue(*FString::Printf(TEXT("Slot %d starts empty"), I),
			!UI->GetPreviewDraftSlots()[I].IsValid());
	}

	TestTrue(TEXT("Out-of-range slot index is rejected"),
		!UI->SelectPreparationSlot(3));
	TestTrue(TEXT("Negative slot index is rejected"),
		!UI->SelectPreparationSlot(-1));
	TestTrue(TEXT("Choosing before any slot is selected is rejected"),
		!UI->ChoosePreviewPreparation(0));

	TestTrue(TEXT("Valid slot index is accepted"),
		UI->SelectPreparationSlot(0));
	TestTrue(TEXT("Choosing a valid preparation fills the selected slot"),
		UI->ChoosePreviewPreparation(0));
	TestTrue(TEXT("Selected slot receives the rope"),
		UI->GetPreviewDraftSlots()[0] == Available[0].Preparation);

	TestTrue(TEXT("Second slot can be selected"),
		UI->SelectPreparationSlot(1));
	TestTrue(TEXT("Same preparation cannot fill a second slot"),
		!UI->ChoosePreviewPreparation(0));
	TestTrue(TEXT("Second slot remains empty after duplicate rejection"),
		!UI->GetPreviewDraftSlots()[1].IsValid());

	TestTrue(TEXT("First slot can be selected again for replacement"),
		UI->SelectPreparationSlot(0));
	TestTrue(TEXT("A different preparation replaces the selected slot"),
		UI->ChoosePreviewPreparation(1));
	TestTrue(TEXT("First slot now holds the lantern"),
		UI->GetPreviewDraftSlots()[0] == Available[1].Preparation);

	UI->RequestReturn();
	TestEqual(TEXT("Return broadcasts exactly one native event"),
		ReturnCount, 1);
	UI->RequestReturn();
	TestEqual(TEXT("Repeated return is ignored"),
		ReturnCount, 1);

	TestTrue(TEXT("Draft can be reinitialized after return"),
		UI->InitializePreviewDraft(Commission, NPC, Available));
	TestTrue(TEXT("Slot is selected for confirmation"),
		UI->SelectPreparationSlot(0));
	TestTrue(TEXT("Preparation is chosen for confirmation"),
		UI->ChoosePreviewPreparation(0));
	TestTrue(TEXT("Preview dispatch confirms once"),
		UI->RequestPreviewDispatch());
	TestEqual(TEXT("Exactly one preview confirmation is broadcast"),
		ConfirmCount, 1);
	TestEqual(TEXT("Confirmed commission ID is preserved"),
		LastConfirmed.CommissionID, FName(TEXT("Interaction.Commission")));
	TestEqual(TEXT("Confirmed NPC ID is preserved"),
		LastConfirmed.NPCID, FName(TEXT("Interaction.NPC")));

	TestTrue(TEXT("A second confirmation request is refused"),
		!UI->RequestPreviewDispatch());
	TestEqual(TEXT("A second confirmation stays idempotent"),
		ConfirmCount, 1);
	const int32 ReturnAfterConfirm = ReturnCount;
	UI->RequestReturn();
	TestEqual(TEXT("Return after confirmation is ignored"),
		ReturnCount, ReturnAfterConfirm);
	return true;
}
#endif
