#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/RichTextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Controller/DispatchPlayerController.h"
#include "Engine/Texture2D.h"
#include "Quest/LetterDefinition.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/InventorySlotWidget.h"
#include "Widget/LetterWidgetBase.h"

void UPlayerNotebookWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ResolveInventoryWidgetBindings();
	BindInventoryItemAction();
	ClearQuestSelection();
	ClearInventoryItemPreview();
}

void UPlayerNotebookWidget::ResolveInventoryWidgetBindings()
{
	if (!WidgetTree)
	{
		return;
	}

	if (!WrapBox_BagItems)
	{
		WrapBox_BagItems = Cast<UWrapBox>(
			WidgetTree->FindWidget(TEXT("WrapBox_BagItems")));
	}
	if (!DetailPanel)
	{
		DetailPanel = Cast<UPanelWidget>(
			WidgetTree->FindWidget(TEXT("DetailPanel")));
	}
	if (!Image_DetailIcon)
	{
		Image_DetailIcon = Cast<UImage>(
			WidgetTree->FindWidget(TEXT("Image_DetailIcon")));
	}
	if (!Text_DetailName)
	{
		Text_DetailName = Cast<UTextBlock>(
			WidgetTree->FindWidget(TEXT("Text_DetailName")));
	}
	if (!Text_DetailDescription)
	{
		Text_DetailDescription = Cast<UTextBlock>(
			WidgetTree->FindWidget(TEXT("Text_DetailDescription")));
	}
	if (!Button_ItemAction)
	{
		Button_ItemAction = Cast<UButton>(
			WidgetTree->FindWidget(TEXT("Button_ItemAction")));
	}
	if (!Text_ItemAction)
	{
		Text_ItemAction = Cast<UTextBlock>(
			WidgetTree->FindWidget(TEXT("Text_ItemAction")));
	}
	if (!Text_ItemAction && Button_ItemAction)
	{
		Text_ItemAction = Cast<UTextBlock>(Button_ItemAction->GetContent());
	}
}

void UPlayerNotebookWidget::BindInventoryItemAction()
{
	ResolveInventoryWidgetBindings();
	if (Button_ItemAction)
	{
		Button_ItemAction->OnClicked.RemoveDynamic(
			this,
			&ThisClass::HandleItemActionClicked);
		Button_ItemAction->OnClicked.AddDynamic(
			this,
			&ThisClass::HandleItemActionClicked);
	}
	RefreshInventoryItemAction();
}

void UPlayerNotebookWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindInventoryItemAction();
	RebuildInventoryGrid();
	ActivateModalPresentation(Cast<ADispatchPlayerController>(GetOwningPlayer()));
}

void UPlayerNotebookWidget::NativeDestruct()
{
	if (Button_ItemAction)
	{
		Button_ItemAction->OnClicked.RemoveDynamic(
			this,
			&ThisClass::HandleItemActionClicked);
	}
	ReleaseGeneratedInventorySlots();
	DeactivateModalPresentation();
	Super::NativeDestruct();
}

void UPlayerNotebookWidget::RebuildInventoryGrid()
{
	const APlayerCharacter* PlayerCharacter =
		Cast<APlayerCharacter>(GetOwningPlayerPawn());
	BuildInventoryGrid(
		PlayerCharacter
			? PlayerCharacter->GetInventoryItems()
			: TArray<FDispatchItemInfo>());
}

void UPlayerNotebookWidget::BuildInventoryGrid(
	const TArray<FDispatchItemInfo>& InventoryItems)
{
	ResolveInventoryWidgetBindings();
	ClearInventoryItemPreview();
	ReleaseGeneratedInventorySlots();

	if (!WrapBox_BagItems)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("%s cannot build inventory without WrapBox_BagItems."),
			*GetName());
		return;
	}
	WrapBox_BagItems->ClearChildren();

	if (!InventorySlotClass)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("%s cannot build inventory without InventorySlotClass."),
			*GetName());
		return;
	}

	WrapBox_BagItems->SetOrientation(Orient_Horizontal);
	WrapBox_BagItems->SetHorizontalAlignment(HAlign_Left);
	WrapBox_BagItems->SetInnerSlotPadding(FVector2D::ZeroVector);
	WrapBox_BagItems->SetExplicitWrapSize(true);
	WrapBox_BagItems->SetWrapSize(InventoryGridWrapWidth);

	for (int32 Index = 0; Index < InventorySlotsPerPage; ++Index)
	{
		UInventorySlotWidget* InventorySlot =
			CreateWidget<UInventorySlotWidget>(this, InventorySlotClass);
		if (!InventorySlot)
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("%s failed to create inventory slot %d."),
				*GetName(),
				Index);
			continue;
		}

		USizeBox* SlotSizeBox = WidgetTree
			? WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass())
			: NewObject<USizeBox>(this);
		if (!SlotSizeBox)
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("%s failed to create the size container for inventory slot %d."),
				*GetName(),
				Index);
			continue;
		}
		SlotSizeBox->SetWidthOverride(InventorySlotWidth);
		SlotSizeBox->SetHeightOverride(InventorySlotHeight);
		SlotSizeBox->SetContent(InventorySlot);
		if (USizeBoxSlot* SizeBoxSlot =
			Cast<USizeBoxSlot>(InventorySlot->Slot))
		{
			SizeBoxSlot->SetHorizontalAlignment(HAlign_Left);
			SizeBoxSlot->SetVerticalAlignment(VAlign_Top);
		}
		InventorySlot->ApplyCodeOwnedLayout(
			FVector2D(InventorySlotWidth, InventorySlotHeight));

		if (InventoryItems.IsValidIndex(Index))
		{
			InventorySlot->ConfigureItem(InventoryItems[Index]);
		}
		else
		{
			InventorySlot->ClearItem();
		}

		InventorySlot->OnSelected.AddUObject(
			this,
			&ThisClass::HandleInventorySlotSelected);
		GeneratedInventorySlots.Add(InventorySlot);

		if (UWrapBoxSlot* WrapSlot =
			WrapBox_BagItems->AddChildToWrapBox(SlotSizeBox))
		{
			WrapSlot->SetPadding(FMargin(InventorySlotPadding));
			WrapSlot->SetFillEmptySpace(false);
			WrapSlot->SetHorizontalAlignment(HAlign_Center);
			WrapSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

void UPlayerNotebookWidget::ShowInventoryItemPreview(
	const FDispatchItemInfo& ItemInfo)
{
	ResolveInventoryWidgetBindings();
	if (DetailPanel)
	{
		DetailPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	PreviewedLetterDefinition = IsValid(ItemInfo.LetterDefinition)
		? ItemInfo.LetterDefinition
		: nullptr;
	if (Text_DetailName)
	{
		Text_DetailName->SetText(ItemInfo.ItemName);
	}
	if (Text_DetailDescription)
	{
		Text_DetailDescription->SetText(ItemInfo.Description);
	}
	if (Image_DetailIcon)
	{
		Image_DetailIcon->SetBrushFromTexture(nullptr);
		Image_DetailIcon->SetBrushFromTexture(ItemInfo.Icon);
		Image_DetailIcon->SetVisibility(
			ItemInfo.Icon
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
	RefreshInventoryItemAction();
}

void UPlayerNotebookWidget::ClearInventoryItemPreview()
{
	ResolveInventoryWidgetBindings();
	if (DetailPanel)
	{
		DetailPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
	PreviewedLetterDefinition = nullptr;
	if (Text_DetailName)
	{
		Text_DetailName->SetText(FText::GetEmpty());
	}
	if (Text_DetailDescription)
	{
		Text_DetailDescription->SetText(FText::GetEmpty());
	}
	if (Image_DetailIcon)
	{
		Image_DetailIcon->SetBrushFromTexture(nullptr);
		Image_DetailIcon->SetVisibility(ESlateVisibility::Collapsed);
	}
	RefreshInventoryItemAction();
}

bool UPlayerNotebookWidget::CanReadSelectedLetter() const
{
	return IsValid(PreviewedLetterDefinition);
}

bool UPlayerNotebookWidget::OpenSelectedLetter()
{
	if (!CanReadSelectedLetter() || !LetterWidgetClass)
	{
		return false;
	}
	if (IsValid(ActiveLetterWidget) && ActiveLetterWidget->IsInViewport())
	{
		return true;
	}

	ULetterWidgetBase* LetterWidget = CreateWidget<ULetterWidgetBase>(
		this,
		LetterWidgetClass);
	if (!IsValid(LetterWidget)
		|| !LetterWidget->InitializeLetter(
			PreviewedLetterDefinition,
			nullptr,
			Cast<APlayerCharacter>(GetOwningPlayerPawn())))
	{
		return false;
	}

	LetterWidget->SetReturnWidget(this);
	ActiveLetterWidget = LetterWidget;
	LetterWidget->AddToViewport();
	return true;
}

EInventoryItemAction UPlayerNotebookWidget::ResolveInventoryItemAction() const
{
	return CanReadSelectedLetter()
		? EInventoryItemAction::View
		: EInventoryItemAction::None;
}

void UPlayerNotebookWidget::RefreshInventoryItemAction()
{
	CurrentInventoryItemAction = ResolveInventoryItemAction();

	FText ActionText;
	switch (CurrentInventoryItemAction)
	{
	case EInventoryItemAction::View:
		ActionText = FText::FromString(TEXT("查看"));
		break;
	case EInventoryItemAction::Equip:
		ActionText = FText::FromString(TEXT("装备"));
		break;
	case EInventoryItemAction::Unequip:
		ActionText = FText::FromString(TEXT("卸下"));
		break;
	case EInventoryItemAction::None:
	default:
		break;
	}

	if (Text_ItemAction)
	{
		Text_ItemAction->SetText(ActionText);
	}
	if (Button_ItemAction)
	{
		Button_ItemAction->SetVisibility(
			CurrentInventoryItemAction != EInventoryItemAction::None
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
	}
}

void UPlayerNotebookWidget::HandleItemActionClicked()
{
	RefreshInventoryItemAction();
	switch (CurrentInventoryItemAction)
	{
	case EInventoryItemAction::View:
		OpenSelectedLetter();
		break;
	case EInventoryItemAction::Equip:
	case EInventoryItemAction::Unequip:
	case EInventoryItemAction::None:
	default:
		break;
	}
}

void UPlayerNotebookWidget::HandleInventorySlotSelected(
	UInventorySlotWidget* InventorySlot)
{
	if (!IsValid(InventorySlot) || !InventorySlot->HasItem())
	{
		return;
	}

	if (SelectedInventorySlot != InventorySlot)
	{
		if (SelectedInventorySlot)
		{
			SelectedInventorySlot->SetInventorySelected(false);
		}
		SelectedInventorySlot = InventorySlot;
		SelectedInventorySlot->SetInventorySelected(true);
	}
	ShowInventoryItemPreview(InventorySlot->GetItemInfo());
}

void UPlayerNotebookWidget::ReleaseGeneratedInventorySlots()
{
	if (SelectedInventorySlot)
	{
		SelectedInventorySlot->SetInventorySelected(false);
		SelectedInventorySlot = nullptr;
	}

	for (UInventorySlotWidget* InventorySlot : GeneratedInventorySlots)
	{
		if (InventorySlot)
		{
			InventorySlot->OnSelected.RemoveAll(this);
		}
	}
	GeneratedInventorySlots.Reset();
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
