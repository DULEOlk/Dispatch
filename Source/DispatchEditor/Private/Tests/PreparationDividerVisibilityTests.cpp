#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Input/HittestGrid.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "AssetCompilingManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationDividerVisibilityTest,
    "Dispatch.Widget.CommissionDispatch.ColumnDividerVisibility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationDividerVisibilityTest::RunTest(const FString&)
{
    auto* Class = LoadClass<UCommissionDispatchUIBase>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    auto* Desk = Class ? NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class) : nullptr;
    if (!TestNotNull(TEXT("Current authored dossier"), Desk)) return false;
    Desk->Initialize();
    const auto Slate = Desk->TakeWidget();
    auto* Page = Desk->GetPage(ECommissionDispatchPageMode::Preparation);
    if (!TestNotNull(TEXT("Preparation child"), Page)) return false;
    TArray<UBorder*> Dividers;
    auto* LeftEdge = Cast<UBorder>(Page->FindPageWidget(TEXT("Border_PreparationLeftEdge")));
    if (!TestNotNull(TEXT("Left outside edge uses same divider artwork"), LeftEdge)) return false;
    TestEqual(TEXT("Left outside edge cannot block slot interaction"), LeftEdge->GetVisibility(), ESlateVisibility::HitTestInvisible);
    Dividers.Add(LeftEdge);
    for (int32 I = 1; I <= 3; ++I)
    {
        auto* Slot = Cast<UPreparationSlotWidgetBase>(Page->FindPageWidget(FName(*FString::Printf(TEXT("PreparationSlot_%d"), I))));
        auto* Divider = Slot ? Cast<UBorder>(Slot->GetWidgetFromName(TEXT("Border_ColumnDivider"))) : nullptr;
        if (!TestNotNull(TEXT("Authored column divider"), Divider)) return false;
        TestEqual(TEXT("Each column ends with a separator including right outside edge"), Divider->GetVisibility(),
            ESlateVisibility::HitTestInvisible);
        Dividers.Add(Divider);
    }
    const FVector2D Resolution(1920,1080);
    auto Window = SNew(SVirtualWindow).Size(Resolution); Window->SetContent(Slate);
    FHittestGrid Grid; FWidgetRenderer Renderer(true);
    auto* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
    FAssetCompilingManager::Get().FinishAllCompilation();
    auto Draw = [&]()
    {
        Renderer.DrawWindow(Target, Grid, Window, 1.f, Resolution, 0.f); FlushRenderingCommands();
        TArray<FColor> Pixels; Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels); return Pixels;
    };
    const auto Shown = Draw();
    TArray<FSlateRect> Rects;
    for (auto* Divider : Dividers)
    {
        const auto Geometry = Divider->GetCachedGeometry();
        Rects.Add(Geometry.GetLayoutBoundingRect());
        UE_LOG(LogTemp, Display, TEXT("DividerVisibility: draw=%d color=%s brushTint=%s opacity=%.3f rect=(%.1f,%.1f,%.1f,%.1f) resource=%s"),
            static_cast<int32>(Divider->Background.DrawAs.GetValue()), *Divider->GetBrushColor().ToString(),
            *Divider->Background.TintColor.GetSpecifiedColor().ToString(), Divider->GetRenderOpacity(),
            Rects.Last().Left, Rects.Last().Top, Rects.Last().Right, Rects.Last().Bottom,
            *GetPathNameSafe(Divider->Background.GetResourceObject()));
        Divider->SetVisibility(ESlateVisibility::Collapsed);
    }
    const auto Hidden = Draw();
    for (int32 I = 1; I < Rects.Num(); ++I)
    {
        TestTrue(TEXT("Four lines use consistent height and column spacing"),
            FMath::IsNearlyEqual(Rects[I].Top, Rects[0].Top, .2f)
            && FMath::IsNearlyEqual(Rects[I].Bottom, Rects[0].Bottom, .2f)
            && FMath::IsNearlyEqual(Rects[I].Left - Rects[I-1].Left,217.f,.2f));
        TestEqual(TEXT("Outside and inside lines share the same ink texture"),
            Dividers[I]->Background.GetResourceObject(), LeftEdge->Background.GetResourceObject());
        TestEqual(TEXT("Outside and inside lines share the same ink tint"), Dividers[I]->GetBrushColor(), LeftEdge->GetBrushColor());
    }
    for (int32 I = 0; I < Dividers.Num(); ++I)
    {
        const auto Rect = Rects[I];
        const int32 X = FMath::FloorToInt((Rect.Left + Rect.Right) * .5f);
        const int32 Top = FMath::CeilToInt(Rect.Top + (Rect.Bottom - Rect.Top) * .1f);
        const int32 Bottom = FMath::FloorToInt(Rect.Bottom - (Rect.Bottom - Rect.Top) * .1f);
        double Contrast = 0.; int32 Samples = 0;
        for (int32 Y = Top; Y < Bottom; ++Y)
        {
            if (X < 0 || X >= 1920 || Y < 0 || Y >= 1080) continue;
            const auto A = Shown[Y * 1920 + X], B = Hidden[Y * 1920 + X];
            Contrast += ((int32(B.R) - A.R) + (int32(B.G) - A.G) + (int32(B.B) - A.B)) / 3.;
            ++Samples;
        }
        const double Mean = Samples ? Contrast / Samples : 0.;
        UE_LOG(LogTemp, Display, TEXT("DividerVisibility: column=%d centerline darkening=%.2f /255 samples=%d"), I+1, Mean, Samples);
        // Match the subdued ink shown in the user's updated reference; old missing-looking lines measured 1.52.
        TestTrue(TEXT("Column separator visibly darkens parchment at idle"), Samples >= 80 && Mean >= 8.);
        Dividers[I]->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    const FString Folder = FPaths::ProjectSavedDir() / TEXT("Automation/PreparationDividers");
    IFileManager::Get().MakeDirectory(*Folder, true);
    TestTrue(TEXT("Idle divider evidence"), FFileHelper::CreateBitmap(*(Folder / TEXT("Dossier_Idle.bmp")),1920,1080,Shown.GetData()));
    return true;
}
#endif
