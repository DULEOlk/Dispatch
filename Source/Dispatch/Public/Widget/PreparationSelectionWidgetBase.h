#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PreparationSelectionWidgetBase.generated.h"

class UButton;
class UTextBlock;
DECLARE_MULTICAST_DELEGATE(FOnPreparationReturnRequestedNative);

/** Resident presentation sheet. No inventory or dispatch operations. */
UCLASS()
class DISPATCH_API UPreparationSelectionWidgetBase : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetSelectedSlotIndex(int32 SlotIndex);
    void FocusReturnButton();
    FOnPreparationReturnRequestedNative OnReturnRequestedNative;
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_SelectedPreparationSlot;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Button_ReturnToDossier;
private:
    UFUNCTION() void HandleReturn();
};
