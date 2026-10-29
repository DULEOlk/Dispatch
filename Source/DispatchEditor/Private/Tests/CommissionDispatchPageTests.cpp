#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetTree.h"
#include "Components/WidgetSwitcher.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Widgets/SWidget.h"
#include "WidgetBlueprint.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Input/HittestGrid.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "AssetCompilingManager.h"
#include "Framework/Application/SlateApplication.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDispatchPageAssetsTest,
    "Dispatch.Widget.CommissionDispatch.PageAssets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDispatchPageAssetsTest::RunTest(const FString&)
{
    auto* Class = LoadClass<UCommissionDispatchUIBase>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    auto* Desk = Class ? NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class) : nullptr;
    if (!TestNotNull(TEXT("Dossier"), Desk)) return false;
    Desk->Initialize();
    auto* Switcher = Cast<UWidgetSwitcher>(Desk->GetWidgetFromName(TEXT("Switcher_DispatchPages")));
    if (!TestNotNull(TEXT("Three editable right pages"), Switcher)) return false;
    TestEqual(TEXT("Exactly three modes"), Switcher->GetChildrenCount(), 3);
    TestEqual(TEXT("Default preparation"), Switcher->GetActiveWidgetIndex(), 0);
    for (const TCHAR* Name : {TEXT("Preparation"), TEXT("InProgress"), TEXT("Completed")})
    {
        const FString Path = FString(TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_")) + Name;
        TestNotNull(TEXT("Independent editable page class"), LoadClass<UUserWidget>(nullptr, *(Path + TEXT(".WBP_DispatchPage_") + Name + TEXT("_C"))));
    }
    TestNotNull(TEXT("Shared commission title stays on parent"), Desk->GetWidgetFromName(TEXT("Text_CommissionTitle")));
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Page = Desk->GetPage(static_cast<ECommissionDispatchPageMode>(I));
        if (!TestNotNull(TEXT("Typed page binding"), Page)) continue;
        TestEqual(TEXT("Ordered child matches mode"), Switcher->GetChildAt(I), static_cast<UWidget*>(Page));
        TestNotEqual(TEXT("Independent tree"), Page->WidgetTree.Get(), Desk->WidgetTree.Get());
        TestNotNull(TEXT("Editable page root"), Page->FindPageWidget(TEXT("Canvas_Root")));
        const FString Asset = FString(TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_"))
            + (I == 0 ? TEXT("Preparation") : I == 1 ? TEXT("InProgress") : TEXT("Completed"));
        auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *Asset);
        TestTrue(TEXT("Editable UMG blueprint"), BP && BP->ParentClass == UCommissionDispatchPageBase::StaticClass());
        if (BP && BP->GeneratedClass)
        {
            const auto* Default = BP->GeneratedClass->GetDefaultObject<UUserWidget>();
            TestTrue(TEXT("Standalone Designer uses right-page size"), Default->DesignTimeSize.Equals(FVector2D(740,960))
                && Default->DesignSizeMode == EDesignPreviewSizeMode::Custom);
        }
        if (I > 0)
        {
            TestNotNull(TEXT("NPC layout container"), Page->FindPageWidget(TEXT("Canvas_NPCInfo")));
            TestNotNull(TEXT("Content layout container"), Page->FindPageWidget(TEXT("Canvas_Content")));
            TestNotNull(TEXT("Action layout container"), Page->FindPageWidget(TEXT("Canvas_Actions")));
            // Content is artist-owned: adding the user's layout must not break structural regression.
        }
    }
    auto* SwitchSlot = CastChecked<UCanvasPanelSlot>(Switcher->Slot);
    TestTrue(TEXT("Right page origin preserved"), SwitchSlot->GetPosition().Equals(FVector2D(852,80)));
    TestTrue(TEXT("Right page editable area"), SwitchSlot->GetSize().Equals(FVector2D(740,960)));
    TestNull(TEXT("NPC content removed from shell"), Desk->GetWidgetFromName(TEXT("Text_NPCName")));
    TestNotNull(TEXT("NPC content belongs to preparation page"), Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Text_NPCName")));
    return true;
}

namespace
{
UCommissionDispatchUIBase* NewPageDesk()
{
    auto* Class = LoadClass<UCommissionDispatchUIBase>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    auto* Desk = Class ? NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class) : nullptr;
    if (Desk) Desk->Initialize();
    return Desk;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDispatchPageModesTest,
    "Dispatch.Widget.CommissionDispatch.PageModes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDispatchPageModesTest::RunTest(const FString&)
{
    auto* Desk = NewPageDesk();
    if (!TestNotNull(TEXT("Dossier"), Desk)) return false;
    const auto Slate = Desk->TakeWidget();
    auto* Title = CastChecked<UTextBlock>(Desk->GetWidgetFromName(TEXT("Text_CommissionTitle")));
    auto* Prep = Desk->GetPage(ECommissionDispatchPageMode::Preparation);
    if (!TestNotNull(TEXT("Editable preparation"), Prep)) return false;
    auto* NPC = CastChecked<UTextBlock>(Prep->FindPageWidget(TEXT("Text_NPCName")));
    const FString AuthoredNPC = NPC->GetText().ToString();
    auto* Switcher = CastChecked<UWidgetSwitcher>(Desk->GetWidgetFromName(TEXT("Switcher_DispatchPages")));
    const FVector2D Resolution(1920,1080);
    auto Window = SNew(SVirtualWindow).Size(Resolution); Window->SetContent(Slate);
    FHittestGrid Grid; FWidgetRenderer Renderer(true);
    auto* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
    FAssetCompilingManager::Get().FinishAllCompilation();
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    const FString Folder = FPaths::ProjectSavedDir() / TEXT("Automation/DispatchPages");
    IFileManager::Get().MakeDirectory(*Folder, true);
    for (int32 I = 0; I < 3; ++I)
    {
        const auto Mode = static_cast<ECommissionDispatchPageMode>(I);
        Desk->SetPageMode(Mode); Desk->SetPageMode(Mode);
        TestEqual(TEXT("Mode switches and is idempotent"), Desk->GetPageMode(), Mode);
        TestEqual(TEXT("Visible page follows requested mode"), Switcher->GetActiveWidgetIndex(), I);
        TestEqual(TEXT("No implicit data erases authored NPC text"), NPC->GetText().ToString(), AuthoredNPC);
        Renderer.DrawWindow(Target, Grid, Window, 1.f, Resolution, 0.f); FlushRenderingCommands();
        TArray<FColor> Pixels; Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
        const FString Screenshot = Folder / FString::Printf(TEXT("Page_%d.bmp"), I);
        TestTrue(TEXT("Actual page screenshot saved"), FFileHelper::CreateBitmap(*Screenshot, 1920,1080, Pixels.GetData()));
    }
    FSlateApplication::Get().UnregisterVirtualWindow(Window);
    Desk->SetPageMode(static_cast<ECommissionDispatchPageMode>(99));
    TestEqual(TEXT("Invalid mode ignored"), Desk->GetPageMode(), ECommissionDispatchPageMode::Completed);
    FCommissionDispatchPresentation Data; Data.CommissionTitle = FText::FromString(TEXT("Shared title"));
    Data.NPCName = FText::FromString(TEXT("Explicit NPC"));
    Desk->ApplyPresentation(Data);
    TestEqual(TEXT("Explicit data applied to prep NPC"), NPC->GetText().ToString(), Data.NPCName.ToString());
    for (const auto Mode : {ECommissionDispatchPageMode::Preparation, ECommissionDispatchPageMode::InProgress, ECommissionDispatchPageMode::Completed})
    {
        Desk->SetPageMode(Mode);
        TestEqual(TEXT("Shared title independent of page mode"), Title->GetText().ToString(), Data.CommissionTitle.ToString());
    }
    // Null optional NPC bindings are valid on author-owned empty layouts.
    auto* Empty = NewObject<UCommissionDispatchPageBase>(); Empty->ApplyNPCPresentation(Data);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDispatchPageLifecycleTest,
    "Dispatch.Widget.CommissionDispatch.PageLifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDispatchPageLifecycleTest::RunTest(const FString&)
{
    auto* Desk = NewPageDesk(); if (!Desk) return false;
    auto* Commission = NewObject<UCommissionDefinition>(); Commission->CommissionID = TEXT("PageTest"); Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>(); NPC->NPCID = TEXT("PageNPC");
    FCommissionPreparationViewData Item; Item.Preparation.Type = ECommissionPreparationType::Item; Item.Preparation.ContentID = TEXT("PageItem");
    Desk->InitializePreviewDraft(Commission, NPC, {Item});
    TSharedPtr<SWidget> Slate = Desk->TakeWidget();
    auto* Prep = Desk->GetPage(ECommissionDispatchPageMode::Preparation);
    if (!Prep) return false;
    auto* Slot = CastChecked<UPreparationSlotWidgetBase>(Prep->FindPageWidget(TEXT("PreparationSlot_1")));
    auto* SlotButton = CastChecked<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot")));
    int32 Confirmations = 0;
    Desk->OnCommissionDispatchPreviewConfirmedNative.AddLambda([&](const FCommissionDispatchPreviewResult&) { ++Confirmations; });
    Desk->SelectPreparationSlot(0); Desk->ChoosePreviewPreparation(0);
    for (int32 Cycle = 0; Cycle < 3; ++Cycle)
    {
        TestTrue(TEXT("Preparation navigation works after switching back"), Desk->OpenPreparationPageForSlot(1));
        Slate->Tick(FGeometry(), 0., .3f);
        for (const auto Mode : {ECommissionDispatchPageMode::InProgress, ECommissionDispatchPageMode::Completed})
        {
            Desk->SetPageMode(Mode);
            TestFalse(TEXT("Read-only mode closes delivery sheet"), Desk->IsPreparationPageOpen());
            TestEqual(TEXT("Read-only mode hides unrelated delivery sheet and tab"), Desk->GetPreparationPage()->GetVisibility(), ESlateVisibility::Collapsed);
            TestTrue(TEXT("Desk resets to dossier"), Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"))->GetRenderTransform().Translation.IsNearlyZero());
            TestFalse(TEXT("No hidden slot selection"), Desk->SelectPreparationSlot(2));
            TestFalse(TEXT("No hidden delivery page"), Desk->OpenPreparationPageForSlot(2));
            TestFalse(TEXT("No hidden item placement"), Desk->ChoosePreviewPreparation(0));
            TestFalse(TEXT("No hidden item removal"), Desk->ClearPreviewPreparation(0));
            TestFalse(TEXT("No hidden dispatch confirmation"), Desk->RequestPreviewDispatch());
            SlotButton->OnClicked.Broadcast();
            TestFalse(TEXT("Stale button cannot open delivery page"), Desk->IsPreparationPageOpen());
        }
        Desk->SetPageMode(ECommissionDispatchPageMode::Preparation);
        TestTrue(TEXT("Draft survives page switch"), Desk->GetPreviewDraftSlots()[0] == Item.Preparation);
    }
    TestEqual(TEXT("No dispatch side effect from switching"), Confirmations, 0);
    TestTrue(TEXT("One remove request listener after switches"), Slot->OnSlotRemoveRequestedNative.IsBoundToObject(Desk));
    // Rebuild Slate while retaining this widget object, as UMG editor previews do.
    Desk->SetPageMode(ECommissionDispatchPageMode::Completed);
    Slate.Reset(); Desk->ReleaseSlateResources(true); Slate = Desk->TakeWidget();
    auto* Switcher = CastChecked<UWidgetSwitcher>(Desk->GetWidgetFromName(TEXT("Switcher_DispatchPages")));
    TestEqual(TEXT("Rebuild preserves explicit page mode"), Switcher->GetActiveWidgetIndex(), 2);
    int32 Returns = 0; Desk->OnCommissionDispatchReturnRequestedNative.AddLambda([&]() { ++Returns; });
    Desk->RequestReturn(); Desk->RequestReturn();
    TestEqual(TEXT("Read-only empty page returns exactly once"), Returns, 1);
    auto* Confirmed = NewPageDesk();
    Confirmed->InitializePreviewDraft(Commission, NPC, {});
    const auto ConfirmedSlate = Confirmed->TakeWidget();
    TestTrue(TEXT("Preparation can confirm"), Confirmed->RequestPreviewDispatch());
    Confirmed->SetPageMode(ECommissionDispatchPageMode::Completed);
    int32 ConfirmedReturns = 0;
    Confirmed->OnCommissionDispatchReturnRequestedNative.AddLambda([&]() { ++ConfirmedReturns; });
    Confirmed->RequestReturn();
    TestEqual(TEXT("Read-only return remains available after a confirmed preparation"), ConfirmedReturns, 1);
    return true;
}
#endif
