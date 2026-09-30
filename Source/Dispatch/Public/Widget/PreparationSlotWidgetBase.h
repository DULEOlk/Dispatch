#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PreparationSlotWidgetBase.generated.h"

class UButton;
class UImage;
class UBorder;
class UTextBlock;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPreparationSlotClickedNative, int32);

/** Presentation only: no inventory, selection, or page-opening side effects. */
UCLASS()
class DISPATCH_API UPreparationSlotWidgetBase : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetSlotIndex(int32 InSlotIndex);
    void FocusSlotButton();
    FOnPreparationSlotClickedNative OnSlotClickedNative;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Button_PreparationSlot;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> Image_HoverFrame;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_Interior;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_EmptyLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_AddHorizontal;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_AddVertical;

private:
    UFUNCTION() void HandleClicked();
    int32 SlotIndex = INDEX_NONE;
    UFUNCTION() void HandleHovered();
    UFUNCTION() void HandleUnhovered();
    UFUNCTION() void HandlePressed();
    UFUNCTION() void HandleReleased();
    void ApplyAppearance();
    float HoverAmount = 0.f;
    float PressAmount = 0.f;
    bool bHovered = false;
    bool bPressed = false;
    bool bCapturedColors = false;
    FLinearColor RestFill;
    FLinearColor RestInk;
    FLinearColor RestFrame;
};
