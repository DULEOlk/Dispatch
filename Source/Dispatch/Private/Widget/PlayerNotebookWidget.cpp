#include "Widget/PlayerNotebookWidget.h"

#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/RichTextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Widget/QuestListItemWidget.h"

void UPlayerNotebookWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ClearQuestSelection();
}

void UPlayerNotebookWidget::BuildQuestList(const TArray<FQuestInfo>& QuestArray)
{
	ClearQuestSelection();

	for (UQuestListItemWidget* QuestItem : RegisteredQuestItems)
	{
		if (QuestItem)
		{
			QuestItem->OnQuestItemClicked.RemoveDynamic(this, &ThisClass::HandleQuestItemClicked);
		}
	}
	RegisteredQuestItems.Reset();

	if (!ScrollBox_QuestList)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s cannot build quests without ScrollBox_QuestList."), *GetName());
		return;
	}
	ScrollBox_QuestList->ClearChildren();

	if (!QuestListItemClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s cannot build quests without QuestListItemClass."), *GetName());
		return;
	}

	for (const FQuestInfo& QuestData : QuestArray)
	{
		UQuestListItemWidget* QuestItem =
			CreateWidget<UQuestListItemWidget>(this, QuestListItemClass);
		if (!QuestItem)
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("%s failed to create a list item for quest '%s'."),
				*GetName(),
				*QuestData.QuestID.ToString());
			continue;
		}

		QuestItem->ConfigureQuestItem(QuestData);
		if (RegisterQuestItem(QuestItem))
		{
			ScrollBox_QuestList->AddChild(QuestItem);
		}
	}
}

bool UPlayerNotebookWidget::RegisterQuestItem(UQuestListItemWidget* QuestItem)
{
	if (!IsValid(QuestItem) || RegisteredQuestItems.Contains(QuestItem))
	{
		return false;
	}

	RegisteredQuestItems.Add(QuestItem);
	QuestItem->OnQuestItemClicked.RemoveDynamic(this, &ThisClass::HandleQuestItemClicked);
	QuestItem->OnQuestItemClicked.AddDynamic(this, &ThisClass::HandleQuestItemClicked);
	return true;
}

bool UPlayerNotebookWidget::SelectQuestItem(UQuestListItemWidget* QuestItem)
{
	if (!IsValid(QuestItem) || !RegisteredQuestItems.Contains(QuestItem))
	{
		return false;
	}

	if (SelectedQuestItem == QuestItem)
	{
		return true;
	}

	if (SelectedQuestItem)
	{
		SelectedQuestItem->SetQuestSelected(false);
	}

	SelectedQuestItem = QuestItem;
	SelectedQuestItem->SetQuestSelected(true);
	PopulateQuestDetails(SelectedQuestItem->GetQuestData());
	return true;
}

void UPlayerNotebookWidget::ClearQuestSelection()
{
	if (SelectedQuestItem)
	{
		SelectedQuestItem->SetQuestSelected(false);
	}
	SelectedQuestItem = nullptr;

	if (Text_Title)
	{
		Text_Title->SetText(FText::GetEmpty());
	}
	if (Text_Description)
	{
		Text_Description->SetText(FText::GetEmpty());
	}
	if (Text_Meta)
	{
		Text_Meta->SetText(FText::GetEmpty());
	}
	if (QuestDetailImage)
	{
		QuestDetailImage->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (QuestMapImage)
	{
		QuestMapImage->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (Panel_QuestDetailContent)
	{
		Panel_QuestDetailContent->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UPlayerNotebookWidget::HandleQuestItemClicked(UQuestListItemWidget* QuestItem)
{
	SelectQuestItem(QuestItem);
}

void UPlayerNotebookWidget::PopulateQuestDetails(const FQuestInfo& QuestData)
{
	if (Text_Title)
	{
		Text_Title->SetText(QuestData.QuestTitle);
	}
	if (Text_Description)
	{
		Text_Description->SetText(QuestData.QuestDescription);
	}
	if (Text_Meta)
	{
		Text_Meta->SetText(QuestData.QuestMeta);
	}

	ApplyQuestTexture(
		QuestDetailImage,
		QuestData.QuestDetailImage,
		QuestData.QuestID,
		TEXT("QuestDetailImage"));
	ApplyQuestTexture(
		QuestMapImage,
		QuestData.QuestMapImage,
		QuestData.QuestID,
		TEXT("QuestMapImage"));

	if (Panel_QuestDetailContent)
	{
		Panel_QuestDetailContent->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
}

void UPlayerNotebookWidget::ApplyQuestTexture(
	UImage* TargetImage,
	const TSoftObjectPtr<UTexture2D>& Texture,
	const FName QuestID,
	const TCHAR* FieldName) const
{
	if (!TargetImage)
	{
		return;
	}

	if (Texture.IsNull())
	{
		TargetImage->SetBrushFromTexture(nullptr);
		TargetImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	UTexture2D* LoadedTexture = Texture.LoadSynchronous();
	if (!LoadedTexture)
	{
		TargetImage->SetBrushFromTexture(nullptr);
		TargetImage->SetVisibility(ESlateVisibility::Collapsed);
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Quest '%s' could not load %s texture '%s'."),
			*QuestID.ToString(),
			FieldName,
			*Texture.ToString());
		return;
	}

	TargetImage->SetBrushFromTexture(LoadedTexture);
	TargetImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}
