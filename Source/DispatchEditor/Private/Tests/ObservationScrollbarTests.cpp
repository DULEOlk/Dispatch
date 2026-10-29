#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/RelatedObservationRowBase.h"
#include "Widget/PreparationSelectionWidgetBase.h"
#include "Components/VerticalBox.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/Image.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "AssetCompilingManager.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Input/HittestGrid.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/WidgetPath.h"
#include "RenderingThread.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FObservationScrollbarTest,
    "Dispatch.Widget.CommissionDispatch.ObservationScrollbarInteraction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FObservationScrollbarTest::RunTest(const FString&)
{
    auto* Class=LoadClass<UCommissionDispatchUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if (!TestNotNull(TEXT("Dossier class"),Class)) return false;
    auto* Desk=NewObject<UCommissionDispatchUIBase>(GetTransientPackage(),Class); Desk->Initialize();
    Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);
    auto* Page=Desk->GetPage(ECommissionDispatchPageMode::InProgress);
    auto* PageClass=Cast<UWidgetBlueprintGeneratedClass>(Page->GetClass());
    TestTrue(TEXT("Saved observation page supports native runtime tick"),PageClass && PageClass->ClassRequiresNativeTick());
    auto* Scroll=Cast<UScrollBox>(Page->FindPageWidget(TEXT("Scroll_RelatedObservations")));
    auto* Entries=Cast<UVerticalBox>(Page->FindPageWidget(TEXT("Box_RelatedObservationEntries")));
    auto* Up=Cast<UButton>(Page->FindPageWidget(TEXT("Button_ObservationScrollUp")));
    auto* Down=Cast<UButton>(Page->FindPageWidget(TEXT("Button_ObservationScrollDown")));
    if (!TestNotNull(TEXT("Observation up arrow installed"),Up) || !TestNotNull(TEXT("Observation down arrow installed"),Down)
        || !Scroll || !Entries) return false;
    auto* RowClass=LoadClass<URelatedObservationRowBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_RelatedObservationRow.WBP_RelatedObservationRow_C"));
    if (!RowClass) return false;
    for (int32 I=0;I<6;++I)
    {
        auto* Row=NewObject<URelatedObservationRowBase>(GetTransientPackage(),RowClass); Row->Initialize();
        Entries->AddChildToVerticalBox(Row);
    }
    const auto Slate=Desk->TakeWidget(); const FVector2D Resolution(1920,1080);
    auto Window=SNew(SVirtualWindow).Size(Resolution); Window->SetContent(Slate);
    FHittestGrid Grid; FWidgetRenderer Renderer(true);
    auto* Target=FWidgetRenderer::CreateTargetFor(Resolution,TF_Bilinear,true);
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    ON_SCOPE_EXIT { FSlateApplication::Get().UnregisterVirtualWindow(Window); };
    auto Draw=[&]()
    {
        for(int32 I=0;I<3;++I)
        {
            // Worldless render fixtures do not schedule UUserWidget ticks automatically.
            Page->GetCachedWidget()->Tick(Page->GetCachedGeometry(),I*.016,.016f);
            Renderer.DrawWindow(Target,Grid,Window,1.f,Resolution,.016f);
        }
        FlushRenderingCommands();
    };
    Draw();
    TestTrue(TEXT("Rows exceed viewport"),Scroll->GetScrollOffsetOfEnd()>132.f);
    auto Click=[&](UButton* Button)
    {
        const auto G=Button->GetCachedGeometry(); const auto P=G.LocalToAbsolute(G.GetLocalSize()*.5f);
        auto Bubble=Grid.GetBubblePath(P,0.f,false); FWidgetPath Path(Bubble);
        bool bHit=false; for (const auto& Entry:Bubble) bHit|=Entry.Widget==Button->GetCachedWidget();
        TestTrue(TEXT("Actual arrow receives pointer"),bHit);
        const FPointerEvent Hover(0,P,P,TSet<FKey>(),EKeys::Invalid,0.f,FModifierKeysState());
        Button->GetCachedWidget()->OnMouseEnter(G,Hover);
        const FPointerEvent Press(0,P,P,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0.f,FModifierKeysState());
        const FPointerEvent Release(0,P,P,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState());
        FSlateApplication::Get().RoutePointerDownEvent(Path,Press);
        FSlateApplication::Get().RoutePointerUpEvent(Path,Release);
        Button->GetCachedWidget()->OnMouseLeave(Hover); Draw();
    };
    Click(Down); TestTrue(TEXT("Down arrow scrolls actual list"),Scroll->GetScrollOffset()>100.f);
    Click(Up); TestTrue(TEXT("Up arrow returns to start"),Scroll->GetScrollOffset()<1.f);
    const auto SG=Scroll->GetCachedGeometry(); const auto Center=SG.LocalToAbsolute(SG.GetLocalSize()*.5f);
    const FPointerEvent Wheel(0,Center,Center,TSet<FKey>(),EKeys::Invalid,-1.f,FModifierKeysState());
    TestTrue(TEXT("Native wheel handled"),Scroll->GetCachedWidget()->OnMouseWheel(SG,Wheel).IsEventHandled()); Draw();
    TestTrue(TEXT("Native wheel moves list"),Scroll->GetScrollOffset()>0.f);
    Scroll->SetScrollOffset(0.f); Draw();
    TSharedPtr<SWidget> Bar;
    TFunction<void(TSharedRef<SWidget>)> Find=[&](TSharedRef<SWidget> Widget)
    {
        if (Widget->GetType()==FName(TEXT("SScrollBar"))) { Bar=Widget; return; }
        auto* Children=Widget->GetChildren(); for (int32 I=0;Children && I<Children->Num() && !Bar;++I) Find(Children->GetChildAt(I));
    };
    Find(Scroll->GetCachedWidget().ToSharedRef());
    if (!TestTrue(TEXT("Uses native draggable scrollbar"),Bar.IsValid())) return false;
    const auto BG=Bar->GetCachedGeometry();
    TestTrue(TEXT("Invisible slot brushes do not widen the 12px rail"),BG.GetLocalSize().X>4.f && BG.GetLocalSize().X<=14.f);
    const auto ArrowCenter=Up->GetCachedGeometry().LocalToAbsolute(Up->GetCachedGeometry().GetLocalSize()*.5f);
    const auto RailCenter=BG.LocalToAbsolute(BG.GetLocalSize()*.5f);
    TestTrue(TEXT("Arrow and rail share the same centerline"),FMath::Abs(ArrowCenter.X-RailCenter.X)<1.5f);
    const auto Start=BG.LocalToAbsolute(FVector2D(BG.GetLocalSize().X*.5f,8.f));
    auto Bubble=Grid.GetBubblePath(Start,0.f,false); FWidgetPath Path(Bubble);
    const FPointerEvent Press(0,Start,Start,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0.f,FModifierKeysState());
    FSlateApplication::Get().RoutePointerDownEvent(Path,Press);
    TestTrue(TEXT("Native scrollbar captures drag"),Bar->HasMouseCapture());
    const auto End=BG.LocalToAbsolute(FVector2D(BG.GetLocalSize().X*.5f,BG.GetLocalSize().Y*.75f));
    const FPointerEvent Move(0,End,Start,TSet<FKey>{EKeys::LeftMouseButton},EKeys::Invalid,0.f,FModifierKeysState());
    Bar->OnMouseMove(BG,Move); Draw();
    TestTrue(TEXT("Dragging thumb advances list"),Scroll->GetScrollOffset()>132.f);
    const FPointerEvent Release(0,End,End,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState());
    FSlateApplication::Get().RoutePointerUpEvent(Path,Release);
    Scroll->SetScrollOffset(Scroll->GetScrollOffsetOfEnd()); Draw();
    Click(Down); TestTrue(TEXT("Down arrow clamps at end"),Scroll->GetScrollOffset()<=Scroll->GetScrollOffsetOfEnd()+1.f);
    Entries->ClearChildren(); Scroll->SetScrollOffset(0.f); Draw();
    TestTrue(TEXT("Empty list remains at zero"),FMath::IsNearlyZero(Scroll->GetScrollOffset()));
    auto CheckChrome=[&](bool bExpected)
    {
        UE_LOG(LogTemp,Display,TEXT("ObservationVisibility: expected=%d end=%.2f offset=%.2f view=%.3f up=%d rail=%d captured=%d always=%d"),
            bExpected,Scroll->GetScrollOffsetOfEnd(),Scroll->GetScrollOffset(),Scroll->GetViewFraction(),Up->IsVisible(),
            Bar->GetVisibility().IsVisible(),Bar->HasMouseCapture(),Scroll->IsAlwaysShowScrollbar());
        TestEqual(TEXT("Observation up arrow follows actual overflow"),Up->IsVisible(),bExpected);
        TestEqual(TEXT("Observation down arrow follows actual overflow"),Down->IsVisible(),bExpected);
        TestEqual(TEXT("Native observation rail follows actual overflow"),Bar->GetVisibility().IsVisible(),bExpected);
    };
    CheckChrome(false);
    for (int32 I=0;I<3;++I)
    {
        auto* Row=NewObject<URelatedObservationRowBase>(GetTransientPackage(),RowClass); Row->Initialize();
        Row->bShowDivider=I<2;
        Entries->AddChildToVerticalBox(Row);
    }
    Draw(); TestTrue(TEXT("Three short observations fit"),Scroll->GetScrollOffsetOfEnd()<.5f); CheckChrome(false);
    auto* ScrollSlot=Cast<UCanvasPanelSlot>(Scroll->Slot);
    if (!ScrollSlot) return false;
    const auto OriginalSize=ScrollSlot->GetSize();
    ScrollSlot->SetSize(FVector2D(OriginalSize.X,160.f));
    Draw(); TestTrue(TEXT("Reduced region overflows"),Scroll->GetScrollOffsetOfEnd()>1.f); CheckChrome(true);
    ScrollSlot->SetSize(OriginalSize); Draw(); CheckChrome(false);
    auto* LongRow=Cast<URelatedObservationRowBase>(Entries->GetChildAt(0));
    LongRow->BodyText=FText::FromString(FString::ChrN(240,TCHAR(0x8BDD)));
    LongRow->SynchronizeProperties(); Draw();
    TestTrue(TEXT("Three observations with long text overflow"),Scroll->GetScrollOffsetOfEnd()>1.f); CheckChrome(true);
    for (const TCHAR* Name:{TEXT("Up"),TEXT("Down"),TEXT("Track"),TEXT("Thumb")})
    {
        auto* Texture=LoadObject<UTexture2D>(nullptr,*(FString(TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/T_PreparationScroll"))+Name+TEXT("_v2")));
        FAssetCompilingManager::Get().FinishAllCompilation();
        TestTrue(TEXT("Shared art has filtered mip chain"),Texture && Texture->GetNumMips()>1 && Texture->Filter==TF_Trilinear);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationScrollbarVisibilityTest,
    "Dispatch.Widget.CommissionDispatch.PreparationScrollbarVisibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationScrollbarVisibilityTest::RunTest(const FString&)
{
    auto* Class=LoadClass<UPreparationSelectionWidgetBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection_C"));
    if (!TestNotNull(TEXT("Original delivery sheet class"),Class)) return false;
    auto* Page=NewObject<UPreparationSelectionWidgetBase>(GetTransientPackage(),Class); Page->Initialize();
    auto* Scroll=Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations")));
    auto* Track=Page->GetWidgetFromName(TEXT("Image_PreparationScrollTrack"));
    auto* Thumb=Page->GetWidgetFromName(TEXT("Image_PreparationScrollThumb"));
    auto* Up=Page->GetWidgetFromName(TEXT("Button_PreparationScrollUp"));
    auto* Down=Page->GetWidgetFromName(TEXT("Button_PreparationScrollDown"));
    if (!Scroll || !Track || !Thumb || !Up || !Down) return false;
    auto Window=SNew(SVirtualWindow).Size(FVector2D(640,900)); Window->SetContent(Page->TakeWidget());
    FHittestGrid Grid; FWidgetRenderer Renderer(true);
    auto* Target=FWidgetRenderer::CreateTargetFor(FVector2D(640,900),TF_Bilinear,true);
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    ON_SCOPE_EXIT { FSlateApplication::Get().UnregisterVirtualWindow(Window); };
    auto Draw=[&]()
    {
        for(int32 I=0;I<3;++I)
        {
            Renderer.DrawWindow(Target,Grid,Window,1.f,FVector2D(640,900),.016f);
            Page->UpdateScrollThumb();
        }
        FlushRenderingCommands();
    };
    auto CheckChrome=[&](bool bExpected)
    {
        for (auto* Widget:{Track,Thumb,Up,Down})
            TestEqual(FString::Printf(TEXT("Delivery %s follows actual overflow"),*Widget->GetName()),Widget->IsVisible(),bExpected);
    };
    Scroll->ClearChildren(); Draw(); CheckChrome(false);
    for(int32 I=0;I<2;++I)
    {
        auto* Row=NewObject<USizeBox>(Page); Row->SetHeightOverride(80.f); Scroll->AddChild(Row);
    }
    Draw(); TestTrue(TEXT("Short delivery list fits"),Scroll->GetScrollOffsetOfEnd()<.5f); CheckChrome(false);
    const auto TrackGeometry=Track->GetCachedGeometry();
    const auto Position=TrackGeometry.LocalToAbsolute(TrackGeometry.GetLocalSize()*.5f);
    const FPointerEvent Press(0,Position,Position,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0.f,FModifierKeysState());
    TestFalse(TEXT("Hidden delivery track does not capture clicks"),Page->GetCachedWidget()->OnMouseButtonDown(Page->GetCachedGeometry(),Press).IsEventHandled());
    for(int32 I=0;I<8;++I)
    {
        auto* Row=NewObject<USizeBox>(Page); Row->SetHeightOverride(80.f); Scroll->AddChild(Row);
    }
    Draw(); TestTrue(TEXT("Long delivery list overflows"),Scroll->GetScrollOffsetOfEnd()>100.f); CheckChrome(true);
    Scroll->SetScrollOffset(100.f); Draw(); TestTrue(TEXT("Delivery still scrolls"),Scroll->GetScrollOffset()>50.f);
    const auto VisibleTrackGeometry=Track->GetCachedGeometry();
    const auto DragPosition=VisibleTrackGeometry.LocalToAbsolute(VisibleTrackGeometry.GetLocalSize()*.5f);
    const FPointerEvent DragPress(0,DragPosition,DragPosition,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0.f,FModifierKeysState());
    TestTrue(TEXT("Visible delivery track begins drag"),Page->GetCachedWidget()->OnMouseButtonDown(Page->GetCachedGeometry(),DragPress).IsEventHandled());
    Scroll->ClearChildren(); Scroll->SetScrollOffset(0.f); Draw(); CheckChrome(false);
    const FPointerEvent DragRelease(0,DragPosition,DragPosition,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState());
    TestTrue(TEXT("Shrinking list during drag still releases mouse"),Page->GetCachedWidget()->OnMouseButtonUp(Page->GetCachedGeometry(),DragRelease).IsEventHandled());
    return true;
}
#endif
