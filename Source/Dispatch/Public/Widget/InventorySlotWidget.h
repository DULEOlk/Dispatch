#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/Item.h"
#include "InventorySlotWidget.generated.h"

class UButton;
class UImage;
class USizeBox;
class UTextBlock;
class UInventorySlotWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(
	FOnInventorySlotSelected,
	UInventorySlotWidget*);

UCLASS()
class DISPATCH_API UInventorySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplyCodeOwnedLayout(const FVector2D& SlotSize);
	void ConfigureItem(const FDispatchItemInfo& InItemInfo);
	void ClearItem();
	void SetInventorySelected(bool bInSelected);

	bool HasItem() const { return bHasItem; }
	bool IsInventorySelected() const { return bInventorySelected; }
	const FDispatchItemInfo& GetItemInfo() const { return StoredItemInfo; }

	FOnInventorySlotSelected OnSelected;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Slot")
	TObjectPtr<USizeBox> SizeBox_33;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Slot")
	TObjectPtr<UImage> Image_Icon;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Slot")
	TObjectPtr<UImage> Image_45;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Slot")
	TObjectPtr<UTextBlock> Text_Count;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Slot")
	TObjectPtr<UButton> Button_HitArea;

private:
	void ResolveWidgetBindings();
	void BindClickHandler();

	UFUNCTION()
	void HandleClicked();

	UPROPERTY(Transient)
	FDispatchItemInfo StoredItemInfo;

	bool bHasItem = false;
	bool bInventorySelected = false;
};
