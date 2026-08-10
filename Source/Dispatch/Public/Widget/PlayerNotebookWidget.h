#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/Item.h"
#include "Quest/QuestTypes.h"
#include "PlayerNotebookWidget.generated.h"

class ADispatchPlayerController;
class UBackgroundBlur;
class UImage;
class UInventorySlotWidget;
class UPanelWidget;
class UQuestListItemWidget;
class URichTextBlock;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UWrapBox;

UCLASS()
class DISPATCH_API UPlayerNotebookWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 InventorySlotsPerPage = 16;
	static constexpr int32 InventoryColumnsPerPage = 4;
	static constexpr float InventorySlotWidth = 142.0f;
	static constexpr float InventorySlotHeight = 129.0f;
	static constexpr float InventorySlotPadding = 1.0f;
	static constexpr float InventoryGridWrapWidth =
		InventoryColumnsPerPage * (InventorySlotWidth + InventorySlotPadding * 2.0f);

	void RebuildInventoryGrid();
	void BuildInventoryGrid(const TArray<FDispatchItemInfo>& InventoryItems);
	void ShowInventoryItemPreview(const FDispatchItemInfo& ItemInfo);
	void ClearInventoryItemPreview();

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void BuildQuestList(const TArray<FQuestInfo>& QuestArray);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	bool RegisterQuestItem(UQuestListItemWidget* QuestItem);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	bool SelectQuestItem(UQuestListItemWidget* QuestItem);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ClearQuestSelection();

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	UQuestListItemWidget* GetSelectedQuestItem() const { return SelectedQuestItem; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	bool HasQuestSelection() const { return SelectedQuestItem != nullptr; }

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ActivateModalPresentation(ADispatchPlayerController* InPlayerController);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void DeactivateModalPresentation();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Quest|Notebook")
	TSubclassOf<UQuestListItemWidget> QuestListItemClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Notebook")
	TSubclassOf<UInventorySlotWidget> InventorySlotClass;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UScrollBox> ScrollBox_QuestList;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UPanelWidget> Panel_QuestDetailContent;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<URichTextBlock> Text_Description;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Meta;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> QuestDetailImage;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> QuestMapImage;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UWrapBox> WrapBox_BagItems;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UImage> Image_DetailIcon;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UTextBlock> Text_DetailName;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UTextBlock> Text_DetailDescription;


private:
	UFUNCTION()
	void HandleQuestItemClicked(UQuestListItemWidget* QuestItem);

	void EnsureModalBackground();
	void ResolveInventoryWidgetBindings();
	void PopulateQuestDetails(const FQuestInfo& QuestData);
	void ApplyQuestTexture(
		UImage* TargetImage,
		const TSoftObjectPtr<UTexture2D>& Texture,
		FName QuestID,
		const TCHAR* FieldName) const;
	void HandleInventorySlotSelected(UInventorySlotWidget* InventorySlot);
	void ReleaseGeneratedInventorySlots();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQuestListItemWidget>> RegisteredQuestItems;

	UPROPERTY(Transient)
	TObjectPtr<UQuestListItemWidget> SelectedQuestItem;

	UPROPERTY(Transient)
	TObjectPtr<ADispatchPlayerController> ModalPlayerController;

	UPROPERTY(Transient)
	TObjectPtr<UBackgroundBlur> ModalBackgroundBlur;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventorySlotWidget>> GeneratedInventorySlots;

	UPROPERTY(Transient)
	TObjectPtr<UInventorySlotWidget> SelectedInventorySlot;

	bool bModalPresentationActive = false;
	bool bRestorePlayerHUDOnDeactivate = false;
	bool bPlayerHUDWasVisibleBeforeNotebook = true;
};
