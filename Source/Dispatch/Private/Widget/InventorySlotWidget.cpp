#include "Widget/InventorySlotWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

void UInventorySlotWidget::ApplyCodeOwnedLayout(const FVector2D& SlotSize)
{
	BindClickHandler();

	const FVector2D BlueprintSlotSize(107.0, 97.0);
	const double UniformScale = FMath::Min(
		SlotSize.X / BlueprintSlotSize.X,
		SlotSize.Y / BlueprintSlotSize.Y);

	if (SizeBox_33)
	{
		SizeBox_33->SetWidthOverride(BlueprintSlotSize.X);
		SizeBox_33->SetHeightOverride(BlueprintSlotSize.Y);
	}

	SetRenderTransformPivot(FVector2D::ZeroVector);
	SetRenderScale(FVector2D(UniformScale));
}

void UInventorySlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BindClickHandler();

	if (!Button_HitArea)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s is missing the optional Button_HitArea binding."), *GetName());
	}

	ClearItem();
}

void UInventorySlotWidget::BindClickHandler()
{
	ResolveWidgetBindings();
	if (Button_HitArea)
	{
		Button_HitArea->OnClicked.RemoveDynamic(this, &ThisClass::HandleClicked);
		Button_HitArea->OnClicked.AddDynamic(this, &ThisClass::HandleClicked);
	}
}

void UInventorySlotWidget::ResolveWidgetBindings()
{
	if (!WidgetTree)
	{
		return;
	}

	if (!SizeBox_33)
	{
		SizeBox_33 = Cast<USizeBox>(WidgetTree->FindWidget(TEXT("SizeBox_33")));
	}
	if (!Image_Icon)
	{
		Image_Icon = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_Icon")));
	}
	if (!Image_45)
	{
		Image_45 = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_45")));
	}
	if (!Text_Count)
	{
		Text_Count = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Text_Count")));
	}
	if (!Button_HitArea)
	{
		Button_HitArea = Cast<UButton>(
			WidgetTree->FindWidget(TEXT("Button_HitArea")));
	}
}

void UInventorySlotWidget::NativeDestruct()
{
	if (Button_HitArea)
	{
		Button_HitArea->OnClicked.RemoveDynamic(this, &ThisClass::HandleClicked);
	}

	OnSelected.Clear();
	Super::NativeDestruct();
}

void UInventorySlotWidget::ConfigureItem(const FDispatchItemInfo& InItemInfo)
{
	BindClickHandler();
	StoredItemInfo = InItemInfo;
	bHasItem = true;
	SetInventorySelected(false);

	if (Image_Icon)
	{
		Image_Icon->SetBrushFromTexture(StoredItemInfo.Icon);
		Image_Icon->SetVisibility(
			StoredItemInfo.Icon
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}

	if (Text_Count)
	{
		const bool bShowCount = StoredItemInfo.Count > 1;
		Text_Count->SetText(
			bShowCount
				? FText::AsNumber(StoredItemInfo.Count)
				: FText::GetEmpty());
		Text_Count->SetVisibility(
			bShowCount
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Hidden);
	}
}

void UInventorySlotWidget::ClearItem()
{
	StoredItemInfo = FDispatchItemInfo();
	bHasItem = false;
	SetInventorySelected(false);

	if (Image_Icon)
	{
		Image_Icon->SetBrushFromTexture(nullptr);
		Image_Icon->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (Text_Count)
	{
		Text_Count->SetText(FText::GetEmpty());
		Text_Count->SetVisibility(ESlateVisibility::Hidden);
	}
}

void UInventorySlotWidget::SetInventorySelected(const bool bInSelected)
{
	bInventorySelected = bInSelected && bHasItem;
	if (Image_45)
	{
		Image_45->SetVisibility(
			bInventorySelected
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
}

void UInventorySlotWidget::HandleClicked()
{
	if (bHasItem)
	{
		OnSelected.Broadcast(this);
	}
}
