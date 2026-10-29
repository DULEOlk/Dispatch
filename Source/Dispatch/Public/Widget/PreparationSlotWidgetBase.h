#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PreparationSlotWidgetBase.generated.h"

class UButton;
class UImage;
class UBorder;
class UTextBlock;
struct FCommissionPreparationViewData;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPreparationSlotClickedNative, int32);

/** Presentation only: no inventory, selection, or page-opening side effects. */
UCLASS()
class DISPATCH_API UPreparationSlotWidgetBase : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetSlotIndex(int32 InSlotIndex);
    void SetSlotSelected(bool bInSelected);
    void FocusSlotButton();
    void SetPreviewPreparation(const FCommissionPreparationViewData* Data);
    FOnPreparationSlotClickedNative OnSlotClickedNative;
    FOnPreparationSlotClickedNative OnSlotRemoveRequestedNative;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Button_PreparationSlot;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Button_ClearPreparation;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> Image_HoverFrame;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_Interior;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_EmptyLabel;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_AddHorizontal;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_AddVertical;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_Registration;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_RegistrationTopRule;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_RegistrationBottomRule;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UBorder> Border_ColumnDivider;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_CornerTL;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_CornerTR;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_CornerBL;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_CornerBR;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_SlotGlow;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_CardShadow;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_ItemCard;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_CardClip;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_Item;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_ItemName;

private:
    UFUNCTION() void HandleClicked();
    UFUNCTION() void HandleRemoveClicked();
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
    bool bSelected = false;
    bool bHasItem = false;
    FVector2D RestContentTranslation = FVector2D::ZeroVector;
    bool bCapturedColors = false;
    FLinearColor RestFill;
    FLinearColor RestInk;
    FLinearColor RestFrame;
};
