#include "Widget/PreparationSlotWidgetBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Commission/CommissionTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void UPreparationSlotWidgetBase::SetSlotSelected(bool bInSelected)
{
    bSelected = bInSelected;
    ApplyAppearance();
    InvalidateLayoutAndVolatility();
}

void UPreparationSlotWidgetBase::SetPreviewPreparation(const FCommissionPreparationViewData* Data)
{
    bHasItem = Data != nullptr;
    if (Button_ClearPreparation)
        Button_ClearPreparation->SetVisibility(bHasItem ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (auto* Empty = GetWidgetFromName(TEXT("Vertical_Empty")))
        Empty->SetVisibility(bHasItem ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    for (UWidget* Part : {static_cast<UWidget*>(Image_ItemCard.Get()), static_cast<UWidget*>(Image_CardShadow.Get()),
        static_cast<UWidget*>(Image_CardClip.Get()), static_cast<UWidget*>(Text_ItemName.Get())})
        if (Part) Part->SetVisibility(bHasItem ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (Image_Item)
    {
        Image_Item->SetBrushFromTexture(Data ? Data->Icon.Get() : nullptr);
        Image_Item->SetVisibility(Data && Data->Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Text_ItemName) Text_ItemName->SetText(Data ? Data->DisplayName : FText::GetEmpty());
    if (Border_AddHorizontal) Border_AddHorizontal->SetVisibility(Data ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    if (Border_AddVertical) Border_AddVertical->SetVisibility(Data ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    ApplyAppearance();
}

void UPreparationSlotWidgetBase::SetSlotIndex(int32 InSlotIndex)
{
    SlotIndex = InSlotIndex >= 0 && InSlotIndex < 3 ? InSlotIndex : INDEX_NONE;
    if (auto* Label = Cast<UTextBlock>(GetWidgetFromName(TEXT("Text_SlotNumber"))))
        Label->SetText(SlotIndex != INDEX_NONE ? FText::FromString(SlotIndex == 0 ? TEXT("I") : SlotIndex == 1 ? TEXT("II") : TEXT("III")) : FText::GetEmpty());
    if (Border_ColumnDivider)
        Border_ColumnDivider->SetVisibility(SlotIndex >= 0 && SlotIndex < 3
            ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
void UPreparationSlotWidgetBase::HandleClicked()
{
    if (SlotIndex != INDEX_NONE) OnSlotClickedNative.Broadcast(SlotIndex);
}
void UPreparationSlotWidgetBase::HandleRemoveClicked()
{
    if (bHasItem && SlotIndex != INDEX_NONE && GetIsEnabled())
    {
        const bool bRestoreFocus = GetOwningPlayer() && Button_ClearPreparation
            && Button_ClearPreparation->HasUserFocus(GetOwningPlayer());
        OnSlotRemoveRequestedNative.Broadcast(SlotIndex);
        if (bRestoreFocus) FocusSlotButton();
    }
}
void UPreparationSlotWidgetBase::FocusSlotButton()
{
    if (GetOwningPlayer() && Button_PreparationSlot) Button_PreparationSlot->SetUserFocus(GetOwningPlayer());
}

void UPreparationSlotWidgetBase::NativeConstruct()
{
    Super::NativeConstruct();
    if (Button_ClearPreparation)
    {
        Button_ClearPreparation->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRemoveClicked);
        Button_ClearPreparation->SetVisibility(bHasItem ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    if (Button_PreparationSlot) Button_PreparationSlot->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
    if (!Button_PreparationSlot || !Image_HoverFrame || !Border_Interior || !Text_EmptyLabel) return;
    if (!bCapturedColors)
    {
        RestFill = Border_Interior->GetBrushColor();
        RestInk = Text_EmptyLabel->GetColorAndOpacity().GetSpecifiedColor();
        RestFrame = Button_PreparationSlot->GetBackgroundColor();
        if (auto* Content = Button_PreparationSlot->GetChildAt(0))
            RestContentTranslation = Content->GetRenderTransform().Translation;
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
    if (Button_ClearPreparation) Button_ClearPreparation->OnClicked.RemoveDynamic(this, &ThisClass::HandleRemoveClicked);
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
    if (Button_ClearPreparation)
        Button_ClearPreparation->SetRenderScale(FVector2D(Button_ClearPreparation->IsPressed() ? .92f : 1.f));
    // Keep the current progress on reversal; never restart from an endpoint.
    const float HoverTarget = bHovered && GetIsEnabled() ? 1.f : 0.f;
    const float PressTarget = bPressed && bHovered && GetIsEnabled() ? 1.f : 0.f;
    const float NextHover = FMath::FInterpConstantTo(HoverAmount, HoverTarget, InDeltaTime,
        1.f / (HoverTarget > 0.f ? .30f : .25f));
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
    if (!bCapturedColors || !Button_PreparationSlot || !Text_EmptyLabel) return;
    const float H = HoverAmount * HoverAmount * (3.f - 2.f * HoverAmount);
    const float P = PressAmount * PressAmount * (3.f - 2.f * PressAmount);
    const float Focus = FMath::Max(H, bSelected ? .55f : 0.f);
    // Only corner accents turn red: the registration arc remains its original brown.
    const float CornerAlpha = bHasItem ? 0.f : FMath::Max(H, bSelected ? 1.f : 0.f);
    const FLinearColor CornerInk = FMath::Lerp(FLinearColor(.28f, .018f, .009f, 1.f),
        FLinearColor(.15f, .006f, .003f, 1.f), P);
    for (UImage* Corner : {Image_CornerTL.Get(), Image_CornerTR.Get(), Image_CornerBL.Get(), Image_CornerBR.Get()})
        if (Corner)
        {
            Corner->SetRenderOpacity(CornerAlpha);
            Corner->SetColorAndOpacity(CornerInk);
        }
    if (Image_HoverFrame) Image_HoverFrame->SetRenderOpacity(0.f);
    if (Border_Interior) Border_Interior->SetBrushColor(FLinearColor::Transparent);
    for (UImage* InkPart : {Image_Registration.Get(), Image_RegistrationTopRule.Get(), Image_RegistrationBottomRule.Get()})
    {
        if (!InkPart) continue;
        InkPart->SetRenderOpacity(bHasItem ? .12f : FMath::Lerp(.48f, .95f, FMath::Max(Focus, P)));
        const float InkShade = 1.f - .4f * P;
        InkPart->SetColorAndOpacity(FLinearColor(InkShade, InkShade, InkShade, 1.f));
    }
    if (Image_SlotGlow) Image_SlotGlow->SetRenderOpacity(Focus * (1.f - .80f * P) * (bHasItem ? .32f : .85f));
    const FLinearColor Ink = FMath::Lerp(FLinearColor(.09f, .045f, .018f, 1.f),
        FLinearColor(.065f, .018f, .006f, 1.f), FMath::Max(Focus, P));
    Text_EmptyLabel->SetColorAndOpacity(Ink);
    if (Border_AddHorizontal) Border_AddHorizontal->SetBrushColor(Ink);
    if (Border_AddVertical) Border_AddVertical->SetBrushColor(Ink);
    if (auto* Plus = GetWidgetFromName(TEXT("Overlay_Add")))
    {
        Plus->SetRenderTransformPivot(FVector2D(.5f, .5f));
        Plus->SetRenderScale(FVector2D(1.f - .08f * P));
    }
    if (auto* Number = Cast<UTextBlock>(GetWidgetFromName(TEXT("Text_SlotNumber"))))
        Number->SetColorAndOpacity(Ink);
    // Printed empty marks never lift or sink. Only a physical filled card responds in depth.
    const FVector2D CardOffset(0.f, bHasItem ? -2.f * H + 3.f * P : 0.f);
    if (Button_ClearPreparation) Button_ClearPreparation->SetRenderTranslation(CardOffset);
    // Move the ScaleToFit container, not its child icon: child-local translation is scaled with the image.
    if (Image_Item) Image_Item->SetRenderTranslation(FVector2D::ZeroVector);
    for (UWidget* Part : {static_cast<UWidget*>(Image_ItemCard.Get()), GetWidgetFromName(TEXT("Scale_ItemFit")),
        static_cast<UWidget*>(Text_ItemName.Get())})
        if (Part) Part->SetRenderTranslation(CardOffset);
    if (Image_ItemCard)
        Image_ItemCard->SetColorAndOpacity(FLinearColor(.86f - .08f * P, .87f - .08f * P,
            .86f - .08f * P, 1.f));
    if (Image_CardShadow)
    {
        Image_CardShadow->SetRenderTranslation(FVector2D(1.f, 3.f + 2.f * H - 2.f * P));
        Image_CardShadow->SetRenderOpacity(.27f + .12f * H - .08f * P);
    }
    if (auto* Content = Button_PreparationSlot->GetChildAt(0))
        Content->SetRenderTranslation(RestContentTranslation);
    InvalidateLayoutAndVolatility();
}
