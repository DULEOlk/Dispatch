#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Widgets/SWidget.h"

// Catches a dossier whose visible empty slots respond visually but have no navigable UI slots.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationAuthoredClickTest,
    "Dispatch.Widget.CommissionDispatch.AuthoredPreparationClick", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationAuthoredClickTest::RunTest(const FString&)
{
    auto* Class = LoadClass<UCommissionDispatchUIBase>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if (!Class) return false;
    auto* Desk = NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class);
    Desk->Initialize();
    const auto Slate = Desk->TakeWidget();
    auto* Slot = Cast<UPreparationSlotWidgetBase>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("PreparationSlot_2")));
    auto* Button = Slot ? Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
    if (!TestNotNull(TEXT("Visible preparation button"), Button)) return false;
    Button->OnClicked.Broadcast();
    TestTrue(TEXT("Authored UI click opens resident delivery sheet without a formal dispatch draft"), Desk->IsPreparationPageOpen());
    TestEqual(TEXT("Middle position selected"), Desk->GetSelectedPreparationSlotIndex(), 1);
    TestFalse(TEXT("UI navigation cannot confirm a dispatch without definitions"), Desk->RequestPreviewDispatch());
    return true;
}

// Catches transition code that works when NativeTick is called by hand but not through Slate.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationSlateFadeTest,
    "Dispatch.Widget.PreparationSlot.SlateFade", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationSlateFadeTest::RunTest(const FString&)
{
    auto* Class = LoadClass<UPreparationSlotWidgetBase>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!Class) return false;
    auto* Slot = NewObject<UPreparationSlotWidgetBase>(GetTransientPackage(), Class);
    Slot->Initialize();
    const auto Slate = Slot->TakeWidget();
    auto* Button = Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot")));
    auto* Glow = Cast<UImage>(Slot->GetWidgetFromName(TEXT("Image_SlotGlow")));
    if (!Button || !Glow) return false;
    Button->OnHovered.Broadcast();
    Slate->Tick(FGeometry(), 0., .05f);
    const float Mid = Glow->GetRenderOpacity();
    TestTrue(TEXT("Slate hover tick produces an intermediate fade"), Mid > 0.f && Mid < .84f);
    Slate->Tick(FGeometry(), .05, .15f);
    TestTrue(TEXT("Hover reaches full intensity"), Glow->GetRenderOpacity() > Mid);
    Button->OnUnhovered.Broadcast();
    Slate->Tick(FGeometry(), .2, .05f);
    TestTrue(TEXT("Slate pointer leave fades instead of snapping"), Glow->GetRenderOpacity() > 0.f && Glow->GetRenderOpacity() < .84f);
    Slate->Tick(FGeometry(), .25, .2f);
    TestEqual(TEXT("Leave settles"), Glow->GetRenderOpacity(), 0.f);
    Button->OnHovered.Broadcast();
    Slate->Tick(FGeometry(), .45, .2f);
    TestTrue(TEXT("Enter remains visibly transitional at 200ms"), Glow->GetRenderOpacity() > 0.f && Glow->GetRenderOpacity() < .84f);
    Slate->Tick(FGeometry(), .65, .1f);
    Button->OnUnhovered.Broadcast();
    Slate->Tick(FGeometry(), .75, .15f);
    TestTrue(TEXT("Leave still has an intermediate frame at 150ms"), Glow->GetRenderOpacity() > 0.f && Glow->GetRenderOpacity() < .84f);
    Slate->Tick(FGeometry(), .9, .2f);
    TestEqual(TEXT("Longer leave still settles completely"), Glow->GetRenderOpacity(), 0.f);
    return true;
}
#endif

