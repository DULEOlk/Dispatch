#include "Widget/PlayerNotebookWidget.h"
#include "NotebookPageTextLayout.h"
#include "CommissionIllustrationLayout.h"
#include "NotebookHeadingLayout.h"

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
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Controller/DispatchPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Layout/WidgetPath.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Widget/ClueRecordItemWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/InventorySlotWidget.h"
#include "Widget/LetterWidgetBase.h"
#include "Writing/DailyWritingSubsystem.h"

#define LOCTEXT_NAMESPACE "PlayerNotebookWidget"

namespace
{
constexpr int32 SimpleClueTestDay = 9999;
const FName SimpleClueTestA(TEXT("Clue.NotebookTest.A"));
const FName SimpleClueTestB(TEXT("Clue.NotebookTest.B"));
const FName SimpleClueTestC(TEXT("Clue.NotebookTest.C"));
const FName SimpleClueTestD(TEXT("Clue.NotebookTest.D"));
constexpr float NotebookTabDrawoutSourceWidth = 268.0f;
constexpr float NotebookTabOriginalSourceWidth = 256.0f;
constexpr float NotebookTabFixedRootInsetPixels = 12.0f;
void UpdateDetailWatermark(UPlayerNotebookWidget* Notebook,bool bHasContent)
{
    if(auto* Image=Cast<UImage>(Notebook->GetWidgetFromName(TEXT("Image_DecorPageRosetteRight"))))
        Image->SetRenderOpacity(bHasContent?.25f:1.f);
}
}

float UPlayerNotebookWidget::ResolveQuestTabBodyOffset(
	const bool bSelected,
	const bool bHovered,
	const bool bPressed)
{
	if (bPressed)
	{
		return -3.0f;
	}
	if (bHovered)
	{
		return -8.0f;
	}
	return bSelected ? -3.0f : 0.0f;
}

float UPlayerNotebookWidget::ResolveQuestTabBodyScale(
	const bool bSelected,
	const bool bHovered,
	const bool bPressed)
{
	return 1.0f;
}

void UPlayerNotebookWidget::InitializeNotebookTabInteraction()
{
	BindNotebookTabInteraction();
}

void UPlayerNotebookWidget::InitializeCommissionFilterInteraction()
{
	BindCommissionFilterButtons();
}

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

	if (UDailyWritingSubsystem* Writing = ResolveDailyWritingSubsystem())
	{
		if (UDayDefinition* ActiveDayDefinition = Writing->GetActiveDayDefinition();
			IsValid(ActiveDayDefinition) && ActiveDayDefinition->DayNumber == Day)
		{
			DisplayedClueDayDefinition = ActiveDayDefinition;
		}
	}
	for (UDayDefinition* Definition : NotebookDayDefinitions)
	{
		if (!DisplayedClueDayDefinition && IsValid(Definition) && Definition->DayNumber == Day)
		{
			DisplayedClueDayDefinition = Definition;
			break;
		}
	}
	if (!DisplayedClueDayDefinition && bSimpleClueTestActive && IsValid(SimpleClueTestDayDefinition)
		&& SimpleClueTestDayDefinition->DayNumber == Day)
	{
		DisplayedClueDayDefinition = SimpleClueTestDayDefinition;
	}
	if (!DisplayedClueDayDefinition)
	{
		RefreshClueComparisonResult();
		return false;
	}

	if (bSimpleClueTestActive && DisplayedClueDayDefinition == SimpleClueTestDayDefinition)
	{
		AddSimpleClueTestRecord(SimpleClueTestA);
		AddSimpleClueTestRecord(SimpleClueTestB);
		AddSimpleClueTestRecord(SimpleClueTestD);
		if (bSimpleClueTestGeneratedC)
		{
			AddSimpleClueTestRecord(SimpleClueTestC);
		}
	}
	else if (UClueSubsystem* Clues = ResolveClueSubsystem())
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

	for (const FCollectedClueRecord& Record : DisplayedClueRecords)
	{
		FClueDefinitionRow Definition;
		if (!FindDisplayedClueDefinition(Record.ClueID, Definition))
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

	ClueComparisonPairText = FText::Format(
		LOCTEXT("ComparedCluePair", "【{0}】 × 【{1}】"),
		ResolveDisplayedClueTitle(FirstSelectedClueID),
		ResolveDisplayedClueTitle(SecondSelectedClueID));
	bShowingClueInferenceResult = false;
	if (TryCompleteSimpleClueTestPair())
	{
		return true;
	}
	if (bSimpleClueTestActive && DisplayedClueDayDefinition == SimpleClueTestDayDefinition)
	{
		ClueComparisonState = EClueComparisonState::Failed;
		ClueComparisonResultText = LOCTEXT("NoSimpleClueConnection", "暂时看不出它们之间有什么联系");
		ClueInferenceText = FText::GetEmpty();
		ClueInvestigationDirection = FText::GetEmpty();
		ClearClueSelection();
		RefreshClueComparisonResult();
		ScheduleClueFeedbackDismissal(ClueFailureFeedbackDuration);
		return true;
	}

	UClueSubsystem* Clues = ResolveClueSubsystem();
	if (!Clues)
	{
		return false;
	}
	UInferenceDefinition* Inference = nullptr;
	if (Clues->TryUnlockInferenceFromPair(
		FirstSelectedClueID,
		SecondSelectedClueID,
		DisplayedClueDayDefinition->DayNumber,
		Inference))
	{
		ClueComparisonState = EClueComparisonState::Succeeded;
		ClueComparisonResultText = Inference->MarginNote;
		ClueInferenceText = Inference->InferenceText.IsEmpty()
			? Inference->MarginNote
			: Inference->InferenceText;
		ClueInvestigationDirection = Inference->InvestigationDirection;
		ClearClueSelection();
		RefreshClueComparisonResult();
		ScheduleClueInferenceResult();
		return true;
	}
	TArray<UCommissionDefinition*> NotebookCommissions;
	DisplayedClueDayDefinition->GetResolvedNotebookCommissions(NotebookCommissions);
	for (UCommissionDefinition* Commission : NotebookCommissions)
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
	ScheduleClueFeedbackDismissal(ClueFailureFeedbackDuration);
	return true;
}

bool UPlayerNotebookWidget::IsCluePageInteractive() const
{
	if (bSimpleClueTestActive && DisplayedClueDayDefinition == SimpleClueTestDayDefinition)
	{
		return true;
	}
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

FReply UPlayerNotebookWidget::NativeOnPreviewMouseButtonDown(
	const FGeometry& InGeometry,
	const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton
		&& ClueComparisonState == EClueComparisonState::AwaitingSecondClue)
	{
		const FWidgetPath* EventPath = InMouseEvent.GetEventPath();
		const bool bClickedClueItem = EventPath && GeneratedClueItems.ContainsByPredicate(
			[EventPath](const UClueRecordItemWidget* Item)
			{
				const TSharedPtr<SWidget> CachedWidget = IsValid(Item)
					? Item->GetCachedWidget()
					: nullptr;
				return CachedWidget.IsValid() && EventPath->ContainsWidget(CachedWidget.Get());
			});
		if (!bClickedClueItem)
		{
			DismissClueFeedback();
		}
	}

	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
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
		if (Text_ClueComparePair && Text_ClueCompareResult)
		{
			Text_ClueComparePrompt->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			const FText CompatibilityText = Text_ClueComparePair
				? ClueComparisonResultText
				: Text_ClueCompareResult || ClueComparisonResultText.IsEmpty()
					? ClueComparisonPairText
					: FText::Format(
						LOCTEXT("LegacyClueComparisonFeedback", "{0}\n{1}"),
						ClueComparisonPairText,
						ClueComparisonResultText);
			Text_ClueComparePrompt->SetText(CompatibilityText);
			Text_ClueComparePrompt->SetVisibility(
				CompatibilityText.IsEmpty()
					? ESlateVisibility::Collapsed
					: ESlateVisibility::HitTestInvisible);
		}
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
	ScheduleClueFeedbackDismissal(ClueInferenceFeedbackDuration);
}

bool UPlayerNotebookWidget::StartSimpleClueTest()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	SimpleClueTestDefinitions.Reset();
	auto AddDefinition = [this](const FName ClueID, const FText& Title, const FText& Description)
	{
		FClueDefinitionRow Definition;
		Definition.Title = Title;
		Definition.Description = Description;
		SimpleClueTestDefinitions.Add(ClueID, MoveTemp(Definition));
	};
	AddDefinition(SimpleClueTestA,
		LOCTEXT("SimpleClueTestATitle", "测试线索 A"),
		LOCTEXT("SimpleClueTestADescription", "它可以与测试线索 B 组成新的线索。"));
	AddDefinition(SimpleClueTestB,
		LOCTEXT("SimpleClueTestBTitle", "测试线索 B"),
		LOCTEXT("SimpleClueTestBDescription", "它可以与测试线索 A 组成新的线索。"));
	AddDefinition(SimpleClueTestC,
		LOCTEXT("SimpleClueTestCTitle", "测试线索 C"),
		LOCTEXT("SimpleClueTestCDescription", "这是由测试线索 A 与 B 成功组合后生成的记录。"));
	AddDefinition(SimpleClueTestD,
		LOCTEXT("SimpleClueTestDTitle", "测试线索 D"),
		LOCTEXT("SimpleClueTestDDescription", "这是一条独立线索，没有有效组合。"));

	SimpleClueTestDayDefinition = NewObject<UDayDefinition>(this);
	SimpleClueTestDayDefinition->DayNumber = SimpleClueTestDay;
	SimpleClueTestDayDefinition->DayTitle = LOCTEXT("SimpleClueTestDayTitle", "线索组合测试");
	SimpleClueTestDayDefinition->NotebookLocation = LOCTEXT("SimpleClueTestLocation", "独立功能测试");
	SimpleClueTestDayDefinition->NotebookMarginNote =
		LOCTEXT("SimpleClueTestMarginNote", "A 与 B 可以生成 C；D 没有组合。测试数据不会进入正式剧情。");

	bSimpleClueTestActive = true;
	bSimpleClueTestGeneratedC = false;
	return BuildCluePage(SimpleClueTestDay);
#endif
}

void UPlayerNotebookWidget::AddSimpleClueTestRecord(const FName ClueID)
{
	if (ClueID.IsNone() || FindDisplayedClueRecord(ClueID))
	{
		return;
	}
	FCollectedClueRecord Record;
	Record.ClueID = ClueID;
	Record.AcquiredDay = SimpleClueTestDay;
	Record.SourceID = TEXT("Debug.SimpleClueTest");
	DisplayedClueRecords.Add(Record);
	DisplayedClueRecords.Sort([](const FCollectedClueRecord& A, const FCollectedClueRecord& B)
	{
		return A.ClueID.LexicalLess(B.ClueID);
	});
}

bool UPlayerNotebookWidget::TryCompleteSimpleClueTestPair()
{
	if (!bSimpleClueTestActive || DisplayedClueDayDefinition != SimpleClueTestDayDefinition)
	{
		return false;
	}
	const bool bMatches =
		(FirstSelectedClueID == SimpleClueTestA && SecondSelectedClueID == SimpleClueTestB)
		|| (FirstSelectedClueID == SimpleClueTestB && SecondSelectedClueID == SimpleClueTestA);
	if (!bMatches)
	{
		return false;
	}

	ClueComparisonState = EClueComparisonState::Succeeded;
	ClueComparisonResultText = LOCTEXT("SimpleClueTestSuccess", "A 与 B 存在关联，已生成测试线索 C。");
	ClueInferenceText = ClueComparisonResultText;
	ClueInvestigationDirection =
		LOCTEXT("SimpleClueTestDirection", "测试完成；不会解锁每日撰写选项或其他剧情内容。");
	bSimpleClueTestGeneratedC = true;
	AddSimpleClueTestRecord(SimpleClueTestC);
	ClearClueSelection();
	BuildClueRecordList();
	RefreshClueComparisonResult();
	ScheduleClueInferenceResult();
	return true;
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

void UPlayerNotebookWidget::ScheduleClueFeedbackDismissal(const float Duration)
{
	ClearClueInferenceTimer();
	if (Duration <= 0.0f)
	{
		DismissClueFeedback();
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ClueInferenceTimerHandle,
			this,
			&ThisClass::DismissClueFeedback,
			Duration,
			false);
	}
}

void UPlayerNotebookWidget::DismissClueFeedback()
{
	ClearClueInferenceTimer();
	ClueComparisonState = EClueComparisonState::None;
	ClueComparisonPairText = FText::GetEmpty();
	ClueComparisonResultText = FText::GetEmpty();
	ClueInferenceText = FText::GetEmpty();
	ClueInvestigationDirection = FText::GetEmpty();
	bShowingClueInferenceResult = false;
	ClearClueSelection();
	RefreshClueComparisonResult();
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
	if (FindDisplayedClueDefinition(ClueID, Definition))
	{
		return Definition.Title;
	}
	return FText::FromName(ClueID);
}

bool UPlayerNotebookWidget::FindDisplayedClueDefinition(
	const FName ClueID,
	FClueDefinitionRow& OutDefinition) const
{
	if (bSimpleClueTestActive && DisplayedClueDayDefinition == SimpleClueTestDayDefinition)
	{
		if (const FClueDefinitionRow* Definition = SimpleClueTestDefinitions.Find(ClueID))
		{
			OutDefinition = *Definition;
			return true;
		}
	}
	if (UClueSubsystem* Clues = ResolveClueSubsystem())
	{
		return Clues->FindClueDefinition(ClueID, OutDefinition);
	}
	return false;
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
	InitializeNotebookTabInteraction();
	InitializeCommissionFilterInteraction();
	BindInventoryItemAction();
	RebuildInventoryGrid();
	#if !UE_BUILD_SHIPPING
	if (bEnableSimpleClueTestOnConstruct)
	{
		StartSimpleClueTest();
		return;
	}
	#endif
	if (const UDailyWritingSubsystem* Writing = ResolveDailyWritingSubsystem();
		Writing && Writing->GetCurrentDay() > 0)
	{
		BuildCluePage(Writing->GetCurrentDay());
	}
	ActivateModalPresentation(Cast<ADispatchPlayerController>(GetOwningPlayer()));
	BindCommissionRecordSources();
	RefreshCommissionRecords();
}

void UPlayerNotebookWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
    UpdateDetailWatermark(this,Panel_QuestDetailContent && Panel_QuestDetailContent->GetVisibility()!=ESlateVisibility::Collapsed
        && Panel_QuestDetailContent->GetVisibility()!=ESlateVisibility::Hidden);

	InitializeCommissionFilterInteraction();
	ResolveNotebookTabBindings();
	ConfigureNotebookTabAppearance();
	ConfigureNotebookTabDrawoutLayouts();
}

void UPlayerNotebookWidget::NativeDestruct()
{
    UnbindCommissionRecordSources();
    CloseQuestDispatchPage();
	UnbindCommissionFilterButtons();
	UnbindNotebookTabInteraction();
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

void UPlayerNotebookWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
    if(!OpenDispatchPage && Panel_QuestDetailContent && Panel_QuestDetailContent->IsVisible())
        AlignNotebookHeading(WidgetTree,Text_Title);

	auto TickTabBody = [InDeltaTime](
		UImage* BodyImage,
		const bool bPressed,
		float& CurrentOffsetX,
		const float TargetOffsetX,
		float& CurrentScale,
		const float TargetScale)
	{
		if (!BodyImage)
		{
			return;
		}

		const float MovementSpeed = bPressed ? 60.0f : 30.0f;
		CurrentOffsetX = FMath::FInterpConstantTo(
			CurrentOffsetX,
			TargetOffsetX,
			InDeltaTime,
			MovementSpeed);
		CurrentScale = FMath::FInterpConstantTo(
			CurrentScale,
			TargetScale,
			InDeltaTime,
			0.5f);
	};

	TickTabBody(
		QuestTabBodyImage,
		bQuestTabPressed,
		QuestTabBodyCurrentOffsetX,
		QuestTabBodyTargetOffsetX,
		QuestTabBodyCurrentScale,
		QuestTabBodyTargetScale);
	TickTabBody(
		BagTabBodyImage,
		bBagTabPressed,
		BagTabBodyCurrentOffsetX,
		BagTabBodyTargetOffsetX,
		BagTabBodyCurrentScale,
		BagTabBodyTargetScale);
	TickTabBody(
		ClueTabBodyImage,
		bClueTabPressed,
		ClueTabBodyCurrentOffsetX,
		ClueTabBodyTargetOffsetX,
		ClueTabBodyCurrentScale,
		ClueTabBodyTargetScale);
	ApplyNotebookTabBodyTransforms();
	UpdateCommissionFilterLabelColors(InDeltaTime);
}

void UPlayerNotebookWidget::ResolveNotebookTabBindings()
{
	if (!WidgetTree)
	{
		return;
	}

	QuestTabButton = Cast<UButton>(WidgetTree->FindWidget(TEXT("Button_TabQuest")));
	BagTabButton = Cast<UButton>(WidgetTree->FindWidget(TEXT("Button_TabBag")));
	ClueTabButton = Cast<UButton>(WidgetTree->FindWidget(TEXT("Button_TabClue")));
	QuestTabBodyImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_Body")));
	QuestTabFixedRootImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_FixedRoot")));
	BagTabBodyImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_Body01")));
	BagTabFixedRootImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_FixedRoot01")));
	ClueTabBodyImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_Body02")));
	ClueTabFixedRootImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_FixedRoot02")));
	PageSwitcher = Cast<UWidgetSwitcher>(WidgetTree->FindWidget(TEXT("WidgetSwitcher_Page")));
}

void UPlayerNotebookWidget::BindNotebookTabInteraction()
{
	UnbindNotebookTabInteraction();
	ResolveNotebookTabBindings();
	if (!QuestTabButton || !QuestTabBodyImage || !QuestTabFixedRootImage)
	{
		return;
	}
	if (!BagTabButton || !ClueTabButton)
	{
		return;
	}
	if (!BagTabBodyImage || !BagTabFixedRootImage)
	{
		return;
	}
	if (!ClueTabBodyImage || !ClueTabFixedRootImage)
	{
		return;
	}

	QuestTabButton->OnHovered.AddDynamic(this, &ThisClass::HandleQuestTabHovered);
	QuestTabButton->OnUnhovered.AddDynamic(this, &ThisClass::HandleQuestTabUnhovered);
	QuestTabButton->OnPressed.AddDynamic(this, &ThisClass::HandleQuestTabPressed);
	QuestTabButton->OnReleased.AddDynamic(this, &ThisClass::HandleQuestTabReleased);
	QuestTabButton->OnClicked.AddDynamic(this, &ThisClass::HandleQuestTabClicked);
	if (BagTabButton)
	{
		BagTabButton->OnHovered.AddDynamic(this, &ThisClass::HandleBagTabHovered);
		BagTabButton->OnUnhovered.AddDynamic(this, &ThisClass::HandleBagTabUnhovered);
		BagTabButton->OnPressed.AddDynamic(this, &ThisClass::HandleBagTabPressed);
		BagTabButton->OnReleased.AddDynamic(this, &ThisClass::HandleBagTabReleased);
		BagTabButton->OnClicked.AddDynamic(this, &ThisClass::HandleBagTabClicked);
	}
	if (ClueTabButton)
	{
		ClueTabButton->OnHovered.AddDynamic(this, &ThisClass::HandleClueTabHovered);
		ClueTabButton->OnUnhovered.AddDynamic(this, &ThisClass::HandleClueTabUnhovered);
		ClueTabButton->OnPressed.AddDynamic(this, &ThisClass::HandleClueTabPressed);
		ClueTabButton->OnReleased.AddDynamic(this, &ThisClass::HandleClueTabReleased);
		ClueTabButton->OnClicked.AddDynamic(this, &ThisClass::HandleClueTabClicked);
	}

	bQuestTabInteractionBound = true;
	bQuestTabSelected = !PageSwitcher || PageSwitcher->GetActiveWidgetIndex() == 0;
	bBagTabSelected = PageSwitcher && PageSwitcher->GetActiveWidgetIndex() == 1;
	bClueTabSelected = PageSwitcher && PageSwitcher->GetActiveWidgetIndex() == 2;
	QuestTabBodyBaseTranslation = QuestTabBodyImage->GetRenderTransform().Translation - FVector2D(QuestTabBodyCurrentOffsetX, 0.0f);
	const float SafeCurrentScale = FMath::IsNearlyZero(QuestTabBodyCurrentScale)
		? 1.0f
		: QuestTabBodyCurrentScale;
	QuestTabBodyBaseScale = QuestTabBodyImage->GetRenderTransform().Scale / SafeCurrentScale;
	BagTabBodyBaseTranslation = BagTabBodyImage->GetRenderTransform().Translation - FVector2D(BagTabBodyCurrentOffsetX, 0.0f);
	const float SafeBagScale = FMath::IsNearlyZero(BagTabBodyCurrentScale)
		? 1.0f
		: BagTabBodyCurrentScale;
	BagTabBodyBaseScale = BagTabBodyImage->GetRenderTransform().Scale / SafeBagScale;
	ClueTabBodyBaseTranslation = ClueTabBodyImage->GetRenderTransform().Translation - FVector2D(ClueTabBodyCurrentOffsetX, 0.0f);
	const float SafeClueScale = FMath::IsNearlyZero(ClueTabBodyCurrentScale)
		? 1.0f
		: ClueTabBodyCurrentScale;
	ClueTabBodyBaseScale = ClueTabBodyImage->GetRenderTransform().Scale / SafeClueScale;
	ConfigureNotebookTabAppearance();
	ConfigureNotebookTabDrawoutLayouts();
	UpdateNotebookTabTargets();
	QuestTabBodyCurrentOffsetX = QuestTabBodyTargetOffsetX;
	QuestTabBodyCurrentScale = QuestTabBodyTargetScale;
	BagTabBodyCurrentOffsetX = BagTabBodyTargetOffsetX;
	BagTabBodyCurrentScale = BagTabBodyTargetScale;
	ClueTabBodyCurrentOffsetX = ClueTabBodyTargetOffsetX;
	ClueTabBodyCurrentScale = ClueTabBodyTargetScale;
	ApplyNotebookTabBodyTransforms();
}

void UPlayerNotebookWidget::UnbindNotebookTabInteraction()
{
	if (QuestTabButton)
	{
		QuestTabButton->OnHovered.RemoveDynamic(this, &ThisClass::HandleQuestTabHovered);
		QuestTabButton->OnUnhovered.RemoveDynamic(this, &ThisClass::HandleQuestTabUnhovered);
		QuestTabButton->OnPressed.RemoveDynamic(this, &ThisClass::HandleQuestTabPressed);
		QuestTabButton->OnReleased.RemoveDynamic(this, &ThisClass::HandleQuestTabReleased);
		QuestTabButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleQuestTabClicked);
	}
	if (BagTabButton)
	{
		BagTabButton->OnHovered.RemoveDynamic(this, &ThisClass::HandleBagTabHovered);
		BagTabButton->OnUnhovered.RemoveDynamic(this, &ThisClass::HandleBagTabUnhovered);
		BagTabButton->OnPressed.RemoveDynamic(this, &ThisClass::HandleBagTabPressed);
		BagTabButton->OnReleased.RemoveDynamic(this, &ThisClass::HandleBagTabReleased);
		BagTabButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleBagTabClicked);
	}
	if (ClueTabButton)
	{
		ClueTabButton->OnHovered.RemoveDynamic(this, &ThisClass::HandleClueTabHovered);
		ClueTabButton->OnUnhovered.RemoveDynamic(this, &ThisClass::HandleClueTabUnhovered);
		ClueTabButton->OnPressed.RemoveDynamic(this, &ThisClass::HandleClueTabPressed);
		ClueTabButton->OnReleased.RemoveDynamic(this, &ThisClass::HandleClueTabReleased);
		ClueTabButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleClueTabClicked);
	}
	bQuestTabInteractionBound = false;
}

void UPlayerNotebookWidget::ConfigureNotebookTabAppearance()
{
	FSlateBrush NoDrawBrush;
	NoDrawBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
	auto ConfigureTab = [&NoDrawBrush](UButton* Button, UImage* BodyImage, UImage* FixedRootImage)
	{
		if (!Button || !BodyImage || !FixedRootImage)
		{
			return;
		}
		FButtonStyle TransparentStyle = Button->GetStyle();
		TransparentStyle.SetNormal(NoDrawBrush);
		TransparentStyle.SetHovered(NoDrawBrush);
		TransparentStyle.SetPressed(NoDrawBrush);
		TransparentStyle.SetDisabled(NoDrawBrush);
		TransparentStyle.SetNormalPadding(FMargin(0.0f));
		TransparentStyle.SetPressedPadding(FMargin(0.0f));
		Button->SetStyle(TransparentStyle);
		Button->SetBackgroundColor(FLinearColor::Transparent);

		BodyImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		FixedRootImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		BodyImage->SetRenderTransformPivot(FVector2D(1.0f, 0.5f));
	};

	ConfigureTab(QuestTabButton, QuestTabBodyImage, QuestTabFixedRootImage);
	ConfigureTab(BagTabButton, BagTabBodyImage, BagTabFixedRootImage);
	ConfigureTab(ClueTabButton, ClueTabBodyImage, ClueTabFixedRootImage);

	if (UTexture2D* BagFixedRootTexture = LoadObject<UTexture2D>(
		nullptr,
		TEXT("/Game/UI/Inventory_UI/Tabs/T_NotebookTab_Inventory_Bronze_FixedRoot_UI256.T_NotebookTab_Inventory_Bronze_FixedRoot_UI256")))
	{
		if (BagTabFixedRootImage) BagTabFixedRootImage->SetBrushFromTexture(BagFixedRootTexture, false);
	}
	if (UTexture2D* ClueFixedRootTexture = LoadObject<UTexture2D>(
		nullptr,
		TEXT("/Game/UI/Inventory_UI/Tabs/T_NotebookTab_Clue_Silver_FixedRoot_UI256.T_NotebookTab_Clue_Silver_FixedRoot_UI256")))
	{
		if (ClueTabFixedRootImage) ClueTabFixedRootImage->SetBrushFromTexture(ClueFixedRootTexture, false);
	}
}

void UPlayerNotebookWidget::ConfigureNotebookTabDrawoutLayouts()
{
	const auto ConfigureTabLayout = [](UButton* Button, bool& bCaptured, FVector2D& BasePosition, FVector2D& BaseSize)
	{
		UCanvasPanelSlot* TabSlot = Cast<UCanvasPanelSlot>(Button ? Button->Slot : nullptr);
		if (!TabSlot)
		{
			return;
		}

		if (!bCaptured)
		{
			BasePosition = TabSlot->GetPosition();
			BaseSize = TabSlot->GetSize();
			bCaptured = true;
		}

		if (BaseSize.X <= 0.0f)
		{
			return;
		}

		const float DrawoutWidthScale = NotebookTabDrawoutSourceWidth / NotebookTabOriginalSourceWidth;
		const float RootInset = BaseSize.X * NotebookTabFixedRootInsetPixels / NotebookTabOriginalSourceWidth;
		TabSlot->SetSize(FVector2D(BaseSize.X * DrawoutWidthScale, BaseSize.Y));
		TabSlot->SetPosition(BasePosition - FVector2D(RootInset, 0.0f));
	};

	ConfigureTabLayout(QuestTabButton, bQuestTabDrawoutLayoutCaptured, QuestTabBaseSlotPosition, QuestTabBaseSlotSize);
	ConfigureTabLayout(BagTabButton, bBagTabDrawoutLayoutCaptured, BagTabBaseSlotPosition, BagTabBaseSlotSize);
	ConfigureTabLayout(ClueTabButton, bClueTabDrawoutLayoutCaptured, ClueTabBaseSlotPosition, ClueTabBaseSlotSize);
}

void UPlayerNotebookWidget::UpdateNotebookTabTargets()
{
	QuestTabBodyTargetOffsetX = ResolveQuestTabBodyOffset(
		bQuestTabSelected,
		bQuestTabHovered,
		bQuestTabPressed);
	QuestTabBodyTargetScale = ResolveQuestTabBodyScale(
		bQuestTabSelected,
		bQuestTabHovered,
		bQuestTabPressed);
	BagTabBodyTargetOffsetX = ResolveQuestTabBodyOffset(
		bBagTabSelected,
		bBagTabHovered,
		bBagTabPressed);
	BagTabBodyTargetScale = ResolveQuestTabBodyScale(
		bBagTabSelected,
		bBagTabHovered,
		bBagTabPressed);
	ClueTabBodyTargetOffsetX = ResolveQuestTabBodyOffset(
		bClueTabSelected,
		bClueTabHovered,
		bClueTabPressed);
	ClueTabBodyTargetScale = ResolveQuestTabBodyScale(
		bClueTabSelected,
		bClueTabHovered,
		bClueTabPressed);
}

void UPlayerNotebookWidget::ApplyNotebookTabBodyTransforms()
{
	if (QuestTabBodyImage)
	{
		QuestTabBodyImage->SetRenderTranslation(
			QuestTabBodyBaseTranslation + FVector2D(QuestTabBodyCurrentOffsetX, 0.0f));
		QuestTabBodyImage->SetRenderScale(
			QuestTabBodyBaseScale * QuestTabBodyCurrentScale);
	}
	if (BagTabBodyImage)
	{
		BagTabBodyImage->SetRenderTranslation(
			BagTabBodyBaseTranslation + FVector2D(BagTabBodyCurrentOffsetX, 0.0f));
		BagTabBodyImage->SetRenderScale(
			BagTabBodyBaseScale * BagTabBodyCurrentScale);
	}
	if (ClueTabBodyImage)
	{
		ClueTabBodyImage->SetRenderTranslation(
			ClueTabBodyBaseTranslation + FVector2D(ClueTabBodyCurrentOffsetX, 0.0f));
		ClueTabBodyImage->SetRenderScale(
			ClueTabBodyBaseScale * ClueTabBodyCurrentScale);
	}
}

void UPlayerNotebookWidget::HandleQuestTabHovered()
{
	bQuestTabHovered = true;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleQuestTabUnhovered()
{
	bQuestTabHovered = false;
	bQuestTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleQuestTabPressed()
{
	bQuestTabPressed = true;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleQuestTabReleased()
{
	bQuestTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleBagTabHovered()
{
	bBagTabHovered = true;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleBagTabUnhovered()
{
	bBagTabHovered = false;
	bBagTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleBagTabPressed()
{
	bBagTabPressed = true;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleBagTabReleased()
{
	bBagTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleClueTabHovered()
{
	bClueTabHovered = true;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleClueTabUnhovered()
{
	bClueTabHovered = false;
	bClueTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleClueTabPressed()
{
	bClueTabPressed = true;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleClueTabReleased()
{
	bClueTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleQuestTabClicked()
{
	bQuestTabSelected = true;
	bBagTabSelected = false;
	bClueTabSelected = false;
	bQuestTabPressed = false;
	bBagTabPressed = false;
	bClueTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleBagTabClicked()
{
	bQuestTabSelected = false;
	bBagTabSelected = true;
	bClueTabSelected = false;
	bQuestTabPressed = false;
	bBagTabPressed = false;
	bClueTabPressed = false;
	UpdateNotebookTabTargets();
}

void UPlayerNotebookWidget::HandleClueTabClicked()
{
	bQuestTabSelected = false;
	bBagTabSelected = false;
	bClueTabSelected = true;
	bQuestTabPressed = false;
	bBagTabPressed = false;
	bClueTabPressed = false;
	UpdateNotebookTabTargets();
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
    CloseQuestDispatchPage();
	for (auto It=QuestDispatchPresentations.CreateIterator();It;++It)
        if (!QuestArray.ContainsByPredicate([&](const FQuestInfo& Row){return Row.QuestID==It.Key();})) It.RemoveCurrent();
	BaseQuestRecords = QuestArray;
    AssociatedCommissionRecords.Reset();
    RefreshCommissionRecords();
}

void UPlayerNotebookWidget::RebuildFilteredQuestList()
{
	ClearQuestSelection();

	for (UQuestListItemWidget* QuestItem : RegisteredQuestItems)
	{
		if (QuestItem)
		{
			QuestItem->OnQuestItemClicked.RemoveDynamic(this, &ThisClass::HandleQuestItemClicked);
			QuestItem->OnQuestStatusTagClicked.RemoveDynamic(this, &ThisClass::HandleQuestStatusTagClicked);
		}
	}
	RegisteredQuestItems.Reset();

	if (!ScrollBox_QuestList)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s cannot build quests without ScrollBox_QuestList."), *GetName());
		return;
	}
	ScrollBox_QuestList->ClearChildren();
	ScrollBox_QuestList->SetScrollOffset(0.0f);

	if (!QuestListItemClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s cannot build quests without QuestListItemClass."), *GetName());
		return;
	}

	UCanvasPanelSlot* QuestViewportSlot = Cast<UCanvasPanelSlot>(ScrollBox_QuestList->Slot);
	float RequiredQuestViewportWidth = QuestViewportSlot ? QuestViewportSlot->GetSize().X : 0.f;
    TArray<FQuestInfo> DisplayRecords=QuestRecords;
    if(SelectedCommissionFilterIndex==1)
        DisplayRecords.StableSort([](const FQuestInfo& A,const FQuestInfo& B)
        {
            const bool ReadyA=A.NotebookStage==EQuestNotebookStage::Active && A.bAwaitingReport;
            const bool ReadyB=B.NotebookStage==EQuestNotebookStage::Active && B.bAwaitingReport;
            return ReadyA && !ReadyB;
        });
	for (const FQuestInfo& QuestData : DisplayRecords)
	{
		EQuestNotebookStage Stage = QuestData.NotebookStage;
		if (Stage == EQuestNotebookStage::Unspecified)
		{
			Stage = QuestData.QuestState == EQuestRuntimeState::Accepted
				? EQuestNotebookStage::Pending
				: QuestData.QuestState == EQuestRuntimeState::Sealed
					? EQuestNotebookStage::Completed
					: EQuestNotebookStage::Unspecified;
		}
		const EQuestNotebookStage SelectedStage =
			static_cast<EQuestNotebookStage>(SelectedCommissionFilterIndex + 1);
		if (Stage != SelectedStage)
		{
			continue;
		}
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
		RequiredQuestViewportWidth = FMath::Max(RequiredQuestViewportWidth, FMath::CeilToFloat(QuestItem->GetNotebookContentRightExtent() + 32.f));
		if (RegisterQuestItem(QuestItem))
		{
			if (UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(ScrollBox_QuestList->AddChild(QuestItem)))
			{
				// Keep the 616-wide row in place while reserving room for the outward-moving clasp.
				RowSlot->SetPadding(FMargin(16.f, ScrollBox_QuestList->GetChildrenCount() == 1 ? 8.f : 0.f, 48.f, 0.f));
				RowSlot->SetHorizontalAlignment(HAlign_Left);
				RowSlot->SetVerticalAlignment(VAlign_Top);
			}
		}
	}
	if (QuestViewportSlot)
		QuestViewportSlot->SetSize(FVector2D(RequiredQuestViewportWidth, QuestViewportSlot->GetSize().Y));
}

void UPlayerNotebookWidget::BindCommissionFilterButtons()
{
	static const FName Names[] = {
		TEXT("Button_CommissionPending"),
		TEXT("Button_CommissionActive"),
		TEXT("Button_CommissionCompleted")
	};
	static const FName FrameNames[] = {
		TEXT("Image_27"), TEXT("Image_CommissionActiveNormal"),
		TEXT("Image_CommissionCompletedNormal")
	};
	static const FName FillNames[] = {
		TEXT("Image_CommissionPendingFill"), TEXT("Image_CommissionActiveFill"),
		TEXT("Image_CommissionCompletedFill")
	};
	static const FName HoverNames[] = {
		TEXT("Image_CommissionPendingHover"), TEXT("Image_CommissionActiveHover"),
		TEXT("Image_CommissionCompletedHover")
	};
	static const FName PressedNames[] = {
		TEXT("Image_CommissionPendingPressed"), TEXT("Image_CommissionActivePressed"),
		TEXT("Image_CommissionCompletedPressed")
	};
	CommissionFilterButtons.Reset();
	CommissionFilterLabels.Reset();
	CommissionFilterFills.Reset();
	CommissionFilterFrames.Reset();
	CommissionFilterHoverImages.Reset();
	CommissionFilterPressedImages.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Button = Cast<UButton>(GetWidgetFromName(Names[Index]));
		CommissionFilterButtons.Add(Button);
		CommissionFilterLabels.Add(Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr);
		CommissionFilterFrames.Add(Cast<UImage>(GetWidgetFromName(FrameNames[Index])));
		CommissionFilterFills.Add(Cast<UImage>(GetWidgetFromName(FillNames[Index])));
		CommissionFilterHoverImages.Add(Cast<UImage>(GetWidgetFromName(HoverNames[Index])));
		CommissionFilterPressedImages.Add(Cast<UImage>(GetWidgetFromName(PressedNames[Index])));
		CommissionHoverBlend[Index] = 0.f;
		CommissionPressedBlend[Index] = 0.f;
	}
	if (!CommissionFilterButtons[0] || !CommissionFilterButtons[1] || !CommissionFilterButtons[2])
	{
		return;
	}
	CommissionFilterButtons[0]->OnClicked.RemoveDynamic(this, &ThisClass::HandleCommissionPendingClicked);
	CommissionFilterButtons[0]->OnClicked.AddDynamic(this, &ThisClass::HandleCommissionPendingClicked);
	CommissionFilterButtons[1]->OnClicked.RemoveDynamic(this, &ThisClass::HandleCommissionActiveClicked);
	CommissionFilterButtons[1]->OnClicked.AddDynamic(this, &ThisClass::HandleCommissionActiveClicked);
	CommissionFilterButtons[2]->OnClicked.RemoveDynamic(this, &ThisClass::HandleCommissionCompletedClicked);
	CommissionFilterButtons[2]->OnClicked.AddDynamic(this, &ThisClass::HandleCommissionCompletedClicked);
	UpdateCommissionFilterLabelColors(0.f);
}

void UPlayerNotebookWidget::UnbindCommissionFilterButtons()
{
	if (CommissionFilterButtons.Num() == 3)
	{
		if (CommissionFilterButtons[0]) CommissionFilterButtons[0]->OnClicked.RemoveDynamic(this, &ThisClass::HandleCommissionPendingClicked);
		if (CommissionFilterButtons[1]) CommissionFilterButtons[1]->OnClicked.RemoveDynamic(this, &ThisClass::HandleCommissionActiveClicked);
		if (CommissionFilterButtons[2]) CommissionFilterButtons[2]->OnClicked.RemoveDynamic(this, &ThisClass::HandleCommissionCompletedClicked);
	}
	CommissionFilterButtons.Reset();
	CommissionFilterLabels.Reset();
	CommissionFilterFills.Reset();
	CommissionFilterFrames.Reset();
	CommissionFilterHoverImages.Reset();
	CommissionFilterPressedImages.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		CommissionHoverBlend[Index] = 0.f;
		CommissionPressedBlend[Index] = 0.f;
	}
}

void UPlayerNotebookWidget::UpdateCommissionFilterLabelColors(const float DeltaTime)
{
	if (CommissionFilterButtons.Num() != 3 || CommissionFilterLabels.Num() != 3
		|| CommissionFilterFrames.Num() != 3 || CommissionFilterFills.Num() != 3
		|| CommissionFilterHoverImages.Num() != 3 || CommissionFilterPressedImages.Num() != 3)
	{
		return;
	}
	const FLinearColor DefaultColor(0.046f, 0.012f, 0.003f, 1.f);
	const FLinearColor HoverTextColor(0.22f, 0.035f, 0.012f, 1.f);
	const FLinearColor PressedTextColor(0.13f, 0.015f, 0.004f, 1.f);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Button = CommissionFilterButtons[Index];
		UTextBlock* Label = CommissionFilterLabels[Index];
		if (!Button || !Label)
		{
			continue;
		}
		const bool bPressed = Button->IsPressed();
		const bool bHovered = Button->IsHovered();
		const bool bEmphasized = bHovered || bPressed;
		CommissionHoverBlend[Index] = FMath::FInterpTo(CommissionHoverBlend[Index],
			bEmphasized ? 1.f : 0.f, DeltaTime, 5.f);
		CommissionPressedBlend[Index] = FMath::FInterpTo(CommissionPressedBlend[Index],
			bPressed ? 1.f : 0.f, DeltaTime, 6.f);
		if (FMath::Abs(CommissionHoverBlend[Index] - (bEmphasized ? 1.f : 0.f)) < 0.001f)
		{
			CommissionHoverBlend[Index] = bEmphasized ? 1.f : 0.f;
		}
		if (FMath::Abs(CommissionPressedBlend[Index] - (bPressed ? 1.f : 0.f)) < 0.001f)
		{
			CommissionPressedBlend[Index] = bPressed ? 1.f : 0.f;
		}
		if (UImage* Fill = CommissionFilterFills[Index])
		{
			const FLinearColor MaskColor(1.f, 1.f, 1.f, 0.22f);
			if (!Fill->GetColorAndOpacity().Equals(MaskColor))
			{
				Fill->SetColorAndOpacity(MaskColor);
			}
		}
		if (UImage* Frame = CommissionFilterFrames[Index])
		{
			const FLinearColor FrameColor(0.88f, 0.84f, 0.78f,
				(1.f - CommissionHoverBlend[Index]) * (1.f - CommissionPressedBlend[Index]));
			if (!Frame->GetColorAndOpacity().Equals(FrameColor))
			{
				Frame->SetColorAndOpacity(FrameColor);
			}
		}
		if (UImage* HoverImage = CommissionFilterHoverImages[Index])
		{
			const FLinearColor HoverColor(1.f, 1.f, 1.f,
				CommissionHoverBlend[Index] * (1.f - CommissionPressedBlend[Index]));
			if (!HoverImage->GetColorAndOpacity().Equals(HoverColor))
			{
				HoverImage->SetColorAndOpacity(HoverColor);
			}
		}
		if (UImage* PressedImage = CommissionFilterPressedImages[Index])
		{
			const FLinearColor PressedColor(1.f, 1.f, 1.f, CommissionPressedBlend[Index]);
			if (!PressedImage->GetColorAndOpacity().Equals(PressedColor))
			{
				PressedImage->SetColorAndOpacity(PressedColor);
			}
		}
		const FVector2D PressOffset(0.f, CommissionPressedBlend[Index]);
		if (!Label->GetRenderTransform().Translation.Equals(PressOffset))
		{
			Label->SetRenderTranslation(PressOffset);
		}
		const FLinearColor LabelColor = FMath::Lerp(
			FMath::Lerp(DefaultColor, HoverTextColor, CommissionHoverBlend[Index]),
			PressedTextColor, CommissionPressedBlend[Index]);
		if (!Label->GetColorAndOpacity().GetSpecifiedColor().Equals(LabelColor))
		{
			Label->SetColorAndOpacity(FSlateColor(LabelColor));
		}
	}
}

void UPlayerNotebookWidget::SelectCommissionFilter(const int32 FilterIndex)
{
	if (CommissionFilterButtons.Num() != 3 || FilterIndex < 0 || FilterIndex >= 3)
	{
		return;
	}
	SelectedCommissionFilterIndex = FilterIndex;
	RebuildFilteredQuestList();
}

void UPlayerNotebookWidget::HandleCommissionPendingClicked()
{
	SelectCommissionFilter(0);
}

void UPlayerNotebookWidget::HandleCommissionActiveClicked()
{
	SelectCommissionFilter(1);
}

void UPlayerNotebookWidget::HandleCommissionCompletedClicked()
{
	SelectCommissionFilter(2);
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
	QuestItem->OnQuestStatusTagClicked.RemoveDynamic(this, &ThisClass::HandleQuestStatusTagClicked);
	QuestItem->OnQuestStatusTagClicked.AddDynamic(this, &ThisClass::HandleQuestStatusTagClicked);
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
    if(Text_QuestSpecialRequirements)Text_QuestSpecialRequirements->SetText(FText::GetEmpty());
	for (UTextBlock* Value : {Text_QuestRequester.Get(), Text_QuestLocation.Get(), Text_QuestReward.Get()})
	{
		if (Value) { Value->SetText(FText::GetEmpty()); Value->SetToolTipText(FText::GetEmpty()); }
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
    UpdateDetailWatermark(this,false);
}

#undef LOCTEXT_NAMESPACE

void UPlayerNotebookWidget::HandleQuestItemClicked(UQuestListItemWidget* QuestItem)
{
	SelectQuestItem(QuestItem);
}

void UPlayerNotebookWidget::HandleQuestStatusTagClicked(UQuestListItemWidget* QuestItem)
{
    OpenQuestDispatchPage(QuestItem);
}

void UPlayerNotebookWidget::SetQuestDispatchPresentation(FName QuestID, const FCommissionDispatchPresentation& Data)
{
    if (!QuestID.IsNone()) QuestDispatchPresentations.Add(QuestID,Data);
}

bool UPlayerNotebookWidget::OpenQuestDispatchPage(UQuestListItemWidget* QuestItem)
{
    if (!IsValid(QuestItem) || !RegisteredQuestItems.Contains(QuestItem)) return false;
    const FQuestInfo Row=QuestItem->GetQuestData();
    if (Row.NotebookStage!=EQuestNotebookStage::Active && Row.NotebookStage!=EQuestNotebookStage::Completed) return false;
    if (OpenDispatchPage) return SelectedQuestItem==QuestItem;
    auto* Root=WidgetTree?Cast<UCanvasPanel>(WidgetTree->RootWidget):nullptr;
    if (!Root) return false;
    auto* PageClass=LoadClass<UCommissionDispatchUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if (!PageClass) return false;
    auto* Page=CreateWidget<UCommissionDispatchUIBase>(this,PageClass,TEXT("NotebookCommissionPage"));
    if (!Page) return false;
    FCommissionDispatchPresentation Data;
    ReadQuestDispatchPresentation(Row.QuestID,Data);
    // Row content is sufficient to open older records without inventing an NPC or a result.
    if(Data.CommissionTitle.IsEmpty())Data.CommissionTitle=Row.QuestTitle;
    if (Data.CommissionDescription.IsEmpty()) Data.CommissionDescription=Row.QuestDescription;
    if (!Data.CommissionImage) Data.CommissionImage=Row.QuestDetailImage.LoadSynchronous();
    if (Data.ReturnedDay<=0) Data.ReturnedDay=Row.CompletedDay;
    if (Data.CurrentDay<=0)
        if (const auto* Calendar=ResolveDailyWritingSubsystem()) Data.CurrentDay=Calendar->GetCurrentDay();
    if (Data.NPCName.IsEmpty()) Data.NPCName=FText::FromString(TEXT("执行人信息未记录"));
    if (Data.NPCHealth.IsEmpty()) Data.NPCHealth=FText::FromString(TEXT("—"));
    if (Data.NPCBody.IsEmpty()) Data.NPCBody=FText::FromString(TEXT("—"));
    if (Data.NPCState.IsEmpty()) Data.NPCState=FText::FromString(TEXT("—"));
    if (Data.NPCTrust.IsEmpty()) Data.NPCTrust=FText::FromString(TEXT("—"));
    Page->ApplyPresentation(Data);
    OpenDispatchQuestID=Row.QuestID;
    PinOpenDispatchSource(Row.QuestID);
    Page->SetPageMode(Row.NotebookStage==EQuestNotebookStage::Active
        ? ECommissionDispatchPageMode::InProgress:ECommissionDispatchPageMode::Completed);
    SelectQuestItem(QuestItem);
    DispatchHiddenWidgets.Reset();
    for (auto* Child:Root->GetAllChildren())
    {
        DispatchHiddenWidgets.Add(Child,Child->GetVisibility());
        Child->SetVisibility(ESlateVisibility::Collapsed);
    }
    auto* PageSlot=Root->AddChildToCanvas(Page);
    PageSlot->SetAnchors(FAnchors(0,0,1,1));
    PageSlot->SetOffsets(FMargin(0));
    PageSlot->SetZOrder(1000);
    OpenDispatchPage=Page;
    Page->OnCommissionDispatchReturnRequestedNative.AddUObject(this,&ThisClass::CloseQuestDispatchPage);
    if (GetOwningPlayer()) Page->SetUserFocus(GetOwningPlayer());
    return true;
}

void UPlayerNotebookWidget::CloseQuestDispatchPage()
{
    OpenDispatchQuestID=NAME_None;
    bHasOpenDispatchSource=false;
    OpenDispatchSourceRecord=FNotebookCommissionRecord();
    if (!OpenDispatchPage) return;
    auto* Page=OpenDispatchPage.Get();
    Page->OnCommissionDispatchReturnRequestedNative.RemoveAll(this);
    Page->RemoveFromParent();
    Page->Rename(nullptr,GetTransientPackage(),REN_DontCreateRedirectors|REN_NonTransactional);
    OpenDispatchPage=nullptr;
    for (const auto& Pair:DispatchHiddenWidgets) if (IsValid(Pair.Key)) Pair.Key->SetVisibility(Pair.Value);
    DispatchHiddenWidgets.Reset();
    if (GetOwningPlayer())
    {
        auto* Focus=SelectedQuestItem?SelectedQuestItem->GetWidgetFromName(TEXT("Button_StatusTag")):nullptr;
        if (Focus) Focus->SetUserFocus(GetOwningPlayer());
        else SetUserFocus(GetOwningPlayer());
    }
}

FReply UPlayerNotebookWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if (OpenDispatchPage && Event.GetKey()==EKeys::Escape)
    {
        CloseQuestDispatchPage();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}

void UPlayerNotebookWidget::PopulateQuestDetails(const FQuestInfo& QuestData)
{
    UpdateDetailWatermark(this,true);
	if (Text_Title)
	{
		Text_Title->SetText(QuestData.QuestTitle);
        Text_Title->SetJustification(ETextJustify::Center);
	}
	if (Text_Description)
	{
		Text_Description->SetText(IndentNotebookParagraphs(QuestData.QuestDescription));
		FitNotebookPageText(Text_Description,20,true);
	}
	if (Text_Meta)
	{
		Text_Meta->SetText(QuestData.QuestMeta);
	}
	auto SetDetailValue = [](UTextBlock* Widget, const FText& Value)
	{
		if (!Widget) return;
		Widget->SetText(Value.IsEmpty() ? FText::FromString(TEXT("—")) : Value);
		Widget->SetToolTipText(Value);
	};
	SetDetailValue(Text_QuestRequester, QuestData.QuestRequester);
	SetDetailValue(Text_QuestLocation, QuestData.QuestLocation);
	SetDetailValue(Text_QuestReward, QuestData.QuestReward);
    // Bind by widget identity, never by editable placeholder copy.
    if(!Text_QuestSpecialRequirements && WidgetTree)
        Text_QuestSpecialRequirements=Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("TextBlock_2")));
    if(Text_QuestSpecialRequirements)
    {
        Text_QuestSpecialRequirements->SetText(QuestData.QuestSpecialRequirements.IsEmpty()
            ? NSLOCTEXT("Notebook", "NoSpecialRequirements", "暂无要求") : QuestData.QuestSpecialRequirements);
        FitNotebookPageText(Text_QuestSpecialRequirements,16);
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
		// Transparent margins of decorative detail images can extend over the left list.
		// They are presentation only and must not intercept the next row/tag click.
		TArray<UWidget*> DetailWidgets;
		UWidgetTree::GetChildWidgets(Panel_QuestDetailContent, DetailWidgets);
		for (UWidget* Widget : DetailWidgets)
			if (UImage* DetailDecoration = Cast<UImage>(Widget))
				if (DetailDecoration->GetVisibility() == ESlateVisibility::Visible)
					DetailDecoration->SetVisibility(ESlateVisibility::HitTestInvisible);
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
	if(FCString::Strcmp(FieldName,TEXT("QuestDetailImage"))==0 || FCString::Strcmp(FieldName,TEXT("QuestMapImage"))==0)FitCommissionIllustration(TargetImage);
	TargetImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}
