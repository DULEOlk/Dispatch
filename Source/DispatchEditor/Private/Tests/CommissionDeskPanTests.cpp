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
    const auto Slate = Desk->TakeWidget();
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
            TestTrue(TEXT("Return button no longer uses a bright default surface"), ReturnButton->GetStyle().Normal.TintColor.GetSpecifiedColor().R <= .25f);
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
        if (TestNotNull(TEXT("User-supplied high-resolution folio texture"), Texture))
        {
            TestEqual(TEXT("Chosen folio texture is used"), Texture->GetPathName(),
                FString(TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD.T_PreparationSelection_FolioHD")));
            TestEqual(TEXT("Folio imported source size"), Texture->GetImportedSize(), FIntPoint(2100, 2996));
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
    auto* Return = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_Return")));
    if (TestNotNull(TEXT("Return control label"), Return))
        TestTrue(TEXT("Return direction is explicit"), Return->GetText().ToString().StartsWith(TEXT("←")));
    auto* ReturnSurface = Cast<UBorder>(Sheet->GetWidgetFromName(TEXT("Border_ReturnSurface")));
    if (TestNotNull(TEXT("Return control has a dark authored surface"), ReturnSurface))
        TestTrue(TEXT("Return surface contrasts with the paper"), ReturnSurface->GetBrushColor().R < .3f);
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
        auto* NPC = NewObject<UNPCDefinition>(); Desk->InitializePreviewDraft(Commission, NPC, {});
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
            Slate->Tick(FGeometry(),0.,.85f); Draw();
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
