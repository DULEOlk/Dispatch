#include "Widget/PreparationSelectionWidgetBase.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UPreparationSelectionWidgetBase::NativeConstruct()
{
    Super::NativeConstruct();
    if (Button_ReturnToDossier) Button_ReturnToDossier->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleReturn);
}
void UPreparationSelectionWidgetBase::NativeDestruct()
{
    if (Button_ReturnToDossier) Button_ReturnToDossier->OnClicked.RemoveDynamic(this, &ThisClass::HandleReturn);
    Super::NativeDestruct();
}
void UPreparationSelectionWidgetBase::SetSelectedSlotIndex(int32 SlotIndex)
{
    if (SlotIndex >= 0 && SlotIndex < 3 && Text_SelectedPreparationSlot)
        Text_SelectedPreparationSlot->SetText(FText::Format(
            NSLOCTEXT("Commission", "PreparationSheetSlot", "正在为第 {0} 格选择交付物"), FText::AsNumber(SlotIndex + 1)));
}
void UPreparationSelectionWidgetBase::FocusReturnButton()
{
    if (GetOwningPlayer() && Button_ReturnToDossier) Button_ReturnToDossier->SetUserFocus(GetOwningPlayer());
}
void UPreparationSelectionWidgetBase::HandleReturn() { OnReturnRequestedNative.Broadcast(); }
