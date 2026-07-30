#include "Widget/NoticeBoardQuestWidget.h"

#include "Components/Image.h"
#include "Components/RichTextBlock.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

void UNoticeBoardQuestWidget::DisplayQuestInfo(const FQuestInfo& InQuestInfo)
{
	DisplayedQuestInfo = InQuestInfo;

	if (Text_Title)
	{
		Text_Title->SetText(DisplayedQuestInfo.QuestTitle);
	}
	if (Text_Description)
	{
		Text_Description->SetText(DisplayedQuestInfo.QuestDescription);
	}
	if (Text_Meta)
	{
		Text_Meta->SetText(DisplayedQuestInfo.QuestMeta);
	}

	ApplyDetailImage();
}

void UNoticeBoardQuestWidget::ApplyDetailImage()
{
	if (!QuestDetailImage)
	{
		return;
	}

	if (DisplayedQuestInfo.QuestDetailImage.IsNull())
	{
		QuestDetailImage->SetBrushFromTexture(nullptr);
		QuestDetailImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	UTexture2D* Texture = DisplayedQuestInfo.QuestDetailImage.LoadSynchronous();
	if (!Texture)
	{
		QuestDetailImage->SetBrushFromTexture(nullptr);
		QuestDetailImage->SetVisibility(ESlateVisibility::Collapsed);
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Quest '%s' could not load detail image '%s'."),
			*DisplayedQuestInfo.QuestID.ToString(),
			*DisplayedQuestInfo.QuestDetailImage.ToString());
		return;
	}

	QuestDetailImage->SetBrushFromTexture(Texture);
	QuestDetailImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}
