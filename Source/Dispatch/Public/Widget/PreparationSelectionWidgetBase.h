#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Commission/CommissionTypes.h"
#include "PreparationSelectionWidgetBase.generated.h"

class UButton;
class UTextBlock;
class UScrollBox;
class UImage;
class UBorder;
class UPreparationEntryRowWidgetBase;
DECLARE_MULTICAST_DELEGATE(FOnPreparationReturnRequestedNative);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPreparationCommitRequestedNative, int32);

/** Resident presentation sheet. No inventory or dispatch operations. */
UCLASS()
class DISPATCH_API UPreparationSelectionWidgetBase : public UUserWidget
{
    GENERATED_BODY()
public:
    UPreparationSelectionWidgetBase(const FObjectInitializer& ObjectInitializer);
    void SetSelectedSlotIndex(int32 SlotIndex);
    void SetAvailablePreparations(const TArray<FCommissionPreparationViewData>& InPreparations,
        int32 CurrentSelectionIndex, const TSet<int32>& UnavailableIndices);
    int32 GetHighlightedPreparationIndex() const { return HighlightedPreparationIndex; }
    void SelectPreparation(int32 Index);
    void ShowSelectionError(const FText& Message);
    void FocusReturnButton();
    void UpdateScrollThumb();
    FOnPreparationReturnRequestedNative OnReturnRequestedNative;
    FOnPreparationCommitRequestedNative OnPreparationCommitRequestedNative;
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_SelectedPreparationSlot;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Button_ReturnToDossier;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Button_ConfirmPreparation;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UBorder> Border_ConfirmSurface;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_ConfirmPreparation;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UScrollBox> Scroll_Preparations;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Button_PreparationScrollUp;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Button_PreparationScrollDown;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_PreparationScrollTrack;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_PreparationScrollThumb;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_EmptyState;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_DetailEmpty;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_DetailIcon;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_DetailName;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_DetailType;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_DetailDescription;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_SelectionMessage;
    UPROPERTY(EditDefaultsOnly, Category="Preparation|Presentation")
    TSubclassOf<UPreparationEntryRowWidgetBase> PreparationEntryRowClass;
private:
    UFUNCTION() void HandleReturn();
    UFUNCTION() void HandleConfirm();
    UFUNCTION() void HandlePreparationEntrySelected(int32 EntryIndex);
    UFUNCTION() void HandlePreparationScrollUp();
    UFUNCTION() void HandlePreparationScrollDown();
    void DragScrollThumb(const FVector2D& ScreenPosition);
    void RefreshDetail();
    TArray<FCommissionPreparationViewData> AvailablePreparations;
    TSet<int32> UnavailablePreparationIndices;
    UPROPERTY(Transient) TArray<TObjectPtr<UPreparationEntryRowWidgetBase>> RowEntries;
    TArray<int32> RowEntryIndices;
    int32 HighlightedPreparationIndex = INDEX_NONE;
    bool bDraggingScrollThumb = false;
    float ScrollThumbGrabOffset = 0.f;
};
