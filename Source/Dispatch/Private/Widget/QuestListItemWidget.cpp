#include "Widget/QuestListItemWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "QuestListItemWidget"

void UQuestListItemWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Button_Quest)
	{
		Button_Quest->OnClicked.RemoveDynamic(this, &ThisClass::HandleQuestButtonClicked);
		Button_Quest->OnClicked.AddDynamic(this, &ThisClass::HandleQuestButtonClicked);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s is missing the optional Button_Quest binding."), *GetName());
	}

	SetQuestSelected(false);
}

void UQuestListItemWidget::ConfigureQuestItem(const FQuestInfo& InQuestData)
{
	QuestData = InQuestData;

	if (Text_Title)
	{
		Text_Title->SetText(QuestData.QuestTitle);
	}
	if (Text_Summary)
	{
		Text_Summary->SetText(QuestData.QuestDescription);
	}
	if (Text_Location)
	{
		Text_Location->SetText(QuestData.QuestLocation);
	}
	if (Text_Status)
	{
		Text_Status->SetText(GetQuestStateDisplayText(QuestData.QuestState));
	}

	ApplyQuestTexture(Image_QuestIcon, QuestData.QuestListIcon, TEXT("QuestListIcon"));
	SetQuestSelected(false);
}

void UQuestListItemWidget::SetQuestSelected(const bool bSelected)
{
	bQuestSelected = bSelected;
	if (Image_Selected)
	{
		Image_Selected->SetVisibility(
			bQuestSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

FText UQuestListItemWidget::GetQuestStateDisplayText(const EQuestRuntimeState State)
{
	switch (State)
	{
	case EQuestRuntimeState::Available:
		return LOCTEXT("QuestStatusAvailable", "可接取");
	case EQuestRuntimeState::Accepted:
		return LOCTEXT("QuestStatusAccepted", "进行中");
	case EQuestRuntimeState::Sealed:
		return LOCTEXT("QuestStatusSealed", "已完成");
	case EQuestRuntimeState::None:
	default:
		return FText::GetEmpty();
	}
}

void UQuestListItemWidget::HandleQuestButtonClicked()
{
	OnQuestItemClicked.Broadcast(this);
}

void UQuestListItemWidget::ApplyQuestTexture(
	UImage* TargetImage,
	const TSoftObjectPtr<UTexture2D>& Texture,
	const TCHAR* FieldName) const
{
	if (!TargetImage)
	{
		return;
	}

	if (Texture.IsNull())
	{
		TargetImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	UTexture2D* LoadedTexture = Texture.LoadSynchronous();
	if (!LoadedTexture)
	{
		TargetImage->SetVisibility(ESlateVisibility::Collapsed);
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Quest '%s' could not load %s texture '%s'."),
			*QuestData.QuestID.ToString(),
			FieldName,
			*Texture.ToString());
		return;
	}

	TargetImage->SetBrushFromTexture(LoadedTexture);
	TargetImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
