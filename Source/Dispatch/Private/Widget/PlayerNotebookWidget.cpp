#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionDefinition.h"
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
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/LetterDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Widget/ClueRecordItemWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/InventorySlotWidget.h"
#include "Widget/LetterWidgetBase.h"
#include "Writing/DailyWritingSubsystem.h"

#define LOCTEXT_NAMESPACE "PlayerNotebookWidget"

bool UPlayerNotebookWidget::BuildCluePage(const int32 Day)
{
	ClearClueInferenceTimer();
	ReleaseGeneratedClueItems();
	DisplayedClueRecords.Reset();
	DisplayedClueDayDefinition = nullptr;
	ClueComparisonState = EClueComparisonState::None;
	ClueComparisonPairText = FText::GetEmpty();
	ClueComparisonResultText = FText::GetEmpty();
	ClueInferenceText = FText::GetEmpty();
	ClueInvestigationDirection = FText::GetEmpty();
	bShowingClueInferenceResult = false;
	ClearClueSelection();

	if (Day <= 0)
	{
		RefreshClueComparisonResult();
		return false;
	}

	for (UDayDefinition* Definition : NotebookDayDefinitions)
	{
		if (IsValid(Definition) && Definition->DayNumber == Day)
		{
			DisplayedClueDayDefinition = Definition;
			break;
		}
	}
	if (!DisplayedClueDayDefinition)
	{
		RefreshClueComparisonResult();
		return false;
	}

	if (UClueSubsystem* Clues = ResolveClueSubsystem())
	{
		for (const FCollectedClueRecord& Record : Clues->GetCollectedClueRecords())
		{
			if (Record.AcquiredDay == Day)
			{
				DisplayedClueRecords.Add(Record);
			}
		}
		DisplayedClueRecords.Sort([](const FCollectedClueRecord& A, const FCollectedClueRecord& B)
		{
			return A.ClueID.LexicalLess(B.ClueID);
		});
	}

	if (Text_ClueDay)
	{
		Text_ClueDay->SetText(DisplayedClueDayDefinition->DayTitle);
	}
	if (Text_ClueLocation)
	{
		Text_ClueLocation->SetText(DisplayedClueDayDefinition->NotebookLocation);
	}
	if (Text_ClueMarginNote)
	{
		Text_ClueMarginNote->SetText(DisplayedClueDayDefinition->NotebookMarginNote);
	}
	if (Image_ClueDay)
	{
		Image_ClueDay->SetBrushFromTexture(DisplayedClueDayDefinition->NotebookImage);
		Image_ClueDay->SetVisibility(
			DisplayedClueDayDefinition->NotebookImage
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}

	BuildClueRecordList();
	RefreshClueComparisonResult();
	return true;
}

void UPlayerNotebookWidget::BuildClueRecordList()
{
	ReleaseGeneratedClueItems();
	if (!ScrollBox_ClueRecords)
	{
		return;
	}
	ScrollBox_ClueRecords->ClearChildren();
	if (!ClueRecordItemClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s cannot build clue records without ClueRecordItemClass."), *GetName());
		return;
	}

	UClueSubsystem* Clues = ResolveClueSubsystem();
	if (!Clues)
	{
		return;
	}
	for (const FCollectedClueRecord& Record : DisplayedClueRecords)
	{
		FClueDefinitionRow Definition;
		if (!Clues->FindClueDefinition(Record.ClueID, Definition))
		{
			continue;
		}
		UClueRecordItemWidget* Item = CreateWidget<UClueRecordItemWidget>(this, ClueRecordItemClass);
		if (!Item)
		{
			continue;
		}
		Item->SetNotebookOwner(this);
		Item->ConfigureClueRecord(Record, Definition, IsCluePageInteractive());
		ScrollBox_ClueRecords->AddChild(Item);
		GeneratedClueItems.Add(Item);
	}
}

bool UPlayerNotebookWidget::SelectClue(const FName ClueID)
{
	if (!IsCluePageInteractive() || ClueID.IsNone() || !FindDisplayedClueRecord(ClueID))
	{
		return false;
	}
	if (FirstSelectedClueID.IsNone())
	{
		ClearClueInferenceTimer();
		FirstSelectedClueID = ClueID;
		ClueComparisonState = EClueComparisonState::AwaitingSecondClue;
		bShowingClueInferenceResult = false;
		ClueComparisonResultText = FText::GetEmpty();
		ClueInferenceText = FText::GetEmpty();
		ClueInvestigationDirection = FText::GetEmpty();
		ClueComparisonPairText = FText::Format(
			LOCTEXT("ChooseSecondClue", "【{0}】 × 请选择另一条记录"),
			ResolveDisplayedClueTitle(ClueID));
		SetGeneratedClueSelection(FirstSelectedClueID);
		RefreshClueComparisonResult();
		return true;
	}
	if (FirstSelectedClueID == ClueID)
	{
		return false;
	}

	SecondSelectedClueID = ClueID;
	SetGeneratedClueSelection(SecondSelectedClueID);
	return CompareSelectedClues();
}

bool UPlayerNotebookWidget::CompareSelectedClues()
{
	const FCollectedClueRecord* FirstRecord = FindDisplayedClueRecord(FirstSelectedClueID);
	const FCollectedClueRecord* SecondRecord = FindDisplayedClueRecord(SecondSelectedClueID);
	if (!IsCluePageInteractive() || !DisplayedClueDayDefinition || !FirstRecord || !SecondRecord
		|| FirstRecord->AcquiredDay != DisplayedClueDayDefinition->DayNumber
		|| SecondRecord->AcquiredDay != DisplayedClueDayDefinition->DayNumber)
	{
		return false;
	}

	UClueSubsystem* Clues = ResolveClueSubsystem();
	if (!Clues)
	{
		return false;
	}
	ClueComparisonPairText = FText::Format(
		LOCTEXT("ComparedCluePair", "【{0}】 × 【{1}】"),
		ResolveDisplayedClueTitle(FirstSelectedClueID),
		ResolveDisplayedClueTitle(SecondSelectedClueID));
	bShowingClueInferenceResult = false;
	for (UCommissionDefinition* Commission : DisplayedClueDayDefinition->NotebookCommissions)
	{
		if (!IsValid(Commission))
		{
			continue;
		}
		for (const FCommissionLeadDefinition& Lead : Commission->Leads)
		{
			const bool bMatches =
				(Lead.FirstClueID == FirstSelectedClueID && Lead.SecondClueID == SecondSelectedClueID)
				|| (Lead.FirstClueID == SecondSelectedClueID && Lead.SecondClueID == FirstSelectedClueID);
			if (!bMatches)
			{
				continue;
			}

			FName UnlockedLeadID;
			if (Clues->TryUnlockLeadFromPair(
				Commission,
				FirstSelectedClueID,
				SecondSelectedClueID,
				DisplayedClueDayDefinition->DayNumber,
				UnlockedLeadID))
			{
				ClueComparisonState = EClueComparisonState::Succeeded;
				ClueComparisonResultText = Lead.MarginNote;
				ClueInferenceText = Lead.MarginNote;
				ClueInvestigationDirection = Lead.InvestigationText;
				ClearClueSelection();
				RefreshClueComparisonResult();
				ScheduleClueInferenceResult();
				return true;
			}
		}
	}

	ClueComparisonState = EClueComparisonState::Failed;
	ClueComparisonResultText = LOCTEXT("NoClueConnection", "暂时看不出它们之间有什么联系");
	ClueInferenceText = FText::GetEmpty();
	ClueInvestigationDirection = FText::GetEmpty();
	ClearClueSelection();
	RefreshClueComparisonResult();
	return true;
}

bool UPlayerNotebookWidget::IsCluePageInteractive() const
{
	const UDailyWritingSubsystem* Writing = ResolveDailyWritingSubsystem();
	return DisplayedClueDayDefinition && Writing
		&& Writing->GetCurrentDay() == DisplayedClueDayDefinition->DayNumber
		&& !Writing->HasSubmittedDay(DisplayedClueDayDefinition->DayNumber);
}

void UPlayerNotebookWidget::ClearClueSelection()
{
	FirstSelectedClueID = NAME_None;
	SecondSelectedClueID = NAME_None;
	SetGeneratedClueSelection(NAME_None);
}

void UPlayerNotebookWidget::RefreshClueComparisonResult()
{
	const bool bShowPrompt = ClueComparisonState == EClueComparisonState::AwaitingSecondClue
		|| ClueComparisonState == EClueComparisonState::Failed
		|| (ClueComparisonState == EClueComparisonState::Succeeded && !bShowingClueInferenceResult);
	const bool bShowInference = ClueComparisonState == EClueComparisonState::Succeeded
		&& bShowingClueInferenceResult;
	if (Panel_ClueComparePrompt)
	{
		Panel_ClueComparePrompt->SetVisibility(
			bShowPrompt ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Text_ClueComparePrompt)
	{
		const FText LegacyPromptText = ClueComparisonResultText.IsEmpty()
			? ClueComparisonPairText
			: FText::Format(
				LOCTEXT("LegacyClueComparisonFeedback", "{0}\n{1}"),
				ClueComparisonPairText,
				ClueComparisonResultText);
		Text_ClueComparePrompt->SetText(LegacyPromptText);
	}
	if (Text_ClueComparePair)
	{
		Text_ClueComparePair->SetText(ClueComparisonPairText);
	}
	if (Text_ClueCompareResult)
	{
		Text_ClueCompareResult->SetText(ClueComparisonResultText);
	}
	if (Panel_ClueInference)
	{
		Panel_ClueInference->SetVisibility(
			bShowInference ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Text_ClueInference)
	{
		Text_ClueInference->SetText(ClueInferenceText);
	}
	if (Text_ClueInvestigationDirection)
	{
		Text_ClueInvestigationDirection->SetText(ClueInvestigationDirection);
	}
	for (UClueRecordItemWidget* Item : GeneratedClueItems)
	{
		if (Item)
		{
			Item->SetClueInteractive(IsCluePageInteractive());
		}
	}
}

void UPlayerNotebookWidget::ShowClueInferenceResult()
{
	if (ClueComparisonState != EClueComparisonState::Succeeded)
	{
		return;
	}
	ClearClueInferenceTimer();
	bShowingClueInferenceResult = true;
	RefreshClueComparisonResult();
}

void UPlayerNotebookWidget::ScheduleClueInferenceResult()
{
	ClearClueInferenceTimer();
	if (ClueSuccessFeedbackDuration <= 0.0f)
	{
		ShowClueInferenceResult();
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ClueInferenceTimerHandle,
			this,
			&ThisClass::ShowClueInferenceResult,
			ClueSuccessFeedbackDuration,
			false);
	}
}

void UPlayerNotebookWidget::ClearClueInferenceTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ClueInferenceTimerHandle);
	}
	ClueInferenceTimerHandle.Invalidate();
}

FText UPlayerNotebookWidget::ResolveDisplayedClueTitle(const FName ClueID) const
{
	FClueDefinitionRow Definition;
	if (UClueSubsystem* Clues = ResolveClueSubsystem();
		Clues && Clues->FindClueDefinition(ClueID, Definition))
	{
		return Definition.Title;
	}
	return FText::FromName(ClueID);
}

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
	if (const UDailyWritingSubsystem* Writing = ResolveDailyWritingSubsystem();
		Writing && Writing->GetCurrentDay() > 0)
	{
		BuildCluePage(Writing->GetCurrentDay());
	}
	ActivateModalPresentation(Cast<ADispatchPlayerController>(GetOwningPlayer()));
}

void UPlayerNotebookWidget::NativeDestruct()
{
	ClearClueInferenceTimer();
	if (Button_ItemAction)
	{
		Button_ItemAction->OnClicked.RemoveDynamic(
			this,
			&ThisClass::HandleItemActionClicked);
	}
	ReleaseGeneratedInventorySlots();
	ReleaseGeneratedClueItems();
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

void UPlayerNotebookWidget::ReleaseGeneratedClueItems()
{
	for (UClueRecordItemWidget* Item : GeneratedClueItems)
	{
		if (Item)
		{
			Item->SetNotebookOwner(nullptr);
		}
	}
	GeneratedClueItems.Reset();
}

UClueSubsystem* UPlayerNotebookWidget::ResolveClueSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (ClueSubsystemForTesting)
	{
		return ClueSubsystemForTesting;
	}
#endif
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UClueSubsystem>() : nullptr;
}

UDailyWritingSubsystem* UPlayerNotebookWidget::ResolveDailyWritingSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (DailyWritingSubsystemForTesting)
	{
		return DailyWritingSubsystemForTesting;
	}
#endif
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UDailyWritingSubsystem>() : nullptr;
}

const FCollectedClueRecord* UPlayerNotebookWidget::FindDisplayedClueRecord(const FName ClueID) const
{
	return DisplayedClueRecords.FindByPredicate([ClueID](const FCollectedClueRecord& Record)
	{
		return Record.ClueID == ClueID;
	});
}

void UPlayerNotebookWidget::SetGeneratedClueSelection(const FName SelectedClueID)
{
	for (UClueRecordItemWidget* Item : GeneratedClueItems)
	{
		if (Item)
		{
			Item->SetClueSelected(!SelectedClueID.IsNone() && Item->GetClueID() == SelectedClueID);
		}
	}
}

#if WITH_DEV_AUTOMATION_TESTS
void UPlayerNotebookWidget::SetCluePageDependenciesForTesting(
	UClueSubsystem* InClues,
	UDailyWritingSubsystem* InWriting)
{
	ClueSubsystemForTesting = InClues;
	DailyWritingSubsystemForTesting = InWriting;
}
#endif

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

#undef LOCTEXT_NAMESPACE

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
