#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Widgets/SWidget.h"
#include "Slate/WidgetRenderer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "RenderingThread.h"
#include "Widgets/Layout/SBorder.h"
#include "Brushes/SlateColorBrush.h"
#include "AssetCompilingManager.h"
#include "Input/HittestGrid.h"
#include "Types/ReflectionMetadata.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Commission/CommissionTypes.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotTransitionTest,
    "Dispatch.Widget.PreparationSlot.Transition",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotTransitionTest::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!TestNotNull(TEXT("Slot class"), Class)) return false;
    auto* Slot = Cast<UPreparationSlotWidgetBase>(NewObject<UUserWidget>(GetTransientPackage(), Class));
    if (!TestNotNull(TEXT("Slot supports smooth interaction"), Slot)) return false;
    TestTrue(TEXT("Runtime class schedules native transition ticks"),
        CastChecked<UWidgetBlueprintGeneratedClass>(Class)->ClassRequiresNativeTick());
    Slot->Initialize();
    const auto Slate = Slot->TakeWidget();
    auto* Button = Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot")));
    auto* Frame = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_HoverFrame")));
    auto* Interior = Cast<UBorder>(Slot->GetWidgetFromName(TEXT("Border_Interior")));
    auto* Label = Cast<UTextBlock>(Slot->GetWidgetFromName(TEXT("Text_EmptyLabel")));
    if (!Button || !Frame || !Interior || !Label) return false;
    TestNull(TEXT("Rejected vine artwork is absent from slot"), Slot->GetWidgetFromName(TEXT("Image_VineLeft")));
    TestNull(TEXT("Rejected mirrored vine artwork is absent from slot"), Slot->GetWidgetFromName(TEXT("Image_VineRight")));
    auto* Glow = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_SlotGlow")));
    auto* Registration = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_Registration")));
    if (!TestNotNull(TEXT("Independent warm glow"), Glow) || !Registration) return false;
    const FLinearColor RestInk = Label->GetColorAndOpacity().GetSpecifiedColor();
    TestEqual(TEXT("No opaque empty-slot fill"), Interior->GetBrushColor().A, 0.f);
    Button->OnHovered.Broadcast();
    TestEqual(TEXT("Enter does not snap"), Glow->GetRenderOpacity(), 0.f);
    Slot->NativeTick(FGeometry(), .075f);
    const float Mid = Glow->GetRenderOpacity();
    TestTrue(TEXT("Hover fades in"), Mid > 0.f && Mid < .72f);
    TestTrue(TEXT("Label gains ink contrast"), Label->GetColorAndOpacity().GetSpecifiedColor().R < RestInk.R);
    Button->OnUnhovered.Broadcast();
    Slot->NativeTick(FGeometry(), .025f);
    TestTrue(TEXT("Quick reversal fades from current state"), Glow->GetRenderOpacity() > 0.f && Glow->GetRenderOpacity() < Mid);
    Button->OnHovered.Broadcast();
    Slot->NativeTick(FGeometry(), .3f);
    const float HoverGlow = Glow->GetRenderOpacity();
    Button->OnPressed.Broadcast();
    Slot->NativeTick(FGeometry(), .1f);
    TestTrue(TEXT("Press contracts warm highlight"), Glow->GetRenderOpacity() < HoverGlow);
    TestEqual(TEXT("Printed page does not sink"), Button->GetChildAt(0)->GetRenderTransform().Translation.Y, 0.0);
    TestTrue(TEXT("Press contracts plus"), Slot->GetWidgetFromName(TEXT("Overlay_Add"))->GetRenderTransform().Scale.X < 1.f);
    Button->OnReleased.Broadcast();
    Button->OnUnhovered.Broadcast();
    Slot->NativeTick(FGeometry(), .3f);
    TestEqual(TEXT("Leave clears glow"), Glow->GetRenderOpacity(), 0.f);
    Slot->SetSlotSelected(true);
    TestTrue(TEXT("Active slot remains identifiable"), Glow->GetRenderOpacity() > 0.f);
    Slot->SetSlotSelected(false);
    TestEqual(TEXT("Previous active slot releases"), Glow->GetRenderOpacity(), 0.f);
    Slot->NativeDestruct();
    Slot->NativeConstruct();
    TestEqual(TEXT("Reopen starts idle"), Frame->GetRenderOpacity(), 0.f);
    Slot->ReleaseSlateResources(true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotCornerFeedbackTest,
    "Dispatch.Widget.PreparationSlot.CornerFeedback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotCornerFeedbackTest::RunTest(const FString&)
{
    UClass* Class = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!Class) return false;
    auto* Slot = NewObject<UPreparationSlotWidgetBase>(GetTransientPackage(), Class);
    Slot->Initialize();
    const auto Slate = Slot->TakeWidget();
    auto* Button = Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot")));
    auto* Registration = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_Registration")));
    if (!Button || !Registration) return false;
    TArray<UImage*> Corners;
    for (const TCHAR* Name : {TEXT("Image_CornerTL"), TEXT("Image_CornerTR"), TEXT("Image_CornerBL"), TEXT("Image_CornerBR")})
    {
        auto* Corner = Cast<UImage>(Slot->GetWidgetFromName(Name));
        if (!TestNotNull(TEXT("Each corner has independent feedback"), Corner)) return false;
        Corners.Add(Corner);
        TestEqual(TEXT("Idle corner embellishment hidden"), Corner->GetRenderOpacity(), 0.f);
        TestTrue(TEXT("Decoration cannot block clicking"), Corner->GetVisibility() == ESlateVisibility::HitTestInvisible);
    }
    const auto* Bounds = CastChecked<UCanvasPanelSlot>(Registration->Slot);
    const auto* TopRule = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_RegistrationTopRule")));
    if (TestNotNull(TEXT("Horizontal ornament is separate from circular arc"), TopRule))
    {
        const auto* TopBounds = CastChecked<UCanvasPanelSlot>(TopRule->Slot);
        const float Span = TopBounds->GetAnchors().Maximum.X - TopBounds->GetAnchors().Minimum.X;
        TestTrue(TEXT("Printed top rule stays close to circle width"), Span >= .90f && Span <= .98f);
    }
    const auto Brown = Registration->GetColorAndOpacity();
    Button->OnHovered.Broadcast();
    Slot->NativeTick(FGeometry(), .075f);
    TestTrue(TEXT("Corner fades in without snapping"), Corners[0]->GetRenderOpacity() > 0.f && Corners[0]->GetRenderOpacity() < 1.f);
    Slot->NativeTick(FGeometry(), .3f);
    for (auto* Corner : Corners)
    {
        const auto Color = Corner->GetColorAndOpacity();
        TestTrue(TEXT("Four corners become red"), Color.R > Color.G * 3.f && Corner->GetRenderOpacity() > .8f);
    }
    TestEqual(TEXT("Hover leaves central ink brown"), Registration->GetColorAndOpacity(), Brown);
    const auto HoverRed = Corners[0]->GetColorAndOpacity();
    Button->OnPressed.Broadcast();
    Slot->NativeTick(FGeometry(), .1f);
    TestTrue(TEXT("Pressed corner darkens"), Corners[0]->GetColorAndOpacity().R < HoverRed.R);
    Button->OnReleased.Broadcast();
    Button->OnUnhovered.Broadcast();
    Slot->SetSlotSelected(true);
    Slot->NativeTick(FGeometry(), .3f);
    TestTrue(TEXT("Selected corners survive pointer leave"), Corners[0]->GetRenderOpacity() > .8f);
    FCommissionPreparationViewData Filled;
    Filled.DisplayName = FText::FromString(TEXT("绷带"));
    Slot->SetPreviewPreparation(&Filled);
    for (auto* Corner : Corners)
        TestEqual(TEXT("Filled paper card covers empty-slot corner accents"), Corner->GetRenderOpacity(), 0.f);
    Button->OnHovered.Broadcast();
    Slot->NativeTick(FGeometry(), .3f);
    for (auto* Corner : Corners)
        TestEqual(TEXT("Hovering a filled card does not expose empty-slot corners"), Corner->GetRenderOpacity(), 0.f);
    Slot->SetPreviewPreparation(nullptr);
    TestTrue(TEXT("Clearing card restores selected empty-slot corners"), Corners[0]->GetRenderOpacity() > .8f);
    Button->OnUnhovered.Broadcast();
    Slot->NativeTick(FGeometry(), .3f);
    Slot->SetSlotSelected(false);
    TestEqual(TEXT("Changing active slot removes red corners"), Corners[0]->GetRenderOpacity(), 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotPrintedGridTest,
    "Dispatch.Widget.PreparationSlot.PrintedGrid",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotPrintedGridTest::RunTest(const FString&)
{
    UClass* Class = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!TestNotNull(TEXT("Preparation slot loads"), Class)) return false;
    auto* Slot = NewObject<UPreparationSlotWidgetBase>(GetTransientPackage(), Class);
    Slot->Initialize();
    auto* Arc = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_Registration")));
    auto* Top = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_RegistrationTopRule")));
    auto* Bottom = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_RegistrationBottomRule")));
    auto* Divider = Cast<UBorder>(Slot->GetWidgetFromName(TEXT("Border_ColumnDivider")));
    if (!TestNotNull(TEXT("Unstretched original arc"), Arc)
        || !TestNotNull(TEXT("Original top rule"), Top)
        || !TestNotNull(TEXT("Original bottom rule"), Bottom)
        || !TestNotNull(TEXT("Shared column divider"), Divider)) return false;
    const auto* ArcSlot = Cast<UCanvasPanelSlot>(Arc->Slot);
    if (!TestNotNull(TEXT("Arc has editable canvas bounds"), ArcSlot)) return false;
    const auto* Desk = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation.WBP_DispatchPage_Preparation"));
    const auto* Row = Desk && Desk->WidgetTree
        ? Cast<UHorizontalBox>(Desk->WidgetTree->FindWidget(TEXT("Box_PreparationSlots"))) : nullptr;
    const auto* RowSlot = Row ? Cast<UCanvasPanelSlot>(Row->Slot) : nullptr;
    const auto* ChildSlot = Row ? Cast<UHorizontalBoxSlot>(Row->GetChildAt(0)->Slot) : nullptr;
    if (!TestNotNull(TEXT("Parent row geometry"), RowSlot)
        || !TestNotNull(TEXT("First slot spacing"), ChildSlot)) return false;
    UE_LOG(LogTemp, Display, TEXT("Preparation layout: row=%s paddingX=%.1f+%.1f arcX=%.3f..%.3f topX=%.3f..%.3f bottomX=%.3f..%.3f"),
        *RowSlot->GetSize().ToString(), ChildSlot->GetPadding().Left, ChildSlot->GetPadding().Right,
        ArcSlot->GetAnchors().Minimum.X, ArcSlot->GetAnchors().Maximum.X,
        CastChecked<UCanvasPanelSlot>(Top->Slot)->GetAnchors().Minimum.X,
        CastChecked<UCanvasPanelSlot>(Top->Slot)->GetAnchors().Maximum.X,
        CastChecked<UCanvasPanelSlot>(Bottom->Slot)->GetAnchors().Minimum.X,
        CastChecked<UCanvasPanelSlot>(Bottom->Slot)->GetAnchors().Maximum.X);
    const FMargin Padding = ChildSlot->GetPadding();
    const FVector2D RowCell(RowSlot->GetSize().X / 3.f - Padding.Left - Padding.Right,
        RowSlot->GetSize().Y - Padding.Top - Padding.Bottom);
    TestTrue(TEXT("Actual visible slot is square after row spacing"),
        FMath::Abs(RowCell.X - RowCell.Y) <= 1.f);
    const FAnchors A = ArcSlot->GetAnchors();
    const float ArcWidth = (A.Maximum.X - A.Minimum.X) * RowCell.X;
    const float ArcHeight = (A.Maximum.Y - A.Minimum.Y) * RowCell.Y;
    // The source's visible circular ink is slightly narrower than its crop.
    TestTrue(TEXT("Arc display box compensates for source ink and remains nearly round"),
        FMath::Abs(ArcWidth / ArcHeight - 1.06f) < .02f);
    const auto* TopSlot = CastChecked<UCanvasPanelSlot>(Top->Slot);
    const auto* BottomSlot = CastChecked<UCanvasPanelSlot>(Bottom->Slot);
    const float TopWidth = (TopSlot->GetAnchors().Maximum.X - TopSlot->GetAnchors().Minimum.X) * RowCell.X;
    const float BottomWidth = (BottomSlot->GetAnchors().Maximum.X - BottomSlot->GetAnchors().Minimum.X) * RowCell.X;
    TestTrue(TEXT("Top rule extends only a little beyond circular crop"), TopWidth / ArcWidth >= 1.f && TopWidth / ArcWidth <= 1.12f);
    TestTrue(TEXT("Bottom rule mirrors top rule width"), FMath::Abs(BottomWidth - TopWidth) < 1.f);
    TestTrue(TEXT("Arc uses a source crop, not the whole tall texture"), FBox2f(Arc->GetBrush().GetUVRegion()).bIsValid);
    TestTrue(TEXT("Top rule preserves source detail"), FBox2f(Top->GetBrush().GetUVRegion()).bIsValid);
    TestTrue(TEXT("Bottom rule preserves source detail"), FBox2f(Bottom->GetBrush().GetUVRegion()).bIsValid);
    TestTrue(TEXT("Printed marks cannot block clicking"), Arc->GetVisibility() == ESlateVisibility::HitTestInvisible
        && Top->GetVisibility() == ESlateVisibility::HitTestInvisible
        && Bottom->GetVisibility() == ESlateVisibility::HitTestInvisible
        && Divider->GetVisibility() != ESlateVisibility::Visible);
    TestTrue(TEXT("Column divider remains legible at idle"), Divider->GetBrushColor().A >= .4f);
    Slot->SetSlotIndex(0);
    TestTrue(TEXT("First column ends with a divider"), Divider->GetVisibility() == ESlateVisibility::HitTestInvisible);
    Slot->SetSlotIndex(1);
    TestTrue(TEXT("Second column ends with a divider"), Divider->GetVisibility() == ESlateVisibility::HitTestInvisible);
    Slot->SetSlotIndex(2);
    TestTrue(TEXT("Last column keeps the requested outer edge"), Divider->GetVisibility() == ESlateVisibility::HitTestInvisible);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotDesignerPreviewTest,
    "Dispatch.Widget.PreparationSlot.DesignerPreview",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotDesignerPreviewTest::RunTest(const FString&)
{
    UClass* Class = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!TestNotNull(TEXT("Preparation slot class"), Class)) return false;
    const auto* Default = Class->GetDefaultObject<UUserWidget>();
    if (!TestNotNull(TEXT("Preparation slot designer defaults"), Default)) return false;
    TestEqual(TEXT("Standalone designer uses actual slot proportions"),
        Default->DesignSizeMode, EDesignPreviewSizeMode::Custom);
    TestTrue(TEXT("Designer canvas matches one cell of the three-slot row"),
        Default->DesignTimeSize.Equals(FVector2D(217.f, 217.f), .1f));
    return true;
}

namespace
{
TArray<FColor> RenderSlotEvidence(UUserWidget* Widget, const FString& Name)
{
    // Real Slate/GPU rendering, opt-in because NullRHI cannot produce pixel evidence.
    FAssetCompilingManager::Get().FinishAllCompilation();
    auto* Button = Cast<UButton>(Widget->GetWidgetFromName(TEXT("Button_PreparationSlot")));
    if (Button)
    {
        for (const FSlateBrush* Brush : {&Button->GetStyle().Normal, &Button->GetStyle().Hovered})
            if (auto* Texture = Cast<UTexture2D>(Brush->GetResourceObject()))
            {
                Texture->SetForceMipLevelsToBeResident(30.f);
                Texture->WaitForStreaming();
            }
    }
    FlushRenderingCommands();
    FSlateColorBrush Paper(FLinearColor(0.65f, 0.48f, 0.28f, 1.f));
    auto Surface = SNew(SBorder).BorderImage(&Paper).Padding(0.f)[Widget->TakeWidget()];
    FWidgetRenderer Renderer(true);
    auto* Target = Renderer.DrawWidget(Surface, FVector2D(256.f, 256.f));
    TArray<FColor> Pixels;
    if (Target)
    {
        FlushRenderingCommands();
        Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
        if (Pixels.Num() == 256 * 256)
        {
            TArray64<uint8> PNG;
            FImageUtils::PNGCompressImageArray(256, 256, Pixels, PNG);
            FString Tag;
            FParse::Value(FCommandLine::Get(), TEXT("PreparationSlotEvidenceTag="), Tag);
            const FString Folder = FPaths::ProjectSavedDir() / TEXT("Automation/PreparationSlotVisual") / Tag;
            IFileManager::Get().MakeDirectory(*Folder, true);
            FFileHelper::SaveArrayToFile(PNG, *(Folder / (Name + TEXT(".png"))));
        }
    }
    return Pixels;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotEmptyPreviewTest,
    "Dispatch.Widget.PreparationSlot.EmptyPreview",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotEmptyPreviewTest::RunTest(const FString& Parameters)
{
    UClass* SlotClass = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!TestNotNull(TEXT("Slot class loads"), SlotClass)) return false;
    for (bool bDesigner : {false, true})
    {
        auto* Widget = NewObject<UUserWidget>(GetTransientPackage(), SlotClass);
        Widget->SetDesignerFlags(bDesigner ? EWidgetDesignFlags::Designing : EWidgetDesignFlags::None);
        if (!TestTrue(TEXT("Slot instance initializes"), Widget->Initialize())) return false;
        auto* Item = Cast<UImage>(Widget->GetWidgetFromName(TEXT("Image_Item")));
        auto* Interior = Cast<UBorder>(Widget->GetWidgetFromName(TEXT("Border_Interior")));
        auto* Button = Cast<UButton>(Widget->GetWidgetFromName(TEXT("Button_PreparationSlot")));
        if (!Item || !Interior || !Button) return false;
        // Keep the Slate tree alive and evaluate bound design-time visibility.
        const TSharedRef<SWidget> SlateRoot = Widget->TakeWidget();
        SlateRoot->SlatePrepass(1.f);
        AddInfo(FString::Printf(TEXT("%s item: visibility=%d designerHidden=%d drawAs=%d slateVisible=%d"),
            bDesigner ? TEXT("Designer") : TEXT("Runtime"), int32(Item->GetVisibility()),
            Item->bHiddenInDesigner, int32(Item->GetBrush().DrawAs), Item->GetCachedWidget()->GetVisibility().IsVisible()));
        TestFalse(bDesigner ? TEXT("Designer empty slot does not show unassigned image")
            : TEXT("Runtime empty slot does not show unassigned image"), Item->GetCachedWidget()->GetVisibility().IsVisible());
        // The tint must paint before the button's ink-frame brush, never over it.
        auto* Layers = Cast<UCanvasPanel>(Button->GetParent());
        auto* InteriorSlot = Cast<UCanvasPanelSlot>(Interior->Slot);
        auto* FrameSlot = Cast<UCanvasPanelSlot>(Button->Slot);
        TestTrue(TEXT("Interior paints below frame, outside button content"),
            Layers && Interior->GetParent() == Layers && InteriorSlot && FrameSlot
            && InteriorSlot->GetZOrder() < FrameSlot->GetZOrder());
        if (InteriorSlot)
            TestTrue(TEXT("Interior remains inset when resized"),
                InteriorSlot->GetAnchors().Minimum.X >= 0.1f && InteriorSlot->GetAnchors().Minimum.Y >= 0.1f
                && InteriorSlot->GetAnchors().Maximum.X <= 0.9f && InteriorSlot->GetAnchors().Maximum.Y <= 0.9f);
        if (FParse::Param(FCommandLine::Get(), TEXT("PreparationSlotRenderEvidence")))
        {
            const FString Mode = bDesigner ? TEXT("Designer") : TEXT("Runtime");
            const auto Pixels = RenderSlotEvidence(Widget, Mode);
            TestEqual(TEXT("GPU produced preview pixels"), Pixels.Num(), 256 * 256);
            int32 WhitePixels = 0;
            for (const FColor& Pixel : Pixels)
                if (Pixel.R > 245 && Pixel.G > 245 && Pixel.B > 245) ++WhitePixels;
            TestEqual(*(Mode + TEXT(" empty preview has no white placeholder pixels")), WhitePixels, 0);
            if (!bDesigner)
            {
                auto* SlotWidget = CastChecked<UPreparationSlotWidgetBase>(Widget);
                Button->OnHovered.Broadcast();
                SlotWidget->NativeTick(FGeometry(), .2f);
                RenderSlotEvidence(Widget, TEXT("Hover"));
                Button->OnPressed.Broadcast();
                SlotWidget->NativeTick(FGeometry(), .1f);
                RenderSlotEvidence(Widget, TEXT("Pressed"));
                Button->OnReleased.Broadcast();
                Button->OnUnhovered.Broadcast();
                SlotWidget->NativeTick(FGeometry(), .3f);
                SlotWidget->SetSlotSelected(true);
                RenderSlotEvidence(Widget, TEXT("Selected"));
                FCommissionPreparationViewData Data;
                Data.DisplayName = FText::FromString(TEXT("旧地图碎片"));
                Data.Icon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_MapFragment.T_Preview_MapFragment"));
                SlotWidget->SetPreviewPreparation(&Data);
                TestTrue(TEXT("Filled card becomes visible"), Widget->GetWidgetFromName(TEXT("Image_ItemCard"))->IsVisible());
                TestTrue(TEXT("Item brush uses supplied icon"), Item->GetBrush().GetResourceObject() == Data.Icon);
                RenderSlotEvidence(Widget, TEXT("Filled"));
                SlotWidget->SetPreviewPreparation(nullptr);
                TestFalse(TEXT("Clearing hides physical card"), Widget->GetWidgetFromName(TEXT("Image_ItemCard"))->IsVisible());
                TestNull(TEXT("Clearing drops old icon"), Item->GetBrush().GetResourceObject());
            }
        }
        Widget->ReleaseSlateResources(true);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotFilledCardLayerMotionTest,
    "Dispatch.Widget.PreparationSlot.FilledCardLayerMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotFilledCardLayerMotionTest::RunTest(const FString&)
{
    UClass* Class = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!TestNotNull(TEXT("Filled slot class"), Class)) return false;
    auto* Slot = NewObject<UPreparationSlotWidgetBase>(GetTransientPackage(), Class);
    if (!TestTrue(TEXT("Filled slot initializes"), Slot->Initialize())) return false;
    const TSharedRef<SWidget> SlateRoot = Slot->TakeWidget();
    auto* Button = Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot")));
    auto* Paper = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_ItemCard")));
    auto* IconFit = Slot->GetWidgetFromName(TEXT("Scale_ItemFit"));
    auto* Icon = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_Item")));
    auto* Name = Cast<UTextBlock>(Slot->GetWidgetFromName(TEXT("Text_ItemName")));
    if (!TestNotNull(TEXT("Filled card button"), Button)
        || !TestNotNull(TEXT("Paper image"), Paper)
        || !TestNotNull(TEXT("Scaled icon container"), IconFit)
        || !TestNotNull(TEXT("Item icon"), Icon)
        || !TestNotNull(TEXT("Item name"), Name)) return false;

    FCommissionPreparationViewData Item;
    Item.DisplayName = FText::FromString(TEXT("旧地图碎片"));
    Item.Icon = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_MapFragment.T_Preview_MapFragment"));
    if (!TestNotNull(TEXT("Real item preview texture"), Item.Icon.Get())) return false;
    Slot->SetPreviewPreparation(&Item);
    Button->OnHovered.Broadcast();
    Slot->NativeTick(FGeometry(), .3f);
    Button->OnPressed.Broadcast();
    Slot->NativeTick(FGeometry(), .1f);
    const float PaperY = Paper->GetRenderTransform().Translation.Y;
    TestTrue(TEXT("Filled card responds to press"), PaperY > 0.f);
    TestTrue(TEXT("Icon container follows paper during press"),
        FMath::IsNearlyEqual(IconFit->GetRenderTransform().Translation.Y, PaperY, .01f));
    TestTrue(TEXT("Item name follows paper during press"),
        FMath::IsNearlyEqual(Name->GetRenderTransform().Translation.Y, PaperY, .01f));
    TestTrue(TEXT("Icon is not shifted again inside ScaleToFit"),
        FMath::IsNearlyZero(Icon->GetRenderTransform().Translation.Y, .01f));
    Slot->ReleaseSlateResources(true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotWidgetTest,
    "Dispatch.Widget.PreparationSlot.AuthoredComponent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotWidgetTest::RunTest(const FString& Parameters)
{
    const auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!TestNotNull(TEXT("Reusable preparation slot asset exists"), BP)) return false;
    if (!TestNotNull(TEXT("Widget tree exists"), BP->WidgetTree.Get())) return false;
    const auto* Button = Cast<UButton>(BP->WidgetTree->FindWidget(TEXT("Button_PreparationSlot")));
    TestNotNull(TEXT("Whole-slot button"), Button);
    const auto* ButtonContentSlot = Button ? Cast<UButtonSlot>(Button->GetContentSlot()) : nullptr;
    if (TestNotNull(TEXT("Button has a content slot"), ButtonContentSlot))
    {
        TestTrue(TEXT("Interior content fills button horizontally"), ButtonContentSlot->GetHorizontalAlignment() == HAlign_Fill);
        TestTrue(TEXT("Interior content fills button vertically"), ButtonContentSlot->GetVerticalAlignment() == VAlign_Fill);
    }
    const auto* Interior = Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_Interior")));
    if (TestNotNull(TEXT("Separate tinted interior"), Interior))
        TestEqual(TEXT("Printed slot has no opaque rectangle"), Interior->GetBrushColor().A, 0.f);
    TestNotNull(TEXT("Replaceable item image"), Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Item"))));
    for (const TCHAR* Name : {TEXT("Text_SlotNumber"), TEXT("Text_EmptyLabel"), TEXT("Text_ItemName")})
        TestNotNull(Name, Cast<UTextBlock>(BP->WidgetTree->FindWidget(Name)));
    TestNotNull(TEXT("Plus is an independent graphic"), Cast<UOverlay>(BP->WidgetTree->FindWidget(TEXT("Overlay_Add"))));
    TestNotNull(TEXT("Horizontal plus stroke"), Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_AddHorizontal"))));
    TestNotNull(TEXT("Vertical plus stroke"), Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_AddVertical"))));
    TestNull(TEXT("Font glyph plus is removed"), BP->WidgetTree->FindWidget(TEXT("Text_Add")));
    const auto* Shell = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    const auto* ExistingBodyText = Shell && Shell->WidgetTree
        ? Cast<UTextBlock>(Shell->WidgetTree->FindWidget(TEXT("Text_SpecialRequirements"))) : nullptr;
    const auto* EmptyLabel = Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("Text_EmptyLabel")));
    if (TestNotNull(TEXT("Dossier body font source"), ExistingBodyText)
        && TestNotNull(TEXT("Preparation empty label"), EmptyLabel))
    {
        TestTrue(TEXT("Empty label reuses dossier Chinese font"),
            EmptyLabel->GetFont().FontObject == ExistingBodyText->GetFont().FontObject);
        TestTrue(TEXT("Empty label has dark ink contrast"),
            EmptyLabel->GetColorAndOpacity().GetSpecifiedColor().R <= 0.20f);
    }
    if (Button)
    {
        TestTrue(TEXT("Hit target has no baked frame"), Button->GetStyle().Normal.DrawAs == ESlateBrushDrawType::NoDrawType);
        TestNotNull(TEXT("Independent printed ink"), BP->WidgetTree->FindWidget(TEXT("Image_Registration")));
        TestTrue(TEXT("Button accepts keyboard focus"), Button->GetIsFocusable());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotInputPathTest,
    "Dispatch.Widget.PreparationSlot.InputPath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotInputPathTest::RunTest(const FString& Parameters)
{
    UClass* DispatchClass = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation.WBP_DispatchPage_Preparation_C"));
    if (!TestNotNull(TEXT("Dossier class"), DispatchClass)) return false;
    auto* Dossier = NewObject<UUserWidget>(GetTransientPackage(), DispatchClass);
    if (!Dossier->Initialize()) return false;
    for (int32 Index = 1; Index <= 3; ++Index)
    {
        auto* Slot = Cast<UUserWidget>(Dossier->GetWidgetFromName(
            FName(*FString::Printf(TEXT("PreparationSlot_%d"), Index))));
        if (!TestNotNull(TEXT("Reusable slot instance"), Slot)) continue;
        UWidget* Current = Slot->GetWidgetFromName(TEXT("Button_PreparationSlot"));
        if (!TestNotNull(TEXT("Inner button"), Current)) continue;
        while (Current)
        {
            AddInfo(FString::Printf(TEXT("Slot%d InputPath %s visibility=%s enabled=%d"), Index,
                *Current->GetName(), *StaticEnum<ESlateVisibility>()->GetNameStringByValue(int64(Current->GetVisibility())),
                Current->GetIsEnabled()));
            TestTrue(*FString::Printf(TEXT("Slot%d ancestor %s permits input to button"), Index, *Current->GetName()),
                Current->GetIsEnabled() && Current->GetVisibility() != ESlateVisibility::HitTestInvisible
                && Current->GetVisibility() != ESlateVisibility::Hidden && Current->GetVisibility() != ESlateVisibility::Collapsed);
            UWidget* Parent = Current->GetParent();
            if (!Parent)
                if (const UWidgetTree* Tree = Cast<UWidgetTree>(Current->GetOuter()))
                    Parent = Cast<UUserWidget>(Tree->GetOuter());
            Current = Parent;
        }
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("PreparationSlotRenderEvidence")))
    {
        auto Window = SNew(SVirtualWindow).Size(FVector2D(1920.f, 1080.f));
        Window->SetContent(Dossier->TakeWidget());
        FHittestGrid Grid;
        FWidgetRenderer Renderer(true);
        auto* Target = FWidgetRenderer::CreateTargetFor(FVector2D(1920.f, 1080.f), TF_Bilinear, true);
        Renderer.DrawWindow(Target, Grid, Window, 1.f, FVector2D(1920.f, 1080.f), 0.f);
        FlushRenderingCommands();
        for (int32 Index = 1; Index <= 3; ++Index)
        {
            auto* Slot = Cast<UUserWidget>(Dossier->GetWidgetFromName(
                FName(*FString::Printf(TEXT("PreparationSlot_%d"), Index))));
            auto* Button = Slot ? Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
            if (!Button) continue;
            const auto& Geometry = Button->GetCachedGeometry();
            const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * 0.5f);
            const auto Path = Grid.GetBubblePath(Center, 0.f, false);
            bool bFoundButton = false;
            for (const auto& Entry : Path)
            {
                const auto Meta = Entry.Widget->GetMetaData<FReflectionMetaData>();
                AddInfo(FString::Printf(TEXT("Slot%d HitPath %s %s"), Index, *Entry.Widget->GetTypeAsString(),
                    Meta.IsValid() ? *Meta->Name.ToString() : TEXT("-")));
                bFoundButton |= Entry.Widget == Button->GetCachedWidget();
            }
            TestTrue(*FString::Printf(TEXT("Slot%d pointer center reaches its button"), Index), bFoundButton);
            if (bFoundButton)
            {
                const auto SlateButton = Button->GetCachedWidget();
                const FPointerEvent Move(0, Center, Center, TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState());
                const auto Normal = RenderSlotEvidence(Slot, FString::Printf(TEXT("Slot%d_Normal"), Index));
                SlateButton->OnMouseEnter(Geometry, Move);
                TestTrue(TEXT("Pointer enter activates hover"), Button->IsHovered());
                if (auto* Animated = Cast<UPreparationSlotWidgetBase>(Slot))
                {
                    Animated->NativeTick(Geometry, .075f);
                    const auto Mid = RenderSlotEvidence(Slot, FString::Printf(TEXT("Slot%d_HoverHalf"), Index));
                    TestTrue(TEXT("Halfway hover already changes pixels"), Normal != Mid);
                    Animated->NativeTick(Geometry, .075f);
                }
                const auto Hover = RenderSlotEvidence(Slot, FString::Printf(TEXT("Slot%d_Hover"), Index));
                TSet<FKey> DownKeys;
                DownKeys.Add(EKeys::LeftMouseButton);
                const FPointerEvent Down(0, Center, Center, DownKeys, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
                TestTrue(TEXT("Button handles pointer down"), SlateButton->OnMouseButtonDown(Geometry, Down).IsEventHandled());
                TestTrue(TEXT("Pointer down activates pressed state"), Button->IsPressed());
                if (auto* Animated = Cast<UPreparationSlotWidgetBase>(Slot)) Animated->NativeTick(Geometry, .07f);
                const auto Pressed = RenderSlotEvidence(Slot, FString::Printf(TEXT("Slot%d_Pressed"), Index));
                TestTrue(TEXT("Hover changes rendered appearance"), Normal.Num() > 0 && Normal != Hover);
                TestTrue(TEXT("Press changes rendered appearance"), Hover.Num() > 0 && Hover != Pressed);
                const FPointerEvent Up(0, Center, Center, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState());
                SlateButton->OnMouseButtonUp(Geometry, Up);
                SlateButton->OnMouseLeave(Move);
                TestFalse(TEXT("Pointer release clears pressed state"), Button->IsPressed());
                TestFalse(TEXT("Pointer leave clears hover state"), Button->IsHovered());
                // Restore dossier geometry after the isolated appearance captures.
                Renderer.DrawWindow(Target, Grid, Window, 1.f, FVector2D(1920.f, 1080.f), 0.f);
                FlushRenderingCommands();
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlotRowTest,
    "Dispatch.Widget.CommissionDispatch.PreparationSlotRow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlotRowTest::RunTest(const FString& Parameters)
{
    const auto* Dispatch = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation.WBP_DispatchPage_Preparation"));
    if (!TestNotNull(TEXT("Existing dispatch blueprint loads"), Dispatch)) return false;
    if (!TestNotNull(TEXT("Dispatch widget tree exists"), Dispatch->WidgetTree.Get())) return false;
    const auto* PlaceholderCanvas = Cast<UCanvasPanel>(Dispatch->WidgetTree->FindWidget(TEXT("Canvas_PreparationPlaceholders")));
    if (!TestNotNull(TEXT("Preparation canvas remains authored"), PlaceholderCanvas)) return false;
    const auto* Row = Cast<UHorizontalBox>(Dispatch->WidgetTree->FindWidget(TEXT("Box_PreparationSlots")));
    if (!TestNotNull(TEXT("Editable horizontal row exists"), Row)) return false;
    TestTrue(TEXT("Row stays inside preparation canvas"), Row->GetParent() == PlaceholderCanvas);
    const auto* CanvasSlot = Cast<UCanvasPanelSlot>(Row->Slot);
    if (TestNotNull(TEXT("Row has editable canvas geometry"), CanvasSlot))
    {
        TestTrue(TEXT("Row width is positive"), CanvasSlot->GetSize().X > 0.f);
        TestTrue(TEXT("Row height is positive"), CanvasSlot->GetSize().Y > 0.f);
    }
    TestEqual(TEXT("Exactly three visual slots"), Row->GetChildrenCount(), 3);
    UClass* SlotClass = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!TestNotNull(TEXT("Reusable slot class loads"), SlotClass)) return false;
    for (int32 I = 0; I < 3; ++I)
    {
        const UWidget* Child = Row->GetChildAt(I);
        TestTrue(*FString::Printf(TEXT("Slot %d uses reusable widget"), I + 1),
            Child && Child->GetClass()->IsChildOf(SlotClass));
    }
    auto* Runtime = NewObject<UUserWidget>(GetTransientPackage(), Dispatch->GeneratedClass);
    if (!TestTrue(TEXT("Dispatch instance initializes"), Runtime->Initialize())) return false;
    auto* RuntimeRow = Cast<UHorizontalBox>(Runtime->GetWidgetFromName(TEXT("Box_PreparationSlots")));
    if (!TestNotNull(TEXT("Horizontal row survives runtime instancing"), RuntimeRow)) return false;
    TestEqual(TEXT("Three reusable slots survive runtime instancing"), RuntimeRow->GetChildrenCount(), 3);
    for (int32 I = 0; I < RuntimeRow->GetChildrenCount(); ++I)
    {
        auto* SlotWidget = Cast<UUserWidget>(RuntimeRow->GetChildAt(I));
        TestNotNull(*FString::Printf(TEXT("Runtime slot %d remains a user widget"), I + 1), SlotWidget);
        if (SlotWidget)
            TestNotNull(*FString::Printf(TEXT("Runtime slot %d has an actual button"), I + 1),
                Cast<UButton>(SlotWidget->GetWidgetFromName(TEXT("Button_PreparationSlot"))));
    }
    return true;
}
#endif
