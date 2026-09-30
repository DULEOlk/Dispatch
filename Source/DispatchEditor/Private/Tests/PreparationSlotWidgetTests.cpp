#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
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
    const FLinearColor RestInk = Label->GetColorAndOpacity().GetSpecifiedColor();
    const FLinearColor RestFill = Interior->GetBrushColor();
    TestEqual(TEXT("Rest has no red overlay"), Frame->GetRenderOpacity(), 0.f);
    Button->OnHovered.Broadcast();
    TestEqual(TEXT("Enter does not snap to hover"), Frame->GetRenderOpacity(), 0.f);
    Slot->NativeTick(FGeometry(), .075f);
    const float Mid = Frame->GetRenderOpacity();
    TestTrue(TEXT("Halfway hover is a visible intermediate frame"), Mid > 0.f && Mid < .8f);
    TestTrue(TEXT("Fill participates in transition"), Interior->GetBrushColor() != RestFill);
    TestTrue(TEXT("Label gains ink contrast"), Label->GetColorAndOpacity().GetSpecifiedColor().R < RestInk.R);
    Button->OnUnhovered.Broadcast();
    TestEqual(TEXT("Reversal preserves current appearance"), Frame->GetRenderOpacity(), Mid);
    Slot->NativeTick(FGeometry(), .025f);
    TestTrue(TEXT("Quick leave fades from current state"), Frame->GetRenderOpacity() < Mid && Frame->GetRenderOpacity() > 0.f);
    Slot->NativeTick(FGeometry(), .2f);
    TestEqual(TEXT("Leave settles at rest"), Frame->GetRenderOpacity(), 0.f);
    Button->OnHovered.Broadcast();
    Slot->NativeTick(FGeometry(), .15f);
    const auto HoverColor = Button->GetBackgroundColor();
    Button->OnPressed.Broadcast();
    TestEqual(TEXT("Press does not snap"), Button->GetBackgroundColor(), HoverColor);
    Slot->NativeTick(FGeometry(), .04f);
    TestTrue(TEXT("Press begins darkening"), Button->GetBackgroundColor().R < HoverColor.R);
    Button->OnReleased.Broadcast();
    Button->OnUnhovered.Broadcast();
    Slot->NativeTick(FGeometry(), .3f);
    TestEqual(TEXT("Release restores frame tint"), Button->GetBackgroundColor(), HoverColor);
    TestTrue(TEXT("No scale animation"), Slot->GetRenderTransform().Scale == FVector2D(1.f, 1.f));
    Slot->NativeDestruct();
    Slot->NativeConstruct();
    TestEqual(TEXT("Reopen starts idle"), Frame->GetRenderOpacity(), 0.f);
    Slot->ReleaseSlateResources(true);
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
        }
        Widget->ReleaseSlateResources(true);
    }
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
        TestTrue(TEXT("Tint is visibly opaque"), Interior->GetBrushColor().A >= 0.45f);
    TestNotNull(TEXT("Replaceable item image"), Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Item"))));
    for (const TCHAR* Name : {TEXT("Text_SlotNumber"), TEXT("Text_EmptyLabel"), TEXT("Text_ItemName")})
        TestNotNull(Name, Cast<UTextBlock>(BP->WidgetTree->FindWidget(Name)));
    TestNotNull(TEXT("Plus is an independent graphic"), Cast<UOverlay>(BP->WidgetTree->FindWidget(TEXT("Overlay_Add"))));
    TestNotNull(TEXT("Horizontal plus stroke"), Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_AddHorizontal"))));
    TestNotNull(TEXT("Vertical plus stroke"), Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_AddVertical"))));
    TestNull(TEXT("Font glyph plus is removed"), BP->WidgetTree->FindWidget(TEXT("Text_Add")));
    const auto* Dispatch = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    const auto* ExistingBodyText = Dispatch && Dispatch->WidgetTree
        ? Cast<UTextBlock>(Dispatch->WidgetTree->FindWidget(TEXT("Text_SpecialRequirements"))) : nullptr;
    const auto* EmptyLabel = Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("Text_EmptyLabel")));
    if (TestNotNull(TEXT("Dossier body font source"), ExistingBodyText)
        && TestNotNull(TEXT("Preparation empty label"), EmptyLabel))
    {
        TestTrue(TEXT("Empty label reuses dossier Chinese font"),
            EmptyLabel->GetFont().FontObject == ExistingBodyText->GetFont().FontObject);
        TestTrue(TEXT("Empty label has dark ink contrast"),
            EmptyLabel->GetColorAndOpacity().GetSpecifiedColor().R <= 0.11f);
    }
    if (Button)
    {
        TestNotNull(TEXT("Normal ink texture"), Cast<UTexture2D>(Button->GetStyle().Normal.GetResourceObject()));
        TestNotNull(TEXT("Hover ink texture"), Cast<UTexture2D>(Button->GetStyle().Hovered.GetResourceObject()));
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
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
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
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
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
