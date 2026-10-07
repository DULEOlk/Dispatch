#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Widgets/SWidget.h"
#include "InputCoreTypes.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Input/HittestGrid.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/WidgetPath.h"
#include "AssetCompilingManager.h"
#include "CommissionDeskPanCommandlet.h"
#include "Components/CanvasPanelSlot.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "ImageUtils.h"
#include "Widget/PreparationSelectionWidgetBase.h"

namespace
{
UCommissionDispatchUIBase* MakeDesk()
{
    UClass* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    auto* Desk = Class ? NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class) : nullptr;
    if (Desk) Desk->Initialize();
    return Desk;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskLayoutTest,
    "Dispatch.Widget.CommissionDispatch.DeskLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskLayoutTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dossier loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* Size = Cast<USizeBox>(Desk->GetWidgetFromName(TEXT("Size_DeskViewport")));
    TestNotNull(TEXT("Fixed viewport"), Size);
    if (Size) TestTrue(TEXT("Viewport clips moving content"), Size->GetClipping() == EWidgetClipping::ClipToBoundsAlways);
    TestNotNull(TEXT("Uniform viewport scaling"), Cast<UScaleBox>(Desk->GetWidgetFromName(TEXT("Scale_DeskViewport"))));
    TestNotNull(TEXT("Movable continuous desk"), Cast<UCanvasPanel>(Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"))));
    auto* Page = Cast<UUserWidget>(Desk->GetWidgetFromName(TEXT("PreparationSelection")));
    if (TestNotNull(TEXT("Selection sheet is an authored resident child"), Page))
    {
        auto* Board = Cast<UImage>(Page->GetWidgetFromName(TEXT("Image_SelectionBoard")));
        if (TestNotNull(TEXT("Selection sheet has its own textured board"), Board))
        {
            auto* BoardSlot = Cast<UCanvasPanelSlot>(Board->Slot);
            TestNotNull(TEXT("Board belongs to the sheet canvas"), BoardSlot);
            if (BoardSlot) TestTrue(TEXT("Narrow folio fits resident sheet"), BoardSlot->GetSize().X >= 620.f && BoardSlot->GetSize().X <= 720.f && FMath::IsNearlyEqual(BoardSlot->GetSize().Y, 850.f));
            TestNotNull(TEXT("Board texture is assigned"), Board->GetBrush().GetResourceObject());
        }
        auto* List = Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations")));
        if (TestNotNull(TEXT("Empty list container exists"), List))
        {
            TestEqual(TEXT("No item entries"), List->GetChildrenCount(), 0);
            auto* ListSlot = Cast<UCanvasPanelSlot>(List->Slot);
            if (TestNotNull(TEXT("List has a real layout slot"), ListSlot))
            {
                TestTrue(TEXT("List retains room for rows within narrow folio"), ListSlot->GetSize().X >= 440.f && ListSlot->GetSize().Y >= 280.f && ListSlot->GetPosition().X + ListSlot->GetSize().X <= 660.f);
                auto* DetailPanel = Page->GetWidgetFromName(TEXT("Border_DetailPanel"));
                auto* Detail = DetailPanel ? Cast<UCanvasPanelSlot>(DetailPanel->Slot) : nullptr;
                if (TestNotNull(TEXT("Detail has an authored area"), Detail))
                    TestTrue(TEXT("Detail follows the list without overlap"),
                        Detail->GetPosition().Y >= ListSlot->GetPosition().Y + ListSlot->GetSize().Y);
            }
        }
        auto* Empty = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_EmptyState")));
        if (TestNotNull(TEXT("Empty state exists"), Empty)) TestTrue(TEXT("Empty state displayed"), Empty->GetVisibility() != ESlateVisibility::Collapsed);
        for (const TCHAR* Name : {TEXT("Text_Title"), TEXT("Text_SelectedPreparationSlot"), TEXT("Text_EmptyState")})
        {
            auto* Label = Cast<UTextBlock>(Page->GetWidgetFromName(Name));
            if (TestNotNull(TEXT("Paper label exists"), Label))
                TestTrue(TEXT("Paper ink is dark enough to read over aged parchment"), Label->GetColorAndOpacity().GetSpecifiedColor().R <= .03f);
        }
        auto* ReturnButton = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ReturnToDossier")));
        if (TestNotNull(TEXT("Return button exists"), ReturnButton))
            TestTrue(TEXT("Return button has separate authored artwork"),
                ReturnButton->GetStyle().Normal.DrawAs == ESlateBrushDrawType::Image
                && ReturnButton->GetStyle().Normal.GetResourceObject() != nullptr);
        TestNull(TEXT("Unused detail note removed from empty page"), Page->GetWidgetFromName(TEXT("Text_DetailPlaceholder")));
        auto* PlainPaper = Cast<UBorder>(Page->GetWidgetFromName(TEXT("Border_Paper")));
        TestNull(TEXT("Flat temporary paper replaced"), PlainPaper);
        TestNotNull(TEXT("Return button authored"), Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ReturnToDossier"))));
        TestFalse(TEXT("Child sheet is not a second viewport"), Page->IsInViewport());
    }
    auto* Row = Cast<UHorizontalBox>(Desk->GetWidgetFromName(TEXT("Box_PreparationSlots")));
    if (TestNotNull(TEXT("Existing row preserved"), Row)) TestEqual(TEXT("Existing three slots preserved"), Row->GetChildrenCount(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionPreparationListPresentationTest,
    "Dispatch.Widget.CommissionDispatch.PreparationListPresentation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionPreparationListPresentationTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dispatch desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("ListPreview.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    NPC->NPCID = TEXT("ListPreview.NPC");
    TArray<FCommissionPreparationViewData> Entries;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        auto& Entry = Entries.AddDefaulted_GetRef();
        Entry.Preparation.Type = ECommissionPreparationType::Item;
        Entry.Preparation.ContentID = FName(*FString::Printf(TEXT("Preview.Item.%d"), Index));
        Entry.DisplayName = FText::FromString(FString::Printf(TEXT("物品 %d"), Index));
        Entry.Description = FText::FromString(FString::Printf(TEXT("描述 %d"), Index));
        Entry.AvailableCount = 1;
    }
    Entries[5].DisplayName = FText::FromString(TEXT("这是一件名称非常长、需要在清单行内裁切显示而不能覆盖纸张边缘的测试交付物"));
    TestTrue(TEXT("Preview draft initialized"), Desk->InitializePreviewDraft(Commission, NPC, Entries));
    const auto Slate = Desk->TakeWidget();
    auto* Page = Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
    auto* List = Page ? Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations"))) : nullptr;
    if (!TestNotNull(TEXT("Real selection page"), Page) || !TestNotNull(TEXT("Real list"), List)) return false;
    TestTrue(TEXT("First slot opens"), Desk->OpenPreparationPageForSlot(0));
    TestEqual(TEXT("Six preview entries render"), List->GetChildrenCount(), 6);
    auto* LongName = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_PreparationEntryName_5")));
    if (TestNotNull(TEXT("Long-name row text"), LongName))
        TestTrue(TEXT("Long-name row uses ellipsis"), LongName->GetTextOverflowPolicy() == ETextOverflowPolicy::Ellipsis);
    auto* Row = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_2")));
    if (TestNotNull(TEXT("Third item is clickable"), Row)) Row->OnClicked.Broadcast();
    auto* Name = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_DetailName")));
    auto* Description = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_DetailDescription")));
    auto* Confirm = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ConfirmPreparation")));
    if (TestNotNull(TEXT("Selected detail name"), Name))
        TestEqual(TEXT("Selected item name"), Name->GetText().ToString(), FString(TEXT("物品 2")));
    if (TestNotNull(TEXT("Selected detail description"), Description))
        TestEqual(TEXT("Selected item description"), Description->GetText().ToString(), FString(TEXT("描述 2")));
    if (TestNotNull(TEXT("Confirm button"), Confirm)) TestTrue(TEXT("Selection enables confirm"), Confirm->GetIsEnabled());
    auto* ConfirmSurface = Cast<UBorder>(Page->GetWidgetFromName(TEXT("Border_ConfirmSurface")));
    if (TestNotNull(TEXT("Confirm surface"), ConfirmSurface))
        TestEqual(TEXT("Selected confirm does not cover integrated metal socket"),
            ConfirmSurface->GetVisibility(), ESlateVisibility::Collapsed);
    if (Confirm)
        TestTrue(TEXT("Confirm remains a textured clickable button"),
            Confirm->GetStyle().Normal.DrawAs == ESlateBrushDrawType::Image
            && Confirm->GetStyle().Normal.GetResourceObject() != nullptr);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionPreparationContentHierarchyTest,
    "Dispatch.Widget.CommissionDispatch.PreparationContentHierarchy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionPreparationContentHierarchyTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dispatch desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    FCommissionPreparationViewData Entry;
    Entry.Preparation.Type = ECommissionPreparationType::Item;
    Entry.Preparation.ContentID = TEXT("Preview.Ration");
    Entry.DisplayName = FText::FromString(TEXT("干粮"));
    Entry.Description = FText::FromString(TEXT("用油纸包裹的干粮，适合路上携带。"));
    Entry.Icon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Items/Icon_Letter.Icon_Letter"));
    Entry.AvailableCount = 1;
    TestTrue(TEXT("Preview draft initialized"), Desk->InitializePreviewDraft(Commission, NPC, {Entry}));
    Desk->TakeWidget();
    auto* Page = Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
    if (!TestNotNull(TEXT("Preparation sheet"), Page)) return false;
    TestTrue(TEXT("First slot opens"), Desk->OpenPreparationPageForSlot(0));
    for (const TCHAR* RuleName : {TEXT("Border_TitleRuleRight"), TEXT("Border_ListHeadingRule"),
        TEXT("Border_DetailHeadingRule"), TEXT("Border_DetailTopRule")})
    {
        auto* Rule = Page->GetWidgetFromName(RuleName);
        if (TestNotNull(*FString::Printf(TEXT("Paper rule %s exists"), RuleName), Rule))
        {
            auto* RuleSlot = Cast<UCanvasPanelSlot>(Rule->Slot);
            if (TestNotNull(TEXT("Rule has a canvas slot"), RuleSlot))
                TestTrue(TEXT("Rule stays on the front parchment"),
                    RuleSlot->GetPosition().X + RuleSlot->GetSize().X <= 630.f);
        }
    }
    TestNotNull(TEXT("Each item illustration has a paper frame"),
        Page->GetWidgetFromName(TEXT("Border_PreparationEntryIconFrame_0")));
    TestNotNull(TEXT("Each entry has a thin separator"),
        Page->GetWidgetFromName(TEXT("Border_PreparationEntryDivider_0")));
    TestNotNull(TEXT("Detail illustration has a frame"),
        Page->GetWidgetFromName(TEXT("Border_DetailIconFrame")));
    auto* Slot = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_SelectedPreparationSlot")));
    if (TestNotNull(TEXT("Slot label"), Slot))
        TestEqual(TEXT("Compact preparation-slot label"), Slot->GetText().ToString(), FString(TEXT("准备位 · I")));
    auto* Row = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (TestNotNull(TEXT("Selectable entry"), Row)) Row->OnClicked.Broadcast();
    auto* Type = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_DetailType")));
    if (TestNotNull(TEXT("Localized type tag"), Type))
        TestEqual(TEXT("Item type uses Chinese UI copy"), Type->GetText().ToString(), FString(TEXT("物品")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionPreparationCommitFlowTest,
    "Dispatch.Widget.CommissionDispatch.PreparationCommitFlow", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionPreparationCommitFlowTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dispatch desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("CommitPreview.Commission"); Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>(); NPC->NPCID = TEXT("CommitPreview.NPC");
    TArray<FCommissionPreparationViewData> Entries;
    for (int32 I = 0; I < 3; ++I)
    {
        auto& Entry = Entries.AddDefaulted_GetRef();
        Entry.Preparation.Type = ECommissionPreparationType::Item;
        Entry.Preparation.ContentID = FName(*FString::Printf(TEXT("Preview.%d"), I));
        Entry.DisplayName = FText::FromString(FString::Printf(TEXT("样品 %d"), I));
    }
    TestTrue(TEXT("Draft accepts three samples"), Desk->InitializePreviewDraft(Commission, NPC, Entries));
    const auto Slate = Desk->TakeWidget();
    auto* Page = Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
    if (!TestNotNull(TEXT("Selection sheet"), Page)) return false;
    auto* Confirm = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ConfirmPreparation")));
    if (!TestNotNull(TEXT("Confirm control"), Confirm)) return false;
    TestTrue(TEXT("Slot one opens"), Desk->OpenPreparationPageForSlot(0));
    auto* First = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (!TestNotNull(TEXT("First preview row"), First)) return false;
    First->OnClicked.Broadcast();
    TestEqual(TEXT("First row highlighted"), Page->GetHighlightedPreparationIndex(), 0);
    TestTrue(TEXT("Confirm control enabled"), Confirm->GetIsEnabled());
    TestTrue(TEXT("Commit delegate connected"), Page->OnPreparationCommitRequestedNative.IsBound());
    TestEqual(TEXT("Target slot index"), Desk->GetSelectedPreparationSlotIndex(), 0);
    TestFalse(TEXT("Highlight alone does not write draft"), Desk->GetPreviewDraftSlots()[0].IsValid());
    Confirm->OnClicked.Broadcast();
    TestTrue(TEXT("Confirm fills first slot"), Desk->GetPreviewDraftSlots()[0] == Entries[0].Preparation);
    auto* SlotRow = Cast<UHorizontalBox>(Desk->GetWidgetFromName(TEXT("Box_PreparationSlots")));
    auto* Slot0 = SlotRow ? Cast<UPreparationSlotWidgetBase>(SlotRow->GetChildAt(0)) : nullptr;
    auto* Label0 = Slot0 ? Cast<UTextBlock>(Slot0->GetWidgetFromName(TEXT("Text_EmptyLabel"))) : nullptr;
    if (TestNotNull(TEXT("First slot label"), Label0))
        TestEqual(TEXT("Filled slot names item"), Label0->GetText().ToString(), FString(TEXT("样品 0")));
    Slate->Tick(FGeometry(), 0., 1.f);
    TestTrue(TEXT("Second slot opens"), Desk->OpenPreparationPageForSlot(1));
    auto* Occupied = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (TestNotNull(TEXT("Occupied item row"), Occupied))
        TestFalse(TEXT("Already placed item is disabled"), Occupied->GetIsEnabled());
    auto* Second = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_1")));
    if (TestNotNull(TEXT("Second preview row"), Second)) Second->OnClicked.Broadcast();
    Confirm->OnClicked.Broadcast();
    TestTrue(TEXT("Second slot receives its own item"), Desk->GetPreviewDraftSlots()[1] == Entries[1].Preparation);
    Slate->Tick(FGeometry(), 0., 1.f);
    TestTrue(TEXT("Filled first slot can reopen"), Desk->OpenPreparationPageForSlot(0));
    TestEqual(TEXT("Current item is preselected"), Page->GetHighlightedPreparationIndex(), 0);
    auto* Third = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_2")));
    if (TestNotNull(TEXT("Replacement row"), Third)) Third->OnClicked.Broadcast();
    Confirm->OnClicked.Broadcast();
    TestTrue(TEXT("Replacement changes only first slot"), Desk->GetPreviewDraftSlots()[0] == Entries[2].Preparation
        && Desk->GetPreviewDraftSlots()[1] == Entries[1].Preparation);
    Slate->Tick(FGeometry(), 0., 1.f);
    TestTrue(TEXT("Third slot opens"), Desk->OpenPreparationPageForSlot(2));
    auto* FreeFirst = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (TestNotNull(TEXT("Released first item"), FreeFirst)) FreeFirst->OnClicked.Broadcast();
    Page->OnReturnRequestedNative.Broadcast();
    TestFalse(TEXT("Return without confirm does not write third slot"), Desk->GetPreviewDraftSlots()[2].IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskContactShadowTest,
    "Dispatch.Widget.CommissionDispatch.ContactShadows", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskContactShadowTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dispatch desk loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* Content = Cast<UCanvasPanel>(Desk->GetWidgetFromName(TEXT("Canvas_DeskContent")));
    auto* Dossier = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_BackgroundDossier")));
    auto* Sheet = Desk->GetPreparationPage();
    auto* Board = Sheet ? Cast<UImage>(Sheet->GetWidgetFromName(TEXT("Image_SelectionBoard"))) : nullptr;
    if (!TestNotNull(TEXT("Desk canvas"), Content) || !TestNotNull(TEXT("Dossier image"), Dossier)
        || !TestNotNull(TEXT("Folio image"), Board)) return false;
    auto* DossierSlot = Cast<UCanvasPanelSlot>(Dossier->Slot);
    auto* FolioSlot = Cast<UCanvasPanelSlot>(Sheet->Slot);
    auto* BoardSlot = Cast<UCanvasPanelSlot>(Board->Slot);
    if (!TestNotNull(TEXT("Dossier artwork placement"), DossierSlot)
        || !TestNotNull(TEXT("Folio placement"), FolioSlot)
        || !TestNotNull(TEXT("Folio artwork placement"), BoardSlot)) return false;

    float DossierContactOpacity = 0.f;
    for (const auto& Pair : { TPair<const TCHAR*, UImage*>(TEXT("Dossier"), Dossier),
                              TPair<const TCHAR*, UImage*>(TEXT("Folio"), Board) })
    {
        const bool bFolio = FCString::Strcmp(Pair.Key, TEXT("Folio")) == 0;
        const FVector2D BasePosition = bFolio
            ? FolioSlot->GetPosition() + BoardSlot->GetPosition() : DossierSlot->GetPosition();
        const FVector2D BaseSize = bFolio ? BoardSlot->GetSize() : DossierSlot->GetSize();
        float ContactOpacity = 0.f;
        for (const TCHAR* Layer : { TEXT("Contact"), TEXT("Soft") })
        {
            const FString Name = FString::Printf(TEXT("Image_%sShadow%s"), Pair.Key, Layer);
            auto* Shadow = Cast<UImage>(Desk->GetWidgetFromName(*Name));
            if (!TestNotNull(*FString::Printf(TEXT("%s follows the physical board"), *Name), Shadow)) continue;
            TestTrue(*FString::Printf(TEXT("%s uses the board alpha silhouette"), *Name),
                Shadow->GetBrush().GetResourceObject() == Pair.Value->GetBrush().GetResourceObject());
            auto* Slot = Cast<UCanvasPanelSlot>(Shadow->Slot);
            if (!TestNotNull(*FString::Printf(TEXT("%s has desk placement"), *Name), Slot)) continue;
            TestTrue(*FString::Printf(TEXT("%s is on the moving desk beneath paper"), *Name),
                Shadow->GetParent() == Content && Slot->GetZOrder() == 0);
            const FVector2D Offset = Slot->GetPosition() - BasePosition;
            TestTrue(*FString::Printf(TEXT("%s touches the board without floating away"), *Name),
                Offset.X > 0.f && Offset.X <= (bFolio ? 26.f : 16.f)
                && Offset.Y > 0.f && Offset.Y <= (bFolio ? 36.f : 22.f)
                && Slot->GetSize().Equals(BaseSize, .1f));
            TestTrue(*FString::Printf(TEXT("%s does not steal clicks"), *Name),
                Shadow->GetVisibility() == ESlateVisibility::HitTestInvisible);
            const FLinearColor Tint = Shadow->GetColorAndOpacity();
            TestTrue(*FString::Printf(TEXT("%s is dark and translucent"), *Name),
                Tint.R < .1f && Tint.G < .1f && Tint.B < .1f && Tint.A > .02f && Tint.A < .55f);
            if (bFolio)
                TestTrue(*FString::Printf(TEXT("%s exposes enough dark edge on the wooden desk"), *Name),
                    Tint.A * Offset.Y >= 6.f);
            if (FCString::Strcmp(Layer, TEXT("Contact")) == 0)
            {
                ContactOpacity = Tint.A;
                if (bFolio) TestTrue(TEXT("Folio contact edge is stronger than the dossier's"), Tint.A > DossierContactOpacity + .12f);
                else DossierContactOpacity = Tint.A;
            }
            else TestTrue(*FString::Printf(TEXT("%s is lighter than the contact edge"), *Name), Tint.A < ContactOpacity);
        }
    }
    auto* LeftContact = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_FolioShadowLeftContact")));
    if (TestNotNull(TEXT("Folio has a left contact edge"), LeftContact))
    {
        auto* Slot = Cast<UCanvasPanelSlot>(LeftContact->Slot);
        if (TestNotNull(TEXT("Left contact edge is positioned on the desk"), Slot))
        {
            const FVector2D Offset = Slot->GetPosition() - FolioSlot->GetPosition() - BoardSlot->GetPosition();
            TestTrue(TEXT("Left edge hugs the board while top edge stays subtle"),
                Offset.X <= -4.f && Offset.X >= -8.f && Offset.Y <= -1.f && Offset.Y >= -4.f);
            TestTrue(TEXT("Left edge follows the actual folio silhouette"),
                Slot->GetSize().Equals(BoardSlot->GetSize(), .1f)
                && LeftContact->GetBrush().GetResourceObject() == Board->GetBrush().GetResourceObject());
            TestTrue(TEXT("Left edge stays beneath the folio and does not steal clicks"),
                LeftContact->GetParent() == Content && Slot->GetZOrder() == 0
                && LeftContact->GetVisibility() == ESlateVisibility::HitTestInvisible);
        }
        const FLinearColor Tint = LeftContact->GetColorAndOpacity();
        auto* RightContact = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_FolioShadowContact")));
        TestTrue(TEXT("Left contact edge is darker but softer than lower-right contact"),
            Tint.R <= .02f && Tint.G <= .01f && Tint.B <= .005f
            && Tint.A >= .38f && Tint.A <= .46f && RightContact
            && Tint.A < RightContact->GetColorAndOpacity().A);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionFolioLayoutTest,
    "Dispatch.Widget.CommissionDispatch.SelectionFolioLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionFolioLayoutTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dossier loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* DossierArt = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_BackgroundDossier")));
    if (TestNotNull(TEXT("Dossier artwork image"), DossierArt))
    {
        auto* Texture = Cast<UTexture2D>(DossierArt->GetBrush().GetResourceObject());
        if (TestNotNull(TEXT("Selected ring-clip dossier texture"), Texture))
        {
            TestEqual(TEXT("Chosen dossier texture is used"), Texture->GetPathName(),
                FString(TEXT("/Game/UI/Commission/Background/T_DispatchDossier_RingClip.T_DispatchDossier_RingClip")));
            TestEqual(TEXT("Dossier imported preview size"), Texture->GetImportedSize(), FIntPoint(1558, 1010));
        }
    }
    auto* Sheet = Desk->GetPreparationPage();
    if (!TestNotNull(TEXT("Resident selection sheet"), Sheet)) return false;
    auto* Board = Cast<UImage>(Sheet->GetWidgetFromName(TEXT("Image_SelectionBoard")));
    if (TestNotNull(TEXT("Separate folio artwork"), Board))
    {
        auto* Texture = Cast<UTexture2D>(Board->GetBrush().GetResourceObject());
        if (TestNotNull(TEXT("Folio retains the supporting metal button base"), Texture))
        {
            TestEqual(TEXT("Chosen folio texture is used"), Texture->GetPathName(),
                FString(TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots.T_PreparationSelection_FolioButtonSlots")));
            TestEqual(TEXT("Folio imported source size"), Texture->GetImportedSize(), FIntPoint(1050, 1498));
        }
    }
    TestNull(TEXT("Tab is part of folio texture, not a detached rectangle"), Sheet->GetWidgetFromName(TEXT("Border_SelectionTab")));
    auto* Tab = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_SelectionTab")));
    if (TestNotNull(TEXT("Dossier-view index tab"), Tab))
    {
        TestEqual(TEXT("Tab identifies adjacent sheet"), Tab->GetText().ToString(), FString(TEXT("交\n付\n清\n单")));
        auto* TabSlot = Cast<UCanvasPanelSlot>(Tab->Slot);
        if (TestNotNull(TEXT("Tab positioned on the paper"), TabSlot))
            TestTrue(TEXT("Tab remains in the initial 70px reveal"), TabSlot->GetPosition().X < 55.f && TabSlot->GetPosition().X + TabSlot->GetSize().X <= 70.f);
    }
    auto* Title = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_Title")));
    if (TestNotNull(TEXT("Folio title"), Title))
    {
        auto* TitleSlot = Cast<UCanvasPanelSlot>(Title->Slot);
        if (TestNotNull(TEXT("Folio title position"), TitleSlot))
            TestTrue(TEXT("Title clears the paper's top edge"), TitleSlot->GetPosition().Y >= 90.f);
    }
    TestNotNull(TEXT("List section heading"), Sheet->GetWidgetFromName(TEXT("Text_ListHeading")));
    auto* List = Cast<UScrollBox>(Sheet->GetWidgetFromName(TEXT("Scroll_Preparations")));
    if (TestNotNull(TEXT("Real list container"), List))
        TestEqual(TEXT("No fake inventory rows"), List->GetChildrenCount(), 0);
    TestNotNull(TEXT("Empty list indication"), Sheet->GetWidgetFromName(TEXT("Text_EmptyState")));
    TestNotNull(TEXT("Detail section heading"), Sheet->GetWidgetFromName(TEXT("Text_DetailHeading")));
    TestNotNull(TEXT("Detail empty-state copy"), Sheet->GetWidgetFromName(TEXT("Text_DetailEmpty")));
    auto* Confirm = Cast<UButton>(Sheet->GetWidgetFromName(TEXT("Button_ConfirmPreparation")));
    if (TestNotNull(TEXT("Future placement action is visibly authored"), Confirm))
        TestFalse(TEXT("Placement cannot act before item binding"), Confirm->GetIsEnabled());
    auto* ReturnButton = Cast<UButton>(Sheet->GetWidgetFromName(TEXT("Button_ReturnToDossier")));
    for (UButton* Button : {ReturnButton, Confirm})
    {
        if (!TestNotNull(TEXT("Independent action button"), Button)) continue;
        const FButtonStyle& Style = Button->GetStyle();
        TestNotNull(TEXT("Button has its own visible normal artwork"), Style.Normal.GetResourceObject());
        TestTrue(TEXT("Button hover is brighter than normal"),
            Style.Hovered.TintColor.GetSpecifiedColor().R > Style.Normal.TintColor.GetSpecifiedColor().R);
        TestTrue(TEXT("Button press is darker than normal"),
            Style.Pressed.TintColor.GetSpecifiedColor().R < Style.Normal.TintColor.GetSpecifiedColor().R);
        TestTrue(TEXT("Button label moves down while pressed"),
            Style.PressedPadding.Top > Style.NormalPadding.Top);
        TestTrue(TEXT("Disabled button remains visible but muted"),
            Style.Disabled.GetResourceObject() != nullptr
            && Style.Disabled.TintColor.GetSpecifiedColor().R < Style.Normal.TintColor.GetSpecifiedColor().R);
    }
    if (ReturnButton && Confirm)
        TestTrue(TEXT("Return and confirm sample separate plates from the retained base"),
            FBox2f(ReturnButton->GetStyle().Normal.GetUVRegion()) != FBox2f(Confirm->GetStyle().Normal.GetUVRegion()));
    auto* Return = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_Return")));
    if (TestNotNull(TEXT("Return control label"), Return))
        TestTrue(TEXT("Return direction is explicit"), Return->GetText().ToString().StartsWith(TEXT("←")));
    auto* ReturnSurface = Cast<UBorder>(Sheet->GetWidgetFromName(TEXT("Border_ReturnSurface")));
    if (TestNotNull(TEXT("Legacy return surface"), ReturnSurface))
        TestEqual(TEXT("Legacy return surface stays hidden"),
            ReturnSurface->GetVisibility(), ESlateVisibility::Collapsed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskCompositeTest,
    "Dispatch.Widget.CommissionDispatch.DeskComposite", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskCompositeTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dispatch desk loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* Image = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_PanDesk")));
    if (!TestNotNull(TEXT("Continuous desk image"), Image)) return false;
    auto* Texture = Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
    if (!TestNotNull(TEXT("Desk texture"), Texture)) return false;
    TestEqual(TEXT("Current separate wood texture is used"), Texture->GetPathName(),
        FString(TEXT("/Game/UI/Commission/Background/ChatGPT_图像_2026年9月30日_15_33_25.ChatGPT_图像_2026年9月30日_15_33_25")));
    TestEqual(TEXT("Current wood source size"), Texture->GetImportedSize(), FIntPoint(2083, 755));
    TSet<FString> ReferencedTextures;
    Desk->WidgetTree->ForEachWidget([&ReferencedTextures](UWidget* Widget)
    {
        if (const auto* DecorImage = Cast<UImage>(Widget))
        {
            if (const auto* DecorTexture = Cast<UTexture2D>(DecorImage->GetBrush().GetResourceObject()))
                ReferencedTextures.Add(DecorTexture->GetPathName());
        }
    });
    TestTrue(TEXT("Left desk decoration remains bound"), ReferencedTextures.Contains(
        TEXT("/Game/UI/Commission/Background/ChatGPT_图像_2026年9月30日_15_36_34.ChatGPT_图像_2026年9月30日_15_36_34")));
    TestTrue(TEXT("Right desk decoration remains bound"), ReferencedTextures.Contains(
        TEXT("/Game/UI/Commission/Background/ChatGPT_图像_2026年9月30日_15_36_42.ChatGPT_图像_2026年9月30日_15_36_42")));
    return true;
}

// Catches stale image-overlay wiring, popup creation, re-entry and state loss.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskPanTest,
    "Dispatch.Widget.CommissionDispatch.DeskPanInteraction", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskPanTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("DeskTest.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    NPC->NPCID = TEXT("DeskTest.NPC");
    TestTrue(TEXT("Initialize UI-only draft"), Desk->InitializePreviewDraft(Commission, NPC, {}));
    const auto Slate = Desk->TakeWidget();
    auto* Content = Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"));
    auto* Row = Cast<UHorizontalBox>(Desk->GetWidgetFromName(TEXT("Box_PreparationSlots")));
    if (!TestNotNull(TEXT("Movable desk exists"), Content) || !Row) return false;
    auto* Resident = Desk->GetPreparationPage();
    TestNotNull(TEXT("Page exists before click"), Resident);
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Slot = Cast<UUserWidget>(Row->GetChildAt(I));
        auto* Button = Slot ? Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
        if (!TestNotNull(TEXT("Real slot button"), Button)) continue;
        Button->OnClicked.Broadcast();
        TestTrue(TEXT("Real click starts navigation"), Desk->IsPreparationPageOpen());
        TestEqual(TEXT("Clicked index"), Desk->GetSelectedPreparationSlotIndex(), I);
        TestFalse(TEXT("Repeated open rejected"), Desk->OpenPreparationPageForSlot((I + 1) % 3));
        TestEqual(TEXT("Repeat does not change index"), Desk->GetSelectedPreparationSlotIndex(), I);
        TestTrue(TEXT("Same resident page"), Resident == Desk->GetPreparationPage());
        TestTrue(TEXT("Dossier remains visible"), Desk->GetVisibility() != ESlateVisibility::Collapsed);
        Slate->Tick(FGeometry(), 0., .425f);
        const float Mid = Content->GetRenderTransform().Translation.X;
        TestTrue(TEXT("Pan has an intermediate frame"), Mid < -1.f && Mid > -849.f);
        Slate->Tick(FGeometry(), 0., .425f);
        TestTrue(TEXT("Pan reaches destination"), FMath::IsNearlyEqual(Content->GetRenderTransform().Translation.X, -850.f, .1f));
        Desk->ClosePreparationPage();
        TestFalse(TEXT("Opening during return rejected"), Desk->OpenPreparationPageForSlot(I));
        Slate->Tick(FGeometry(), 0., .85f);
        TestTrue(TEXT("Return settles at original view"), FMath::IsNearlyZero(Content->GetRenderTransform().Translation.X));
        TestFalse(TEXT("Closed"), Desk->IsPreparationPageOpen());
        TestTrue(TEXT("Closing keeps resident instance"), Resident == Desk->GetPreparationPage());
        for (const auto& Ref : Desk->GetPreviewDraftSlots()) TestFalse(TEXT("No item assignment"), Ref.IsValid());
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskReversalTest,
    "Dispatch.Widget.CommissionDispatch.DeskPanReversalAndLifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskReversalTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!Desk) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("Preserved.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>(); NPC->NPCID = TEXT("Preserved.NPC");
    FCommissionPreparationViewData Item;
    Item.Preparation.Type = ECommissionPreparationType::Item; Item.Preparation.ContentID = TEXT("ExistingDraft");
    Desk->InitializePreviewDraft(Commission, NPC, {Item});
    const auto Slate = Desk->TakeWidget();
    Desk->SelectPreparationSlot(0); Desk->ChoosePreviewPreparation(0);
    auto* Content = Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"));
    if (!Content) return false;
    Desk->OpenPreparationPageForSlot(2);
    Slate->Tick(FGeometry(), 0., .3f);
    const auto Before = Content->GetRenderTransform().Translation.X;
    const FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
    TestTrue(TEXT("Esc handled during forward motion"), Slate->OnPreviewKeyDown(FGeometry(), Escape).IsEventHandled());
    TestEqual(TEXT("Reversal does not jump"), Content->GetRenderTransform().Translation.X, Before);
    TestFalse(TEXT("Cannot reopen during reverse"), Desk->OpenPreparationPageForSlot(1));
    TestFalse(TEXT("Cannot confirm from moving desk"), Desk->RequestPreviewDispatch());
    Slate->Tick(FGeometry(), 0., .1f);
    TestTrue(TEXT("Reverse moves continuously toward origin"), Content->GetRenderTransform().Translation.X > Before);
    Slate->Tick(FGeometry(), 0., .85f);
    TestTrue(TEXT("Existing draft preserved"), Desk->GetPreviewDraftSlots()[0] == Item.Preparation);
    TestFalse(TEXT("Esc at origin is not swallowed"), Slate->OnPreviewKeyDown(FGeometry(), Escape).IsEventHandled());
    Desk->OpenPreparationPageForSlot(1); Slate->Tick(FGeometry(), 0., .2f);
    Desk->InitializePreviewDraft(Commission, NPC, {});
    TestTrue(TEXT("Reinitialize resets mid-animation position"), Content->GetRenderTransform().Translation.IsNearlyZero());
    TestFalse(TEXT("Reinitialize closes navigation"), Desk->IsPreparationPageOpen());
    TestEqual(TEXT("Reinitialize resets selection"), Desk->GetSelectedPreparationSlotIndex(), INDEX_NONE);
    FCommissionDispatchPreviewResult Result;
    Desk->OnCommissionDispatchPreviewConfirmedNative.AddLambda([&](const FCommissionDispatchPreviewResult& R) { Result = R; });
    TestTrue(TEXT("Preview only confirmation after return"), Desk->RequestPreviewDispatch());
    TestEqual(TEXT("Commission identity preserved"), Result.CommissionID, Commission->CommissionID);
    TestEqual(TEXT("NPC identity preserved"), Result.NPCID, NPC->NPCID);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskGeometryTest,
    "Dispatch.Widget.CommissionDispatch.DeskPanRenderedGeometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskGeometryTest::RunTest(const FString&)
{
    for (const FVector2D Resolution : {FVector2D(1920,1080), FVector2D(2560,1440), FVector2D(2560,1080), FVector2D(1280,960)})
    {
        auto* Desk = MakeDesk(); if (!Desk) return false;
        auto* Commission = NewObject<UCommissionDefinition>(); Commission->MaxPreparationSlots = 3;
        auto* NPC = NewObject<UNPCDefinition>();
        TArray<FCommissionPreparationViewData> Samples;
        const TCHAR* Names[] = {TEXT("干粮"), TEXT("绷带"), TEXT("油灯"), TEXT("旧地图碎片")};
        const TCHAR* Descriptions[] = {TEXT("用油纸包裹的干粮，适合路上携带。"), TEXT("可用于简单包扎的干净布条。"),
            TEXT("便携的旧油灯，灯芯还能点燃。"), TEXT("只剩半角的旧地图，地名已经模糊。")};
        const TCHAR* Icons[] = {
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Ration.T_Preview_Ration"),
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Bandage.T_Preview_Bandage"),
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Lantern.T_Preview_Lantern"),
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_MapFragment.T_Preview_MapFragment")};
        for (int32 SampleIndex = 0; SampleIndex < UE_ARRAY_COUNT(Names); ++SampleIndex)
        {
            auto& Sample = Samples.AddDefaulted_GetRef();
            Sample.Preparation.Type = ECommissionPreparationType::Item;
            Sample.Preparation.ContentID = FName(*FString::Printf(TEXT("RenderSample.%d"), SampleIndex));
            Sample.DisplayName = FText::FromString(Names[SampleIndex]);
            Sample.Description = FText::FromString(Descriptions[SampleIndex]);
            Sample.Icon = LoadObject<UTexture2D>(nullptr, Icons[SampleIndex]);
        }
        Desk->InitializePreviewDraft(Commission, NPC, Samples);
        const auto Slate = Desk->TakeWidget();
        auto Window = SNew(SVirtualWindow).Size(Resolution); Window->SetContent(Slate);
        FHittestGrid Grid; FWidgetRenderer Renderer(true);
        auto* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
        auto Draw = [&]() { Renderer.DrawWindow(Target, Grid, Window, 1.f, Resolution, 0.f); FlushRenderingCommands(); };
        FAssetCompilingManager::Get().FinishAllCompilation();
        FSlateApplication::Get().RegisterVirtualWindow(Window);
        Draw();
        if (Resolution.Equals(FVector2D(1920, 1080)))
        {
            TArray<FColor> Pixels;
            Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
            const FString File = FPaths::ProjectSavedDir() / TEXT("Automation/CommissionDeskPan/Dossier_1920x1080.bmp");
            TestTrue(TEXT("Initial dossier view rendered evidence saved"),
                FFileHelper::CreateBitmap(*File, 1920, 1080, Pixels.GetData()));
            // Capture the actual book region, not a reconstructed mockup.
            auto CaptureSlots = [&](const TCHAR* Name)
            {
                Draw();
                TArray<FColor> Region;
                const FIntRect Rect(850, 550, 1560, 875);
                Target->GameThread_GetRenderTargetResource()->ReadPixels(Region, FReadSurfaceDataFlags(), Rect);
                TArray64<uint8> PNG;
                FImageUtils::PNGCompressImageArray(Rect.Width(), Rect.Height(), Region, PNG);
                const FString Path = FPaths::ProjectSavedDir() / TEXT("Automation/CommissionDeskPan") / (FString(Name) + TEXT(".png"));
                TestTrue(TEXT("Native preparation region captured"), FFileHelper::SaveArrayToFile(PNG, *Path));
            };
            auto* First = Cast<UPreparationSlotWidgetBase>(Desk->GetWidgetFromName(TEXT("PreparationSlot_1")));
            auto* Second = Cast<UPreparationSlotWidgetBase>(Desk->GetWidgetFromName(TEXT("PreparationSlot_2")));
            if (First && Second)
            {
                CaptureSlots(TEXT("PrintedCard_Empty"));
                auto* FirstButton = CastChecked<UButton>(First->GetWidgetFromName(TEXT("Button_PreparationSlot")));
                FirstButton->OnHovered.Broadcast();
                First->NativeTick(FGeometry(), .3f);
                CaptureSlots(TEXT("CompactGrid_HoverEmpty"));
                FirstButton->OnUnhovered.Broadcast();
                First->NativeTick(FGeometry(), .3f);
                First->SetPreviewPreparation(&Samples[3]);
                First->SetSlotSelected(true);
                CaptureSlots(TEXT("FilledSelected_NoCornerBleed"));
                First->SetSlotSelected(false);
                auto* HoverButton = CastChecked<UButton>(Second->GetWidgetFromName(TEXT("Button_PreparationSlot")));
                HoverButton->OnHovered.Broadcast();
                Second->NativeTick(FGeometry(), .3f);
                CaptureSlots(TEXT("PrintedCard_FilledHoverEmpty"));
                HoverButton->OnPressed.Broadcast();
                Second->NativeTick(FGeometry(), .1f);
                CaptureSlots(TEXT("PrintedCard_FilledPressedEmpty"));
                HoverButton->OnReleased.Broadcast();
                HoverButton->OnUnhovered.Broadcast();
                Second->NativeTick(FGeometry(), .3f);
                First->SetPreviewPreparation(nullptr);
            }
        }
        auto* Viewport = Desk->GetWidgetFromName(TEXT("Size_DeskViewport"));
        auto* Page = Desk->GetPreparationPage();
        if (!Viewport || !Page) return false;
        const auto View = Viewport->GetCachedGeometry();
        const FVector2D Min = View.LocalToAbsolute(FVector2D::ZeroVector);
        const FVector2D Max = View.LocalToAbsolute(View.GetLocalSize());
        TestTrue(TEXT("Fixed logical viewport"), View.GetLocalSize().Equals(FVector2D(1920,1080), .5f));
        TestTrue(TEXT("Uniform 16:9 scaling"), FMath::IsNearlyEqual((Max.X-Min.X)/(Max.Y-Min.Y), 1920.f/1080.f, .001f));
        const auto SheetStart = Page->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector);
        TestTrue(TEXT("Only 70 logical pixels of sheet visible at origin"), FMath::IsNearlyEqual((Max.X-SheetStart.X)/View.Scale, 70.f, 1.f));
        for (int32 I=0; I<3; ++I)
        {
            auto* Child = Cast<UUserWidget>(Desk->GetWidgetFromName(FName(*FString::Printf(TEXT("PreparationSlot_%d"), I+1))));
            auto* Button = Child ? Cast<UButton>(Child->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
            if (!Button) return false;
            const auto Geometry = Button->GetCachedGeometry();
            const auto Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
            bool Hit = false;
            auto BubblePath = Grid.GetBubblePath(Center,0.f,false);
            FWidgetPath EventPath(BubblePath);
            for (const auto& Entry : BubblePath) Hit |= Entry.Widget == Button->GetCachedWidget();
            TestTrue(TEXT("Pointer reaches actual slot button"), Hit);
            const auto SButton = Button->GetCachedWidget();
            const FPointerEvent Move(0,Center,Center,TSet<FKey>(),EKeys::Invalid,0.f,FModifierKeysState());
            SButton->OnMouseEnter(Geometry,Move);
            TSet<FKey> Keys; Keys.Add(EKeys::LeftMouseButton);
            const FPointerEvent Down(0,Center,Center,Keys,EKeys::LeftMouseButton,0.f,FModifierKeysState());
            FSlateApplication::Get().RoutePointerDownEvent(EventPath,Down);
            const FPointerEvent Up(0,Center,Center,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState());
            FSlateApplication::Get().RoutePointerUpEvent(EventPath,Up); SButton->OnMouseLeave(Move);
            TestTrue(TEXT("Pointer click starts pan"), Desk->IsPreparationPageOpen());
            Slate->Tick(FGeometry(),0.,.85f);
            if (I == 0 && Resolution.Equals(FVector2D(1920, 1080)))
            {
                Draw();
                TArray<FColor> EmptyPixels;
                Target->GameThread_GetRenderTargetResource()->ReadPixels(EmptyPixels);
                const FString EmptyFile = FPaths::ProjectSavedDir() /
                    TEXT("Automation/CommissionDeskPan/Sheet_NoSelection_1920x1080.bmp");
                TestTrue(TEXT("Disabled confirmation button rendered evidence saved"),
                    FFileHelper::CreateBitmap(*EmptyFile, 1920, 1080, EmptyPixels.GetData()));
            }
            Cast<UPreparationSelectionWidgetBase>(Page)->SelectPreparation(0);
            Draw();
            Cast<UPreparationSelectionWidgetBase>(Page)->UpdateScrollThumb();
            if (I == 0)
            {
                auto* List = Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations")));
                auto* Rail = Cast<UImage>(Page->GetWidgetFromName(TEXT("Image_PreparationScrollTrack")));
                auto* Thumb = Cast<UImage>(Page->GetWidgetFromName(TEXT("Image_PreparationScrollThumb")));
                const auto* RailSlot = Rail ? Cast<UCanvasPanelSlot>(Rail->Slot) : nullptr;
                const auto* ThumbSlot = Thumb ? Cast<UCanvasPanelSlot>(Thumb->Slot) : nullptr;
                if (!List || !RailSlot || !ThumbSlot) return false;
                const float ExpectedHeight = FMath::Clamp(RailSlot->GetSize().Y * List->GetViewFraction(),
                    120.f, RailSlot->GetSize().Y);
                TestTrue(TEXT("Scrollbar thumb reflects visible list fraction"),
                    FMath::IsNearlyEqual(ThumbSlot->GetSize().Y, ExpectedHeight, 1.f));
                UE_LOG(LogTemp, Display, TEXT("Preparation scrollbar: view fraction %.3f, end offset %.1f, thumb %.1f / rail %.1f"),
                    List->GetViewFraction(), List->GetScrollOffsetOfEnd(), ThumbSlot->GetSize().Y, RailSlot->GetSize().Y);
                Draw();
            }
            for (int32 J=1; J<=3; ++J)
            {
                auto* Slot = Desk->GetWidgetFromName(FName(*FString::Printf(TEXT("PreparationSlot_%d"),J)));
                const auto G = Slot->GetCachedGeometry();
                const auto A = G.LocalToAbsolute(FVector2D::ZeroVector), B = G.LocalToAbsolute(G.GetLocalSize());
                TestTrue(TEXT("All three slots retained inside clipped view"), A.X >= Min.X-1 && B.X <= Max.X+1 && A.Y >= Min.Y-1 && B.Y <= Max.Y+1);
            }
            const auto P = Page->GetCachedGeometry();
            TestTrue(TEXT("Full selection sheet inside view"), P.LocalToAbsolute(FVector2D::ZeroVector).X >= Min.X && P.LocalToAbsolute(P.GetLocalSize()).X <= Max.X+1);
            if (I==0)
            {
                TArray<FColor> Pixels; Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
                const FString File = FPaths::ProjectSavedDir()/TEXT("Automation/CommissionDeskPan")/FString::Printf(TEXT("Sheet_%dx%d.bmp"),int32(Resolution.X),int32(Resolution.Y));
                TestTrue(TEXT("Rendered evidence saved"), FFileHelper::CreateBitmap(*File,int32(Resolution.X),int32(Resolution.Y),Pixels.GetData()));
            }
            const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
            TestTrue(TEXT("Esc closes rendered sheet"), Slate->OnPreviewKeyDown(FGeometry(),Escape).IsEventHandled());
            Slate->Tick(FGeometry(),0.,.85f); Draw();
        }
        FSlateApplication::Get().UnregisterVirtualWindow(Window);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskMigrationGuardTest,
    "Dispatch.Widget.CommissionDispatch.DeskMigrationGuard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskMigrationGuardTest::RunTest(const FString&)
{
    auto* Root = NewObject<UCanvasPanel>();
    TestFalse(TEXT("Missing original hierarchy rejected"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    auto* Preparation = NewObject<UCanvasPanel>(Root, TEXT("Canvas_PreparationPlaceholders"));
    auto* ParentSlot = Root->AddChildToCanvas(Preparation);
    ParentSlot->SetAnchors(FAnchors(0,0,1,1)); ParentSlot->SetOffsets(FMargin(0));
    auto* Row = NewObject<UHorizontalBox>(Root, TEXT("Box_PreparationSlots"));
    auto* RowSlot = Preparation->AddChildToCanvas(Row); RowSlot->SetPosition(FVector2D(871,623)); RowSlot->SetSize(FVector2D(671,217));
    for (int I=0; I<3; ++I) Row->AddChild(NewObject<UPreparationSlotWidgetBase>(Root));
    TestTrue(TEXT("Known safe layout accepted"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    RowSlot->SetPosition(FVector2D(100,623));
    TestFalse(TEXT("Slots clipped after pan rejected"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    RowSlot->SetPosition(FVector2D(871,623)); Row->RemoveChildAt(2);
    TestFalse(TEXT("Missing third slot rejected"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskDesignerTest,
    "Dispatch.Widget.CommissionDispatch.DesignerFullDesk", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskDesignerTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk(); if (!Desk) return false;
    Desk->SetDesignerFlags(EWidgetDesignFlags::Designing);
    const auto Slate = Desk->TakeWidget();
    TestNull(TEXT("Obsolete background removed from authored tree"), Desk->GetWidgetFromName(TEXT("Image_BackgroundDesk")));
    auto* Size = Cast<USizeBox>(Desk->GetWidgetFromName(TEXT("Size_DeskViewport")));
    if (!Size) return false;
    TestEqual(TEXT("Designer spans full desk"), Size->GetWidthOverride(), 3240.f);
    TestTrue(TEXT("Designer does not clip the desk"), Size->GetClipping() == EWidgetClipping::Inherit);
    auto* Runtime = MakeDesk(); if (!Runtime) return false;
    const auto RuntimeSlate = Runtime->TakeWidget();
    auto* RuntimeSize = Cast<USizeBox>(Runtime->GetWidgetFromName(TEXT("Size_DeskViewport")));
    if (!RuntimeSize) return false;
    TestEqual(TEXT("Runtime remains fixed width"), RuntimeSize->GetWidthOverride(), 1920.f);
    TestTrue(TEXT("Runtime always clips"), RuntimeSize->GetClipping() == EWidgetClipping::ClipToBoundsAlways);
    return true;
}
#endif
