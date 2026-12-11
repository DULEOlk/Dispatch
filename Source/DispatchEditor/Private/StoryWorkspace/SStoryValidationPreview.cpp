#include "StoryWorkspace/SStoryValidationPreview.h"

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/NativeWidgetHost.h"
#include "Components/TextBlock.h"
#include "StoryWorkspace/SArchiveBellPreview.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/MessageDialog.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SWindow.h"
#include "Quest/ClueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"
#include "IDetailsView.h"
#include "PropertyEditorModule.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"

#define LOCTEXT_NAMESPACE "SStoryValidationPreview"

namespace
{
class SArchiveDeskSurface : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SArchiveDeskSurface) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(TSharedPtr<SArchiveBellPreview>, Workspace)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Workspace = Args._Workspace;
		ChildSlot[Args._Content.Widget];
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool Enabled) const override
	{
		Layer = SCompoundWidget::OnPaint(Args, Geometry, Cull, Out, Layer, Style, Enabled);
		if (const auto Board = Workspace.Pin())
			return Board->PaintDragOverlay(Args, Geometry, Cull, Out, Layer, Enabled);

		return Layer;
	}

private:
	TWeakPtr<SArchiveBellPreview> Workspace;
};


FText GetSeverityText(const EStoryContentValidationSeverity Severity)
{
	switch (Severity)
	{
	case EStoryContentValidationSeverity::Error:
		return LOCTEXT("Error", "错误");
	case EStoryContentValidationSeverity::Warning:
		return LOCTEXT("Warning", "警告");
	case EStoryContentValidationSeverity::Info:
	default:
		return LOCTEXT("Info", "信息");
	}
}

bool IsActivePreviewState(const EStoryUIPreviewState State)
{
	return State == EStoryUIPreviewState::Starting
		|| State == EStoryUIPreviewState::Running
		|| State == EStoryUIPreviewState::Stopping;
}

template <typename DefinitionType>
void AddCatalogChoices(
	const TArray<TSoftObjectPtr<DefinitionType>>& Definitions,
	const TCHAR* DefinitionKind,
	TArray<TSharedPtr<FSoftObjectPath>>& OutChoices,
	TArray<FText>& OutErrors)
{
	TSet<FSoftObjectPath> SeenPaths;
	for (int32 Index = 0; Index < Definitions.Num(); ++Index)
	{
		const FSoftObjectPath Path = Definitions[Index].ToSoftObjectPath();
		if (Path.IsNull())
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Catalog %s entry %d is null; register a valid formal asset or remove the entry."),
				DefinitionKind,
				Index)));
			continue;
		}
		if (SeenPaths.Contains(Path))
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Catalog %s entry %d duplicates %s; keep one authoritative registration."),
				DefinitionKind,
				Index,
				*Path.ToString())));
			continue;
		}
		if (Definitions[Index].LoadSynchronous() == nullptr)
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Catalog %s entry %s could not be loaded; repair or remove the registration."),
				DefinitionKind,
				*Path.ToString())));
			continue;
		}

		SeenPaths.Add(Path);
		OutChoices.Add(MakeShared<FSoftObjectPath>(Path));
	}
}
}

bool SStoryValidationPreview::IsCommissionPreviewPropertyVisible(const FProperty& Property)
{
	const UStruct* Owner = Property.GetOwnerStruct();
	return Property.GetFName() == TEXT("CommissionPreviewAssets")
		|| Owner == FStoryCommissionPreviewAssetEntry::StaticStruct()
		|| Owner == FCommissionPreparationViewData::StaticStruct()
		|| Owner == FCommissionPreparationRef::StaticStruct();
}

void SStoryValidationPreview::Construct(const FArguments& InArgs)
{
	Campaign = InArgs._Campaign;
	PreviewCoordinator = InArgs._PreviewCoordinator;
	FDetailsViewArgs DataArgs;
	DataArgs.bAllowSearch = false;
	DataArgs.bHideSelectionTip = true;
	DataArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	CommissionDataDetails = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor")).CreateDetailView(DataArgs);
	CommissionDataDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& Property)
	{
		return IsCommissionPreviewPropertyVisible(Property.Property);
	}));
	CommissionDataDetails->SetObject(GetMutableDefault<UStoryWorkspaceEditorSettings>());
	CommissionDataDetails->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
	{
		GetMutableDefault<UStoryWorkspaceEditorSettings>()->SaveConfig();
		RefreshRequestValidation();
	});
	NotebookDataDetails = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor")).CreateDetailView(DataArgs);
	NotebookDataDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& Property)
	{
		const FProperty& P = Property.Property;
		return P.GetFName() == TEXT("NotebookPreviewQuests") || P.GetFName() == TEXT("NotebookPreviewItems")
			|| P.GetOwnerStruct() == FStoryNotebookQuestPreviewEntry::StaticStruct()
			|| P.GetOwnerStruct() == FStoryNotebookItemPreviewEntry::StaticStruct();
	}));
	NotebookDataDetails->SetObject(GetMutableDefault<UStoryWorkspaceEditorSettings>());
	NotebookDataDetails->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
	{
		GetMutableDefault<UStoryWorkspaceEditorSettings>()->SaveConfig();
		RefreshRequestValidation();
	});
	PreviewTypeChoices = {
		MakeShared<EStoryWorkspacePreviewType>(EStoryWorkspacePreviewType::PlayerNotebook),
		MakeShared<EStoryWorkspacePreviewType>(
			EStoryWorkspacePreviewType::CommissionDispatch),
		MakeShared<EStoryWorkspacePreviewType>(EStoryWorkspacePreviewType::ArchiveDesk)};
	if (const TSharedPtr<FStoryUIPreviewCoordinator> Coordinator = PreviewCoordinator.Pin())
	{
		PreviewState = Coordinator->GetState();
	}

	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Vertical)
		+ SSplitter::Slot()
		.Value(0.42f)
		[
			SNew(SBorder)
			.Padding(6.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 5.0f)
				[
					SNew(STextBlock).Text(LOCTEXT("ValidationHeading", "Validation"))
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					SAssignNew(ValidationListView,
						SListView<TSharedPtr<FStoryContentValidationMessage>>)
					.ListItemsSource(&ValidationMessages)
					.OnGenerateRow(this, &SStoryValidationPreview::GenerateValidationRow)
					.SelectionMode(ESelectionMode::None)
				]
			]
		]
		+ SSplitter::Slot()
		.Value(0.58f)
		[
			SNew(SBorder)
			.Padding(8.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock).Text(LOCTEXT("PreviewHeading", "Preview"))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 5.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(STextBlock).Text(LOCTEXT("PreviewType", "预览类型"))
					]
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					[
						SAssignNew(PreviewTypeComboBox, SComboBox<FPreviewTypeItem>)
						.OptionsSource(&PreviewTypeChoices)
						.IsEnabled_Lambda([this]() { return !ArchiveDeskPreviewWindow.IsValid(); })
						.OnGenerateWidget(
							this,
							&SStoryValidationPreview::GeneratePreviewTypeComboItem)
						.OnSelectionChanged_Lambda(
							[this](const FPreviewTypeItem Item, ESelectInfo::Type)
							{
								if (Item.IsValid())
								{
									SetPreviewType(*Item);
								}
							})
						[
							SNew(STextBlock)
							.Text(this, &SStoryValidationPreview::GetSelectedPreviewTypeText)
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 5.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(this, &SStoryValidationPreview::GetPreviewRequirementsText)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(SBox)
					.MaxDesiredHeight(230.f)
					.Visibility_Lambda([this]() { return SelectedPreviewType == EStoryWorkspacePreviewType::CommissionDispatch ? EVisibility::Visible : EVisibility::Collapsed; })
					.IsEnabled_Lambda([this]() { return !IsActivePreviewState(PreviewState); })
					[ CommissionDataDetails.ToSharedRef() ]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(SBox).MaxDesiredHeight(230.f)
					.Visibility_Lambda([this]() { return SelectedPreviewType == EStoryWorkspacePreviewType::PlayerNotebook ? EVisibility::Visible : EVisibility::Collapsed; })
					.IsEnabled_Lambda([this]() { return !IsActivePreviewState(PreviewState); })
					[ NotebookDataDetails.ToSharedRef() ]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(LOCTEXT("DayLabel", "Day"))
					.Visibility(this, &SStoryValidationPreview::GetClueConfigurationVisibility)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SAssignNew(DayComboBox, SComboBox<FPathItem>)
					.Visibility(this, &SStoryValidationPreview::GetClueConfigurationVisibility)
					.OptionsSource(&DayChoices)
					.OnGenerateWidget(this, &SStoryValidationPreview::GenerateDayComboItem)
					.OnSelectionChanged_Lambda(
						[this](const FPathItem Item, ESelectInfo::Type)
						{
							SelectDayPath(Item.IsValid() ? *Item : FSoftObjectPath());
						})
					[
						SNew(STextBlock).Text(this, &SStoryValidationPreview::GetSelectedDayText)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([this]() { return SelectedPreviewType == EStoryWorkspacePreviewType::PlayerNotebook
						? LOCTEXT("NotebookClueLabel", "线索（可留空，选线索时需选择Day）") : LOCTEXT("ClueLabel", "Clues（至少选择两个）"); })
					.Visibility(this, &SStoryValidationPreview::GetClueConfigurationVisibility)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBox)
					.Visibility(this, &SStoryValidationPreview::GetClueConfigurationVisibility)
					.HeightOverride(120.0f)
					[
						SAssignNew(ClueListView, SListView<FPathItem>)
						.ListItemsSource(&ClueChoices)
						.OnGenerateRow(this, &SStoryValidationPreview::GenerateClueRow)
						.SelectionMode(ESelectionMode::None)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("InferenceLabel", "匹配的 Catalog Inferences（只读）"))
					.Visibility(this, &SStoryValidationPreview::GetClueConfigurationVisibility)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBox)
					.Visibility(this, &SStoryValidationPreview::GetClueConfigurationVisibility)
					.HeightOverride(72.0f)
					[
						SAssignNew(InferenceListView, SListView<FPathItem>)
						.ListItemsSource(&MatchedInferences)
						.OnGenerateRow(this, &SStoryValidationPreview::GenerateInferenceRow)
						.SelectionMode(ESelectionMode::None)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Text(LOCTEXT("RequestValidationLabel", "预览请求验证"))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBox)
					.HeightOverride(90.0f)
					[
						SAssignNew(PreviewErrorListView, SListView<FTextItem>)
						.ListItemsSource(&PreviewValidationErrors)
						.OnGenerateRow(this, &SStoryValidationPreview::GeneratePreviewErrorRow)
						.SelectionMode(ESelectionMode::None)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 7.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(this, &SStoryValidationPreview::GetPreviewStatusText)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(SButton)
					.Text(this, &SStoryValidationPreview::GetPreviewButtonLabel)
					.IsEnabled(this, &SStoryValidationPreview::CanUsePreviewButton)
					.OnClicked(this, &SStoryValidationPreview::HandlePreviewButtonClicked)
				]
				]
			]
		]
	];

	RefreshValidation();
	if (PreviewTypeComboBox.IsValid() && !PreviewTypeChoices.IsEmpty())
	{
		PreviewTypeComboBox->SetSelectedItem(PreviewTypeChoices[0]);
	}
	RefreshPreviewData();
	PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(
		SharedThis(this), &SStoryValidationPreview::HandleObjectPropertyChanged);
	if (const TSharedPtr<FStoryUIPreviewCoordinator> Coordinator = PreviewCoordinator.Pin())
	{
		PreviewStateChangedHandle = Coordinator->OnPreviewStateChanged().AddSP(
			SharedThis(this), &SStoryValidationPreview::HandlePreviewStateChanged);
	}
}

SStoryValidationPreview::~SStoryValidationPreview()
{
	if (const TSharedPtr<SWindow> Window = ArchiveDeskPreviewWindow.Pin())
	{
		Window->RequestDestroyWindow();
	}
	const TSharedPtr<FStoryUIPreviewCoordinator> Coordinator =
		PreviewCoordinator.Pin();
	if (PropertyChangedHandle.IsValid())
	{
		FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
		PropertyChangedHandle.Reset();
	}
	if (PreviewStateChangedHandle.IsValid())
	{
		if (Coordinator.IsValid())
		{
			Coordinator->OnPreviewStateChanged().Remove(PreviewStateChangedHandle);
		}
		PreviewStateChangedHandle.Reset();
	}
	if (Coordinator.IsValid())
	{
		Coordinator->StopPreview();
	}

	ValidationListView.Reset();
	DayComboBox.Reset();
	PreviewTypeComboBox.Reset();
	ClueListView.Reset();
	InferenceListView.Reset();
	PreviewErrorListView.Reset();
	CommissionDataDetails.Reset();
	NotebookDataDetails.Reset();
	ValidationMessages.Reset();
	DayChoices.Reset();
	ClueChoices.Reset();
	InferenceChoices.Reset();
	MatchedInferences.Reset();
	PreviewValidationErrors.Reset();
	SelectedCluePaths.Reset();
	PreviewTypeChoices.Reset();
}

TSharedRef<ITableRow> SStoryValidationPreview::GenerateValidationRow(
	TSharedPtr<FStoryContentValidationMessage> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FStoryContentValidationMessage>>, OwnerTable)
		.Padding(3.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(STextBlock).Text(Item.IsValid()
					? GetSeverityText(Item->Severity)
					: FText::GetEmpty())
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.7f)
			[
				SNew(STextBlock).Text(Item.IsValid()
					? Item->Message
					: FText::GetEmpty())
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.3f)
			[
				SNew(STextBlock).Text(Item.IsValid()
					? FText::FromString(Item->AssetPath.ToString())
					: FText::GetEmpty())
			]
		];
}

TSharedRef<ITableRow> SStoryValidationPreview::GenerateClueRow(
	const FPathItem Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<FPathItem>, OwnerTable)
		.Padding(2.0f)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([this, Item]()
			{
				return Item.IsValid() && IsClueCheckedPath(*Item)
					? ECheckBoxState::Checked
					: ECheckBoxState::Unchecked;
			})
			.OnCheckStateChanged_Lambda([this, Item](const ECheckBoxState NewState)
			{
				if (Item.IsValid())
				{
					SetClueCheckedPath(*Item, NewState == ECheckBoxState::Checked);
				}
			})
			[
				SNew(STextBlock).Text(Item.IsValid()
					? GetDefinitionLabel(*Item)
					: FText::GetEmpty())
			]
		];
}

TSharedRef<ITableRow> SStoryValidationPreview::GenerateInferenceRow(
	const FPathItem Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<FPathItem>, OwnerTable)
		.Padding(2.0f)
		[
			SNew(STextBlock)
			.Text(Item.IsValid() ? GetDefinitionLabel(*Item) : FText::GetEmpty())
			.AutoWrapText(true)
		];
}

TSharedRef<ITableRow> SStoryValidationPreview::GeneratePreviewErrorRow(
	const FTextItem Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<FTextItem>, OwnerTable)
		.Padding(2.0f)
		[
			SNew(STextBlock)
			.Text(Item.IsValid() ? *Item : FText::GetEmpty())
			.AutoWrapText(true)
		];
}

TSharedRef<SWidget> SStoryValidationPreview::GenerateDayComboItem(const FPathItem Item) const
{
	return SNew(STextBlock).Text(Item.IsValid()
		? GetDefinitionLabel(*Item)
		: FText::GetEmpty());
}

TSharedRef<SWidget> SStoryValidationPreview::GeneratePreviewTypeComboItem(
	const FPreviewTypeItem Item) const
{
	const EStoryWorkspacePreviewType Type = Item.IsValid()
		? *Item
		: EStoryWorkspacePreviewType::ClueNotebook;
	if (Type == EStoryWorkspacePreviewType::ArchiveDesk)
		return SNew(STextBlock).Text(LOCTEXT("ArchiveDeskPreviewOption", "档案整理桌面"));
	if (Type == EStoryWorkspacePreviewType::PlayerNotebook)
		return SNew(STextBlock).Text(LOCTEXT("NotebookPreviewOption", "玩家记录本（J 页面）"));
	return SNew(STextBlock).Text(
		Type == EStoryWorkspacePreviewType::CommissionDispatch
			? LOCTEXT("CommissionDispatchPreviewOption", "委托派发")
			: LOCTEXT("ClueNotebookPreviewOption", "线索笔记"));
}

void SStoryValidationPreview::RefreshValidation()
{
	ValidationMessages.Reset();
	FStoryContentCatalogEditorService Service;
	for (FStoryContentValidationMessage& Message : Service.ValidateWorkspace(Campaign.Get()))
	{
		ValidationMessages.Add(
			MakeShared<FStoryContentValidationMessage>(MoveTemp(Message)));
	}
	if (ValidationListView.IsValid())
	{
		ValidationListView->RequestListRefresh();
	}
}

void SStoryValidationPreview::RefreshPreviewData()
{
	DayChoices.Reset();
	ClueChoices.Reset();
	InferenceChoices.Reset();
	MatchedInferences.Reset();
	CatalogPreviewErrors.Reset();

	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	const UStoryContentCatalog* Catalog =
		ValidCampaign != nullptr ? ValidCampaign->ContentCatalog.Get() : nullptr;
	if (Catalog == nullptr)
	{
		CatalogPreviewErrors.Add(FText::FromString(
			TEXT("Campaign has no authoritative ContentCatalog; assign one before previewing.")));
	}
	else
	{
		AddCatalogChoices(Catalog->Days, TEXT("Day"), DayChoices, CatalogPreviewErrors);
		AddCatalogChoices(Catalog->Clues, TEXT("Clue"), ClueChoices, CatalogPreviewErrors);
		AddCatalogChoices(
			Catalog->Inferences, TEXT("Inference"), InferenceChoices, CatalogPreviewErrors);
	}

	const bool bSelectedDayStillRegistered = DayChoices.ContainsByPredicate(
		[this](const FPathItem& Item)
		{
			return Item.IsValid() && *Item == SelectedDayPath;
		});
	if (!bSelectedDayStillRegistered)
	{
		SelectedDayPath.Reset();
	}

	TSet<FSoftObjectPath> RegisteredCluePaths;
	for (const FPathItem& Item : ClueChoices)
	{
		if (Item.IsValid())
		{
			RegisteredCluePaths.Add(*Item);
		}
	}
	for (auto It = SelectedCluePaths.CreateIterator(); It; ++It)
	{
		if (!RegisteredCluePaths.Contains(*It))
		{
			It.RemoveCurrent();
		}
	}

	if (DayComboBox.IsValid())
	{
		DayComboBox->RefreshOptions();
		const FPathItem* SelectedItem = DayChoices.FindByPredicate(
			[this](const FPathItem& Item)
			{
				return Item.IsValid() && *Item == SelectedDayPath;
			});
		DayComboBox->SetSelectedItem(SelectedItem != nullptr ? *SelectedItem : nullptr);
	}

	RebuildMatchedInferences();
	RefreshRequestValidation();
	RequestPreviewListRefreshes();
}

void SStoryValidationPreview::RefreshRequestValidation()
{
	PreviewValidationErrors.Reset();
	TArray<FText> RequestErrors;
	bCurrentRequestValid = SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk || (SelectedPreviewType == EStoryWorkspacePreviewType::PlayerNotebook
		? BuildNotebookRequest().Validate(RequestErrors)
		: SelectedPreviewType
		== EStoryWorkspacePreviewType::CommissionDispatch
		? BuildCommissionRequest().Validate(RequestErrors)
		: BuildRequest().Validate(RequestErrors));
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ClueNotebook)
	{
		for (const FText& CatalogError : CatalogPreviewErrors)
		{
			PreviewValidationErrors.Add(MakeShared<FText>(CatalogError));
		}
	}
	for (const FText& RequestError : RequestErrors)
	{
		PreviewValidationErrors.Add(MakeShared<FText>(RequestError));
	}
	if (PreviewErrorListView.IsValid())
	{
		PreviewErrorListView->RequestListRefresh();
	}
}

void SStoryValidationPreview::RebuildMatchedInferences()
{
	MatchedInferences.Reset();
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	const UStoryContentCatalog* Catalog =
		ValidCampaign != nullptr ? ValidCampaign->ContentCatalog.Get() : nullptr;
	if (Catalog == nullptr)
	{
		return;
	}

	TArray<UClueDefinition*> SelectedClues;
	for (const FPathItem& ClueItem : ClueChoices)
	{
		if (ClueItem.IsValid() && SelectedCluePaths.Contains(*ClueItem))
		{
			if (UClueDefinition* Clue = Cast<UClueDefinition>(ClueItem->TryLoad()))
			{
				SelectedClues.Add(Clue);
			}
		}
	}

	TSet<FSoftObjectPath> AddedInferencePaths;
	for (int32 FirstIndex = 0; FirstIndex < SelectedClues.Num(); ++FirstIndex)
	{
		for (int32 SecondIndex = FirstIndex + 1; SecondIndex < SelectedClues.Num(); ++SecondIndex)
		{
			UInferenceDefinition* Inference = Catalog->FindInferenceForPair(
				SelectedClues[FirstIndex]->ClueID,
				SelectedClues[SecondIndex]->ClueID);
			const FSoftObjectPath InferencePath(Inference);
			if (Inference != nullptr && !AddedInferencePaths.Contains(InferencePath))
			{
				AddedInferencePaths.Add(InferencePath);
				MatchedInferences.Add(MakeShared<FSoftObjectPath>(InferencePath));
			}
		}
	}
}

void SStoryValidationPreview::RequestPreviewListRefreshes()
{
	if (ClueListView.IsValid())
	{
		ClueListView->RequestListRefresh();
	}
	if (InferenceListView.IsValid())
	{
		InferenceListView->RequestListRefresh();
	}
	if (PreviewErrorListView.IsValid())
	{
		PreviewErrorListView->RequestListRefresh();
	}
}

void SStoryValidationPreview::HandleObjectPropertyChanged(
	UObject* Object,
	FPropertyChangedEvent& PropertyChangedEvent)
{
	if (Object && (Object->IsA<UCommissionDefinition>() || Object->IsA<UNPCDefinition>()))
	{
		RefreshRequestValidation();
		// Catalog members must also refresh the workspace validation below.
	}
	if (Object == GetMutableDefault<UStoryWorkspaceEditorSettings>())
	{
		RefreshRequestValidation();
		return;
	}

	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (Object == nullptr || ValidCampaign == nullptr)
	{
		return;
	}

	const UStoryContentCatalog* Catalog = ValidCampaign->ContentCatalog;
	if (Object == ValidCampaign
		|| Object == Catalog
		|| (Catalog != nullptr && Catalog->ContainsContent(Object)))
	{
		RefreshValidation();
		RefreshPreviewData();
	}
}

void SStoryValidationPreview::HandlePreviewStateChanged(
	const EStoryUIPreviewState NewState)
{
	PreviewState = NewState;
}

bool SStoryValidationPreview::SelectDayPath(const FSoftObjectPath& DayPath)
{
	const bool bIsRegistered = DayChoices.ContainsByPredicate(
		[&DayPath](const FPathItem& Item)
		{
			return Item.IsValid() && *Item == DayPath;
		});
	if (!bIsRegistered)
	{
		return false;
	}

	SelectedDayPath = DayPath;
	RebuildMatchedInferences();
	RefreshRequestValidation();
	RequestPreviewListRefreshes();
	return true;
}

bool SStoryValidationPreview::SetClueCheckedPath(
	const FSoftObjectPath& CluePath,
	const bool bChecked)
{
	const bool bIsRegistered = ClueChoices.ContainsByPredicate(
		[&CluePath](const FPathItem& Item)
		{
			return Item.IsValid() && *Item == CluePath;
		});
	if (!bIsRegistered)
	{
		return false;
	}

	if (bChecked)
	{
		SelectedCluePaths.Add(CluePath);
	}
	else
	{
		SelectedCluePaths.Remove(CluePath);
	}
	RebuildMatchedInferences();
	RefreshRequestValidation();
	RequestPreviewListRefreshes();
	return true;
}

bool SStoryValidationPreview::IsClueCheckedPath(const FSoftObjectPath& CluePath) const
{
	return SelectedCluePaths.Contains(CluePath);
}

FStoryCluePreviewRequest SStoryValidationPreview::BuildRequest() const
{
	FStoryCluePreviewRequest Request;
	Request.Campaign = Campaign.Get();
	Request.Day = TSoftObjectPtr<UDayDefinition>(SelectedDayPath);
	for (const FPathItem& Item : ClueChoices)
	{
		if (Item.IsValid() && SelectedCluePaths.Contains(*Item))
		{
			Request.CollectedClues.Add(TSoftObjectPtr<UClueDefinition>(*Item));
		}
	}

	const UStoryWorkspaceEditorSettings* Settings =
		GetDefault<UStoryWorkspaceEditorSettings>();
	Request.NotebookWidgetClass = Settings->NotebookWidgetClass;
	Request.PreviewMap = Settings->PreviewMap;
	return Request;
}

FStoryCommissionPreviewRequest SStoryValidationPreview::BuildCommissionRequest() const
{
	const UStoryWorkspaceEditorSettings* Settings =
		GetDefault<UStoryWorkspaceEditorSettings>();
	FStoryCommissionPreviewRequest Request;
	Request.bUseAssets = true;
	Request.Assets = Settings->CommissionPreviewAssets;
	Request.SelectionWidgetClass = Settings->CommissionSelectionWidgetClass;
	Request.CardWidgetClass = Settings->CommissionCardWidgetClass;
	Request.DispatchWidgetClass = Settings->CommissionDispatchWidgetClass;
	Request.PreviewMap = Settings->PreviewMap;
	return Request;
}

FStoryNotebookPreviewRequest SStoryValidationPreview::BuildNotebookRequest() const
{
	FStoryNotebookPreviewRequest Request;
	static_cast<FStoryCluePreviewRequest&>(Request) = BuildRequest();
	const UStoryWorkspaceEditorSettings* Settings = GetDefault<UStoryWorkspaceEditorSettings>();
	Request.Quests = Settings->NotebookPreviewQuests;
	Request.Items = Settings->NotebookPreviewItems;
	return Request;
}

bool SStoryValidationPreview::SetPreviewType(
	const EStoryWorkspacePreviewType NewType)
{
	const FPreviewTypeItem* MatchingItem = PreviewTypeChoices.FindByPredicate(
		[NewType](const FPreviewTypeItem& Item)
		{
			return Item.IsValid() && *Item == NewType;
		});
	if (MatchingItem == nullptr)
	{
		return false;
	}

	SelectedPreviewType = NewType;
	if (PreviewTypeComboBox.IsValid()
		&& PreviewTypeComboBox->GetSelectedItem() != *MatchingItem)
	{
		PreviewTypeComboBox->SetSelectedItem(*MatchingItem);
	}
	RefreshRequestValidation();
	return true;
}

void SStoryValidationPreview::ToggleArchiveDeskPreview()
{
	if (const TSharedPtr<SWindow> Existing = ArchiveDeskPreviewWindow.Pin())
	{
		Existing->RequestDestroyWindow();
		return;
	}

	UClass* DeskClass = LoadClass<UUserWidget>(nullptr,
		TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk.WBP_ArchiveDesk_C"));
	UUserWidget* Desk = DeskClass ? NewObject<UUserWidget>(GetTransientPackage(), DeskClass) : nullptr;
	if (!Desk || !Desk->Initialize())
	{
		FMessageDialog::Open(EAppMsgType::Ok,
			LOCTEXT("ArchiveDeskLoadFailed", "无法载入 WBP_ArchiveDesk，请检查桌面蓝图能否编译。"));
		return;
	}

	auto* Canvas = Cast<UCanvasPanel>(Desk->GetWidgetFromName(TEXT("Canvas_WorkspaceContent")));
	auto* Card = Cast<UUserWidget>(Desk->GetWidgetFromName(TEXT("EventCard_1")));
	auto* EventButton = Card ? Cast<UButton>(Card->GetWidgetFromName(TEXT("Button_Event"))) : nullptr;
	auto* Empty = Desk->GetWidgetFromName(TEXT("Workspace_Empty"));
	if (!Canvas || !EventButton || !Empty)
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("ArchivePreviewLayout", "预览缺少事件按钮或整理区，请检查桌面控件层级。"));
		return;
	}
	for (int32 I = 2; I <= 4; ++I)
	{
		if (auto* Other = Desk->GetWidgetFromName(*FString::Printf(TEXT("EventCard_%d"), I)))
			Other->SetVisibility(ESlateVisibility::Hidden);
	}
	if (auto* Title = Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("Text_EventTitle"))))
		Title->SetText(FText::FromString(TEXT("北境来的钟")));
	auto* Host = NewObject<UNativeWidgetHost>(Desk);
	const TSharedRef<SArchiveBellPreview> Bell = SNew(SArchiveBellPreview);
	Bell->UpdateDeskLabels = [Desk, Card](int32 Days, bool bDone){
		if (auto* Date = Cast<UTextBlock>(Desk->GetWidgetFromName(TEXT("TextBlock_1"))))
			Date->SetText(FText::FromString(Days == 1 ? TEXT("第三日 · 撰写记录") : TEXT("第五日 · 撰写记录")));
		if (auto* Count = Cast<UTextBlock>(Desk->GetWidgetFromName(TEXT("TextBlock_2"))))
			Count->SetText(FText::FromString(bDone ? TEXT("待记录：0") : TEXT("待记录：1")));
		if (auto* Status = Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("Text_EventStatus"))))
			Status->SetText(FText::FromString(bDone ? TEXT("已封存") : TEXT("待记录")));
	};
	Bell->UpdateDeskLabels(1, false);
	Host->SetContent(Bell);
	auto* HostSlot = Canvas->AddChildToCanvas(Host);
	HostSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	HostSlot->SetOffsets(FMargin(0));
	Host->SetVisibility(ESlateVisibility::Collapsed);
	const TSharedRef<SWidget> DeskSurface = Desk->TakeWidget();
	StaticCastSharedRef<SButton>(EventButton->TakeWidget()).Get().SetOnClicked(
		FOnClicked::CreateLambda([Bell, Host, Empty]{
			Empty->SetVisibility(ESlateVisibility::Collapsed);
			Host->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			return Bell->OpenEvent();
		}));
	const TSharedRef<SWindow> Window = SNew(SWindow)
		.Title(LOCTEXT("ArchiveDeskWindowTitle", "档案整理桌面"))
		.ClientSize(FVector2D(1120, 630))
		[
			SNew(SArchiveDeskSurface).Workspace(Bell)
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				[
					SNew(SBox)
					.WidthOverride(1920.f)
					.HeightOverride(1080.f)
					.Clipping(EWidgetClipping::ClipToBounds)
					[DeskSurface]
				]
			]
		];
	ArchiveDeskPreviewWindow = Window;
	FSlateApplication::Get().AddWindow(Window);
}

bool SStoryValidationPreview::CanStartPreview() const
{
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk)
		return FSlateApplication::IsInitialized() && !IsActivePreviewState(PreviewState);
	return PreviewCoordinator.IsValid()
		&& (PreviewState == EStoryUIPreviewState::Stopped
			|| PreviewState == EStoryUIPreviewState::Failed)
		&& bCurrentRequestValid;
}

bool SStoryValidationPreview::CanUsePreviewButton() const
{
	return IsActivePreviewState(PreviewState)
		? PreviewCoordinator.IsValid()
		: CanStartPreview();
}

FReply SStoryValidationPreview::HandlePreviewButtonClicked()
{
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk && !IsActivePreviewState(PreviewState))
	{
		ToggleArchiveDeskPreview();
		return FReply::Handled();
	}
	const TSharedPtr<FStoryUIPreviewCoordinator> Coordinator =
		PreviewCoordinator.Pin();
	if (!Coordinator.IsValid())
	{
		return FReply::Handled();
	}

	if (IsActivePreviewState(PreviewState))
	{
		Coordinator->StopPreview();
	}
	else
	{
		RefreshRequestValidation();
		if (bCurrentRequestValid)
		{
			if (SelectedPreviewType == EStoryWorkspacePreviewType::PlayerNotebook)
			{
				Coordinator->StartNotebookPreview(BuildNotebookRequest());
			}
			else if (SelectedPreviewType
				== EStoryWorkspacePreviewType::CommissionDispatch)
			{
				Coordinator->StartCommissionPreview(BuildCommissionRequest());
			}
			else
			{
				Coordinator->StartCluePreview(BuildRequest());
			}
		}
	}
	return FReply::Handled();
}

FText SStoryValidationPreview::GetPreviewButtonLabel() const
{
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk && !IsActivePreviewState(PreviewState))
		return ArchiveDeskPreviewWindow.IsValid() ? LOCTEXT("CloseArchiveDesk", "关闭预览") : LOCTEXT("OpenArchiveDesk", "打开预览");
	return IsActivePreviewState(PreviewState)
		? LOCTEXT("StopPreview", "停止预览")
		: LOCTEXT("StartPreview", "启动隔离预览");
}

FText SStoryValidationPreview::GetPreviewStatusText() const
{
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk && !IsActivePreviewState(PreviewState))
		return ArchiveDeskPreviewWindow.IsValid() ? LOCTEXT("ArchiveDeskOpen", "预览已打开") : FText::GetEmpty();
	switch (PreviewState)
	{
	case EStoryUIPreviewState::Starting:
		return LOCTEXT("PreviewStarting", "正在启动隔离预览");
	case EStoryUIPreviewState::Running:
		return LOCTEXT("PreviewRunning", "隔离预览运行中");
	case EStoryUIPreviewState::Stopping:
		return LOCTEXT("PreviewStopping", "正在停止预览");
	case EStoryUIPreviewState::Failed:
		if (const TSharedPtr<FStoryUIPreviewCoordinator> Coordinator =
			PreviewCoordinator.Pin())
		{
			return FText::Format(
				LOCTEXT("PreviewFailedWithError", "预览失败：{0}"),
				Coordinator->GetLastError());
		}
		return LOCTEXT("PreviewFailed", "预览失败");
	case EStoryUIPreviewState::Stopped:
	default:
		return PreviewCoordinator.IsValid()
			? LOCTEXT("PreviewStopped", "预览已停止")
			: LOCTEXT("PreviewUnavailable", "预览协调器不可用");
	}
}

FText SStoryValidationPreview::GetSelectedDayText() const
{
	return SelectedDayPath.IsNull()
		? LOCTEXT("NoDaySelected", "请选择 Catalog Day")
		: GetDefinitionLabel(SelectedDayPath);
}

FText SStoryValidationPreview::GetSelectedPreviewTypeText() const
{
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk)
		return LOCTEXT("ArchiveDeskSelected", "档案整理桌面");
	if (SelectedPreviewType == EStoryWorkspacePreviewType::PlayerNotebook)
		return LOCTEXT("NotebookPreviewSelected", "玩家记录本（J 页面）");
	return SelectedPreviewType == EStoryWorkspacePreviewType::CommissionDispatch
		? LOCTEXT("CommissionDispatchPreviewSelected", "委托派发")
		: LOCTEXT("ClueNotebookPreviewSelected", "线索笔记");
}

FText SStoryValidationPreview::GetPreviewRequirementsText() const
{
	if (SelectedPreviewType == EStoryWorkspacePreviewType::ArchiveDesk)
		return LOCTEXT("ArchiveDeskRequirements", "直接查看桌面界面，无需填写预览数据。");
	if (SelectedPreviewType == EStoryWorkspacePreviewType::PlayerNotebook)
		return LOCTEXT("NotebookPreviewRequirements", "打开完整记录本，可切换委托、物品、线索页和查看详情。添加委托DA并选择列表分类，物品选择现有物品蓝图类并填写数量；可全部留空检查空状态。选择线索时需选择Catalog Day，单条线索也可预览。停止后重启读取最新内容；这是界面预览，不执行派遣或开局流程。");
	return SelectedPreviewType == EStoryWorkspacePreviewType::CommissionDispatch
		? LOCTEXT(
			"CommissionPreviewRequirements",
			"勾选「读取指定 DA」后添加委托与执行人（按数组顺序最多前三行）。修改 DA 后停止并重新启动即可读取新内容。未勾选时使用自动临时示例。无需接取、NPC 场景角色或 StateTree；运行状态不写回 DA 或存档。")
		: LOCTEXT(
			"CluePreviewRequirements",
			"线索笔记预览需要选择一个 Day 和至少两条 Catalog 线索。");
}

EVisibility SStoryValidationPreview::GetClueConfigurationVisibility() const
{
	return SelectedPreviewType != EStoryWorkspacePreviewType::ArchiveDesk
		&& SelectedPreviewType != EStoryWorkspacePreviewType::CommissionDispatch
		? EVisibility::Visible
		: EVisibility::Collapsed;
}

FText SStoryValidationPreview::GetDefinitionLabel(const FSoftObjectPath& Path) const
{
	if (const UDayDefinition* Day = Cast<UDayDefinition>(Path.TryLoad()))
	{
		return FText::FromString(FString::Printf(
			TEXT("Day %d — %s (%s)"),
			Day->DayNumber,
			*Day->DayTitle.ToString(),
			*Path.ToString()));
	}
	if (const UClueDefinition* Clue = Cast<UClueDefinition>(Path.ResolveObject()))
	{
		return FText::FromString(FString::Printf(
			TEXT("%s — %s (%s)"),
			*Clue->ClueID.ToString(),
			*Clue->Title.ToString(),
			*Path.ToString()));
	}
	if (const UInferenceDefinition* Inference =
		Cast<UInferenceDefinition>(Path.ResolveObject()))
	{
		return FText::FromString(FString::Printf(
			TEXT("%s — %s (%s)"),
			*Inference->InferenceID.ToString(),
			*Inference->Title.ToString(),
			*Path.ToString()));
	}
	return FText::FromString(Path.ToString());
}

#if WITH_DEV_AUTOMATION_TESTS
bool SStoryValidationPreview::SetPreviewTypeForTesting(
	const EStoryWorkspacePreviewType NewType)
{
	return SetPreviewType(NewType);
}

EStoryWorkspacePreviewType SStoryValidationPreview::GetPreviewTypeForTesting() const
{
	return SelectedPreviewType;
}

FStoryCommissionPreviewRequest
SStoryValidationPreview::BuildCommissionRequestForTesting() const
{
	return BuildCommissionRequest();
}

FSoftObjectPath SStoryValidationPreview::GetMatchedInferencePathForTesting(
	const int32 Index) const
{
	return MatchedInferences.IsValidIndex(Index) && MatchedInferences[Index].IsValid()
		? *MatchedInferences[Index]
		: FSoftObjectPath();
}

bool SStoryValidationPreview::SelectDayForTesting(UDayDefinition* Day)
{
	return SelectDayPath(FSoftObjectPath(Day));
}

bool SStoryValidationPreview::SetClueCheckedForTesting(
	UClueDefinition* Clue,
	const bool bChecked)
{
	return SetClueCheckedPath(FSoftObjectPath(Clue), bChecked);
}

bool SStoryValidationPreview::IsClueCheckedForTesting(
	const UClueDefinition* Clue) const
{
	return IsClueCheckedPath(FSoftObjectPath(Clue));
}

bool SStoryValidationPreview::HasPreviewValidationErrorContainingForTesting(
	const FString& Needle) const
{
	return PreviewValidationErrors.ContainsByPredicate(
		[&Needle](const FTextItem& Error)
		{
			return Error.IsValid() && Error->ToString().Contains(Needle);
		});
}

const void* SStoryValidationPreview::GetPreviewCoordinatorIdentityForTesting() const
{
	const TSharedPtr<FStoryUIPreviewCoordinator> Coordinator =
		PreviewCoordinator.Pin();
	return Coordinator.Get();
}
#endif

#undef LOCTEXT_NAMESPACE
