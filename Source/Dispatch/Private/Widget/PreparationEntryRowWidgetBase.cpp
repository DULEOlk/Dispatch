#include "Widget/PreparationEntryRowWidgetBase.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UPreparationEntryRowWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();
	if (Button_Entry)
		Button_Entry->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleEntryClicked);
}

void UPreparationEntryRowWidgetBase::SetEntryData(const FCommissionPreparationViewData& InData,
	int32 InEntryIndex, bool bInAvailable, bool bInSelected)
{
	EntryIndex = InEntryIndex;
	if (Button_Entry) Button_Entry->SetIsEnabled(bInAvailable);
	if (Text_Name) Text_Name->SetText(InData.DisplayName);
	if (Text_Summary) Text_Summary->SetText(InData.Description);
	if (Image_Icon)
	{
		if (InData.Icon) Image_Icon->SetBrushFromTexture(InData.Icon);
		Image_Icon->SetVisibility(InData.Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Text_IconPlaceholder)
		Text_IconPlaceholder->SetVisibility(InData.Icon ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SetSelected(bInSelected);
}

void UPreparationEntryRowWidgetBase::SetSelected(bool bInSelected)
{
	if (Border_SelectionTint)
		Border_SelectionTint->SetVisibility(bInSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Text_MarkerIdle)
		Text_MarkerIdle->SetVisibility(bInSelected ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (Text_MarkerSelected)
		Text_MarkerSelected->SetVisibility(bInSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UPreparationEntryRowWidgetBase::HandleEntryClicked()
{
	OnEntrySelected.Broadcast(EntryIndex);
}
