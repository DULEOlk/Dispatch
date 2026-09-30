#include "Widget/PreparationSlotWidgetBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

void UPreparationSlotWidgetBase::SetSlotIndex(int32 InSlotIndex)
{
    SlotIndex = InSlotIndex >= 0 && InSlotIndex < 3 ? InSlotIndex : INDEX_NONE;
    if (auto* Label = Cast<UTextBlock>(GetWidgetFromName(TEXT("Text_SlotNumber"))))
        Label->SetText(SlotIndex != INDEX_NONE ? FText::AsNumber(SlotIndex + 1) : FText::GetEmpty());
}
void UPreparationSlotWidgetBase::HandleClicked()
{
    if (SlotIndex != INDEX_NONE) OnSlotClickedNative.Broadcast(SlotIndex);
}
void UPreparationSlotWidgetBase::FocusSlotButton()
{
    if (GetOwningPlayer() && Button_PreparationSlot) Button_PreparationSlot->SetUserFocus(GetOwningPlayer());
}

void UPreparationSlotWidgetBase::NativeConstruct()
{
    Super::NativeConstruct();
    if (Button_PreparationSlot) Button_PreparationSlot->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
    if (!Button_PreparationSlot || !Image_HoverFrame || !Border_Interior || !Text_EmptyLabel) return;
    if (!bCapturedColors)
    {
        RestFill = Border_Interior->GetBrushColor();
        RestInk = Text_EmptyLabel->GetColorAndOpacity().GetSpecifiedColor();
        RestFrame = Button_PreparationSlot->GetBackgroundColor();
        bCapturedColors = true;
    }
    HoverAmount = PressAmount = 0.f;
    bHovered = bPressed = false;
    Button_PreparationSlot->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleHovered);
    Button_PreparationSlot->OnUnhovered.AddUniqueDynamic(this, &ThisClass::HandleUnhovered);
    Button_PreparationSlot->OnPressed.AddUniqueDynamic(this, &ThisClass::HandlePressed);
    Button_PreparationSlot->OnReleased.AddUniqueDynamic(this, &ThisClass::HandleReleased);
    ApplyAppearance();
}

void UPreparationSlotWidgetBase::NativeDestruct()
{
    if (Button_PreparationSlot)
    {
        Button_PreparationSlot->OnClicked.RemoveDynamic(this, &ThisClass::HandleClicked);
        Button_PreparationSlot->OnHovered.RemoveDynamic(this, &ThisClass::HandleHovered);
        Button_PreparationSlot->OnUnhovered.RemoveDynamic(this, &ThisClass::HandleUnhovered);
        Button_PreparationSlot->OnPressed.RemoveDynamic(this, &ThisClass::HandlePressed);
        Button_PreparationSlot->OnReleased.RemoveDynamic(this, &ThisClass::HandleReleased);
    }
    bHovered = bPressed = false;
    HoverAmount = PressAmount = 0.f;
    ApplyAppearance();
    Super::NativeDestruct();
}

void UPreparationSlotWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (IsDesignTime() || !bCapturedColors) return;
    // Keep the current progress on reversal; never restart from an endpoint.
    const float HoverTarget = bHovered && GetIsEnabled() ? 1.f : 0.f;
    const float PressTarget = bPressed && bHovered && GetIsEnabled() ? 1.f : 0.f;
    const float NextHover = FMath::FInterpConstantTo(HoverAmount, HoverTarget, InDeltaTime,
        1.f / (HoverTarget > 0.f ? .15f : .20f));
    const float NextPress = FMath::FInterpConstantTo(PressAmount, PressTarget, InDeltaTime,
        1.f / (PressTarget > 0.f ? .07f : .10f));
    if (NextHover != HoverAmount || NextPress != PressAmount)
    {
        HoverAmount = NextHover;
        PressAmount = NextPress;
        ApplyAppearance();
    }
}

void UPreparationSlotWidgetBase::HandleHovered() { bHovered = true; }
void UPreparationSlotWidgetBase::HandleUnhovered() { bHovered = false; bPressed = false; }
void UPreparationSlotWidgetBase::HandlePressed() { bPressed = true; }
void UPreparationSlotWidgetBase::HandleReleased() { bPressed = false; }

void UPreparationSlotWidgetBase::ApplyAppearance()
{
    if (!bCapturedColors || !Button_PreparationSlot || !Image_HoverFrame || !Border_Interior || !Text_EmptyLabel) return;
    const float H = HoverAmount * HoverAmount * (3.f - 2.f * HoverAmount);
    const float P = PressAmount * PressAmount * (3.f - 2.f * PressAmount);
    Image_HoverFrame->SetRenderOpacity(H * .8f);
    const float Shade = FMath::Lerp(1.f, .82f, P);
    const FLinearColor FrameTint(Shade, Shade, Shade, 1.f);
    Button_PreparationSlot->SetBackgroundColor(RestFrame * FrameTint);
    Image_HoverFrame->SetColorAndOpacity(FrameTint);
    FLinearColor WarmFill = RestFill + FLinearColor(.045f, .025f, .008f, .025f);
    FLinearColor Fill = FMath::Lerp(RestFill, WarmFill, H);
    Fill.R *= Shade; Fill.G *= Shade; Fill.B *= Shade;
    Border_Interior->SetBrushColor(Fill);
    const FLinearColor Ink = RestInk * FLinearColor(1.f - .45f * H, 1.f - .45f * H, 1.f - .45f * H, 1.f);
    Text_EmptyLabel->SetColorAndOpacity(FSlateColor(Ink));
    if (Border_AddHorizontal) Border_AddHorizontal->SetBrushColor(Ink);
    if (Border_AddVertical) Border_AddVertical->SetBrushColor(Ink);
}
