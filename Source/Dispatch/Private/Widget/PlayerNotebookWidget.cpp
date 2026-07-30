#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/RichTextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Controller/DispatchPlayerController.h"
#include "Engine/Texture2D.h"
#include "Widget/QuestListItemWidget.h"

void UPlayerNotebookWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ClearQuestSelection();
}

void UPlayerNotebookWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ActivateModalPresentation(Cast<ADispatchPlayerController>(GetOwningPlayer()));
}

void UPlayerNotebookWidget::NativeDestruct()
{
	DeactivateModalPresentation();
	Super::NativeDestruct();
}

void UPlayerNotebookWidget::ActivateModalPresentation(ADispatchPlayerController* InPlayerController)
{
	EnsureModalBackground();

	if (bModalPresentationActive)
	{
		return;
	}

	bModalPresentationActive = true;
	ModalPlayerController = InPlayerController;
	bRestorePlayerHUDOnDeactivate = IsValid(InPlayerController);
	if (bRestorePlayerHUDOnDeactivate)
	{
		bPlayerHUDWasVisibleBeforeNotebook = InPlayerController->IsPlayerHUDRequestedVisible();
		InPlayerController->SetPlayerHUDVisible(false);
	}
}

void UPlayerNotebookWidget::DeactivateModalPresentation()
{
	if (!bModalPresentationActive)
	{
		return;
	}

	ADispatchPlayerController* PlayerController = ModalPlayerController;
	const bool bShouldRestorePlayerHUD = bRestorePlayerHUDOnDeactivate;
	const bool bRestorePlayerHUDVisible = bPlayerHUDWasVisibleBeforeNotebook;

	bModalPresentationActive = false;
	bRestorePlayerHUDOnDeactivate = false;
	bPlayerHUDWasVisibleBeforeNotebook = true;
	ModalPlayerController = nullptr;

	if (bShouldRestorePlayerHUD && IsValid(PlayerController))
	{
		PlayerController->SetPlayerHUDVisible(bRestorePlayerHUDVisible);
	}
}

void UPlayerNotebookWidget::EnsureModalBackground()
{
	if (!WidgetTree)
	{
		return;
	}

	if (IsValid(ModalBackgroundBlur))
	{
		return;
	}

	if (UBackgroundBlur* ExistingBlur = Cast<UBackgroundBlur>(
		WidgetTree->FindWidget(TEXT("NotebookModalBackgroundBlur"))))
	{
		ModalBackgroundBlur = ExistingBlur;
		return;
	}

	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!RootCanvas)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("%s cannot add its modal background because the root widget is not a CanvasPanel."),
			*GetName());
		return;
	}

	UBackgroundBlur* BackgroundBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(
		UBackgroundBlur::StaticClass(),
		TEXT("NotebookModalBackgroundBlur"));
	UBorder* BackgroundTint = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(),
		TEXT("NotebookModalBackgroundTint"));
	if (!BackgroundBlur || !BackgroundTint)
	{
		return;
	}

	BackgroundBlur->SetApplyAlphaToBlur(false);
	BackgroundBlur->SetOverrideAutoRadiusCalculation(true);
	BackgroundBlur->SetBlurRadius(8);
	BackgroundBlur->SetBlurStrength(12.0f);
	BackgroundBlur->SetHorizontalAlignment(HAlign_Fill);
	BackgroundBlur->SetVerticalAlignment(VAlign_Fill);
	BackgroundBlur->SetVisibility(ESlateVisibility::HitTestInvisible);

	BackgroundTint->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.20f));
	BackgroundTint->SetVisibility(ESlateVisibility::HitTestInvisible);
	BackgroundBlur->SetContent(BackgroundTint);

	UCanvasPanelSlot* BackgroundSlot = RootCanvas->AddChildToCanvas(BackgroundBlur);
	if (!BackgroundSlot)
	{
		return;
	}

	BackgroundSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	BackgroundSlot->SetOffsets(FMargin(0.0f));
	BackgroundSlot->SetAlignment(FVector2D::ZeroVector);
	BackgroundSlot->SetAutoSize(false);
	BackgroundSlot->SetZOrder(-100);
	ModalBackgroundBlur = BackgroundBlur;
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
