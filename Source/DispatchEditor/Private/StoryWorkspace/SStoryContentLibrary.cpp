#include "StoryWorkspace/SStoryContentLibrary.h"

#include "AssetRegistry/AssetData.h"
#include "Commission/CommissionDefinition.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "IDetailsView.h"
#include "IContentBrowserSingleton.h"
#include "Interfaces/IMainFrameModule.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#include "NPC/NPCDefinition.h"
#include "PropertyEditorModule.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "ScopedTransaction.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "SStoryContentLibrary"

struct FStoryContentCategoryListEntry
{
	EStoryContentCategory Category = EStoryContentCategory::Letter;
	FText Label;
};

struct FStoryContentValidationListEntry
{
	FStoryContentValidationMessage Message;
};

namespace
{
const FText ItemUnavailableText = LOCTEXT("ItemUnavailable", "物品尚未迁移为正式 Definition");

UClass* GetCategoryClass(const EStoryContentCategory Category)
{
	switch (Category)
	{
	case EStoryContentCategory::Letter: return ULetterDefinition::StaticClass();
	case EStoryContentCategory::Dialogue: return UDialogueDefinition::StaticClass();
	case EStoryContentCategory::NPC: return UNPCDefinition::StaticClass();
	case EStoryContentCategory::Clue: return UClueDefinition::StaticClass();
	case EStoryContentCategory::Inference: return UInferenceDefinition::StaticClass();
	case EStoryContentCategory::Commission: return UCommissionDefinition::StaticClass();
	case EStoryContentCategory::Day: return UDayDefinition::StaticClass();
	case EStoryContentCategory::Item:
	default: return nullptr;
	}
}

FText SeverityText(const EStoryContentValidationSeverity Severity)
{
	switch (Severity)
	{
	case EStoryContentValidationSeverity::Error: return LOCTEXT("ErrorSeverity", "错误");
	case EStoryContentValidationSeverity::Warning: return LOCTEXT("WarningSeverity", "警告");
	case EStoryContentValidationSeverity::Info:
	default: return LOCTEXT("InfoSeverity", "信息");
	}
}

struct FScannedContentEntry
{
	FStoryContentListItem Item;
	bool bRegister = true;
};
}

bool FStoryContentLibraryCommandTransaction::Execute(
	UObject* PrimaryObject,
	const FText& TransactionText,
	TFunctionRef<bool()> Mutation)
{
	FScopedTransaction Transaction(TEXT("StoryContentLibrary"), TransactionText, PrimaryObject);
	if (!Mutation())
	{
		Transaction.Cancel();
		return false;
	}
	return true;
}

void SStoryContentLibrary::Construct(const FArguments& InArgs)
{
	Campaign = InArgs._Campaign;
	OnSelectionChanged = InArgs._OnSelectionChanged;

	auto AddCategory = [this](const EStoryContentCategory Category, const FText& Label)
	{
		TSharedPtr<FStoryContentCategoryListEntry> Entry = MakeShared<FStoryContentCategoryListEntry>();
		Entry->Category = Category;
		Entry->Label = Label;
		Categories.Add(MoveTemp(Entry));
	};
	AddCategory(EStoryContentCategory::Letter, LOCTEXT("Letter", "信件"));
	AddCategory(EStoryContentCategory::Dialogue, LOCTEXT("Dialogue", "对话"));
	AddCategory(EStoryContentCategory::NPC, LOCTEXT("NPC", "NPC"));
	AddCategory(EStoryContentCategory::Clue, LOCTEXT("Clue", "线索"));
	AddCategory(EStoryContentCategory::Inference, LOCTEXT("Inference", "推论"));
	AddCategory(EStoryContentCategory::Commission, LOCTEXT("Commission", "委托"));
	AddCategory(EStoryContentCategory::Item, LOCTEXT("Item", "物品"));
	AddCategory(EStoryContentCategory::Day, LOCTEXT("Day", "日期与撰写"));

	FDetailsViewArgs DetailsArgs;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsArgs.bAllowSearch = true;
	DetailsArgs.bHideSelectionTip = false;
	DetailsView = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"))
		.CreateDetailView(DetailsArgs);

	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Vertical)
		+ SSplitter::Slot()
		.Value(0.75f)
		[
			SNew(SSplitter)
			.Orientation(Orient_Horizontal)
			+ SSplitter::Slot()
			.Value(0.16f)
			[
				SNew(SBorder)
				.Padding(4.0f)
				[
					SAssignNew(CategoryListView, SListView<TSharedPtr<FStoryContentCategoryListEntry>>)
					.ListItemsSource(&Categories)
					.OnGenerateRow(this, &SStoryContentLibrary::GenerateCategoryRow)
					.OnSelectionChanged(this, &SStoryContentLibrary::HandleCategorySelectionChanged)
					.SelectionMode(ESelectionMode::Single)
				]
			]
			+ SSplitter::Slot()
			.Value(0.49f)
			[
				SNew(SBorder)
				.Padding(4.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SSearchBox)
						.HintText(LOCTEXT("SearchHint", "搜索名称、ID 或路径"))
						.OnTextChanged(this, &SStoryContentLibrary::HandleSearchChanged)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 4.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
						[
							SNew(SButton).Text(LOCTEXT("New", "新建"))
							.IsEnabled(this, &SStoryContentLibrary::AreContentActionsEnabled)
							.OnClicked(this, &SStoryContentLibrary::HandleNew)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
						[
							SNew(SButton).Text(LOCTEXT("AddExisting", "添加已有"))
							.IsEnabled(this, &SStoryContentLibrary::AreContentActionsEnabled)
							.OnClicked(this, &SStoryContentLibrary::HandleAddExisting)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
						[
							SNew(SButton).Text(LOCTEXT("Scan", "扫描未登记"))
							.IsEnabled(this, &SStoryContentLibrary::AreContentActionsEnabled)
							.OnClicked(this, &SStoryContentLibrary::HandleScan)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
						[
							SNew(SButton).Text(LOCTEXT("Remove", "移出目录"))
							.IsEnabled(this, &SStoryContentLibrary::HasSelectedPath)
							.OnClicked(this, &SStoryContentLibrary::HandleRemove)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton).Text(LOCTEXT("Locate", "定位"))
							.IsEnabled(this, &SStoryContentLibrary::HasLoadedSelection)
							.OnClicked(this, &SStoryContentLibrary::HandleLocate)
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(2.0f, 8.0f)
					[
						SNew(STextBlock)
						.Text(ItemUnavailableText)
						.Visibility_Lambda([this]()
						{
							return IsItemUnavailable() ? EVisibility::Visible : EVisibility::Collapsed;
						})
					]
					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					[
						SAssignNew(ContentListView, SListView<TSharedPtr<FStoryContentListItem>>)
						.ListItemsSource(&DisplayedItems)
						.OnGenerateRow(this, &SStoryContentLibrary::GenerateContentRow)
						.OnSelectionChanged(this, &SStoryContentLibrary::HandleContentSelectionChanged)
						.SelectionMode(ESelectionMode::Single)
						.Visibility_Lambda([this]()
						{
							return IsItemUnavailable() ? EVisibility::Collapsed : EVisibility::Visible;
						})
					]
				]
			]
			+ SSplitter::Slot()
			.Value(0.35f)
			[
				SNew(SBorder)
				.Padding(4.0f)
				[
					DetailsView.ToSharedRef()
				]
			]
		]
		+ SSplitter::Slot()
		.Value(0.25f)
		[
			SNew(SBorder)
			.Padding(4.0f)
			[
				SAssignNew(ValidationListView, SListView<TSharedPtr<FStoryContentValidationListEntry>>)
				.ListItemsSource(&ValidationMessages)
				.OnGenerateRow(this, &SStoryContentLibrary::GenerateValidationRow)
				.SelectionMode(ESelectionMode::None)
			]
		]
	];

	if (Categories.Num() > 0)
	{
		CategoryListView->SetSelection(Categories[0], ESelectInfo::Direct);
	}
	else
	{
		RefreshContent();
		RefreshValidation();
	}

	PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(
		SharedThis(this), &SStoryContentLibrary::HandleObjectPropertyChanged);
}

SStoryContentLibrary::~SStoryContentLibrary()
{
	if (PropertyChangedHandle.IsValid())
	{
		FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
		PropertyChangedHandle.Reset();
	}
	if (DetailsView.IsValid())
	{
		DetailsView->SetObject(nullptr);
	}
	DetailsView.Reset();
}

UObject* SStoryContentLibrary::GetSelectedAsset() const
{
	return SelectedAsset.Get();
}

bool SStoryContentLibrary::AreContentActionsEnabled() const
{
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	return ValidCampaign != nullptr
		&& ValidCampaign->ContentCatalog != nullptr
		&& GetCategoryClass(SelectedCategory) != nullptr;
}

bool SStoryContentLibrary::HasSelectedPath() const
{
	return SelectedAssetPath.IsValid();
}

bool SStoryContentLibrary::HasLoadedSelection() const
{
	return GetSelectedAsset() != nullptr;
}

TSharedRef<ITableRow> SStoryContentLibrary::GenerateCategoryRow(
	TSharedPtr<FStoryContentCategoryListEntry> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FStoryContentCategoryListEntry>>, OwnerTable)
		.Padding(4.0f)
		[
			SNew(STextBlock).Text(Item.IsValid() ? Item->Label : FText::GetEmpty())
		];
}

TSharedRef<ITableRow> SStoryContentLibrary::GenerateContentRow(
	TSharedPtr<FStoryContentListItem> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	FText Marker;
	if (Item.IsValid())
	{
		for (const TSharedPtr<FStoryContentValidationListEntry>& Validation : ValidationMessages)
		{
			if (Validation.IsValid() && Validation->Message.AssetPath == Item->AssetPath)
			{
				Marker = SeverityText(Validation->Message.Severity);
				break;
			}
		}
	}

	return SNew(STableRow<TSharedPtr<FStoryContentListItem>>, OwnerTable)
		.Padding(3.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.27f)
			[
				SNew(STextBlock).Text(Item.IsValid() ? Item->DisplayName : FText::GetEmpty())
			]
			+ SHorizontalBox::Slot().FillWidth(0.20f)
			[
				SNew(STextBlock).Text(Item.IsValid() ? FText::FromName(Item->ContentID) : FText::GetEmpty())
			]
			+ SHorizontalBox::Slot().FillWidth(0.43f)
			[
				SNew(STextBlock).Text(Item.IsValid() ? FText::FromString(Item->AssetPath.ToString()) : FText::GetEmpty())
			]
			+ SHorizontalBox::Slot().FillWidth(0.10f)
			[
				SNew(STextBlock).Text(Marker)
			]
		];
}

TSharedRef<ITableRow> SStoryContentLibrary::GenerateValidationRow(
	TSharedPtr<FStoryContentValidationListEntry> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	const FStoryContentValidationMessage* Message = Item.IsValid() ? &Item->Message : nullptr;
	return SNew(STableRow<TSharedPtr<FStoryContentValidationListEntry>>, OwnerTable)
		.Padding(3.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(STextBlock).Text(Message ? SeverityText(Message->Severity) : FText::GetEmpty())
			]
			+ SHorizontalBox::Slot().FillWidth(0.7f)
			[
				SNew(STextBlock).Text(Message ? Message->Message : FText::GetEmpty())
			]
			+ SHorizontalBox::Slot().FillWidth(0.3f)
			[
				SNew(STextBlock).Text(Message ? FText::FromString(Message->AssetPath.ToString()) : FText::GetEmpty())
			]
		];
}

void SStoryContentLibrary::HandleCategorySelectionChanged(
	TSharedPtr<FStoryContentCategoryListEntry> Item,
	ESelectInfo::Type SelectInfo)
{
	if (!Item.IsValid())
	{
		return;
	}
	SelectedCategory = Item->Category;
	RefreshContent();
	RefreshValidation();
}

void SStoryContentLibrary::HandleContentSelectionChanged(
	TSharedPtr<FStoryContentListItem> Item,
	ESelectInfo::Type SelectInfo)
{
	SetSelectedContent(MoveTemp(Item), true);
}

void SStoryContentLibrary::HandleSearchChanged(const FText& InSearchText)
{
	SearchText = InSearchText.ToString();
	RefreshContent(SelectedAssetPath);
}

void SStoryContentLibrary::HandleObjectPropertyChanged(
	UObject* Object,
	FPropertyChangedEvent& PropertyChangedEvent)
{
	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (Object == nullptr || ValidCampaign == nullptr)
	{
		return;
	}
	if (Object == SelectedAsset.Get() || Object == ValidCampaign || Object == ValidCampaign->ContentCatalog)
	{
		RefreshContent(SelectedAssetPath);
		RefreshValidation();
	}
}

void SStoryContentLibrary::RefreshContent(const FSoftObjectPath& PreferredSelection)
{
	DisplayedItems.Reset();
	FText Error;
	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	UStoryContentCatalog* Catalog = ValidCampaign != nullptr ? ValidCampaign->ContentCatalog : nullptr;
	for (FStoryContentListItem& Item : Service.GetItems(Catalog, SelectedCategory, SearchText, &Error))
	{
		DisplayedItems.Add(MakeShared<FStoryContentListItem>(MoveTemp(Item)));
	}
	if (ContentListView.IsValid())
	{
		ContentListView->RequestListRefresh();
	}

	TSharedPtr<FStoryContentListItem> Selection;
	if (PreferredSelection.IsValid())
	{
		const TSharedPtr<FStoryContentListItem>* FoundSelection = DisplayedItems.FindByPredicate(
			[&PreferredSelection](const TSharedPtr<FStoryContentListItem>& Item)
		{
			return Item.IsValid() && Item->AssetPath == PreferredSelection;
		});
		if (FoundSelection != nullptr)
		{
			Selection = *FoundSelection;
		}
	}
	if (Selection.IsValid() && ContentListView.IsValid())
	{
		ContentListView->SetSelection(Selection, ESelectInfo::Direct);
	}
	else
	{
		if (ContentListView.IsValid())
		{
			ContentListView->ClearSelection();
		}
		SetSelectedContent(nullptr, true);
	}
}

void SStoryContentLibrary::RefreshValidation()
{
	ValidationMessages.Reset();
	for (FStoryContentValidationMessage& Message : Service.ValidateWorkspace(Campaign.Get(), SelectedCategory))
	{
		TSharedPtr<FStoryContentValidationListEntry> Entry = MakeShared<FStoryContentValidationListEntry>();
		Entry->Message = MoveTemp(Message);
		ValidationMessages.Add(MoveTemp(Entry));
	}
	if (ValidationListView.IsValid())
	{
		ValidationListView->RequestListRefresh();
	}
	if (ContentListView.IsValid())
	{
		ContentListView->RequestListRefresh();
	}
}

void SStoryContentLibrary::SetSelectedContent(
	TSharedPtr<FStoryContentListItem> Item,
	const bool bNotify)
{
	const FSoftObjectPath PreviousPath = SelectedAssetPath;
	const FSoftObjectPath NewPath = Item.IsValid() ? Item->AssetPath : FSoftObjectPath();
	UObject* Asset = nullptr;
	if (NewPath.IsValid())
	{
		Asset = NewPath.ResolveObject();
		if (Asset == nullptr)
		{
			Asset = NewPath.TryLoad();
		}
	}
	SelectedAssetPath = NewPath;
	SelectedAsset = Asset;
	if (DetailsView.IsValid())
	{
		DetailsView->SetObject(Asset);
	}
	if (bNotify && NewPath != PreviousPath)
	{
		OnSelectionChanged.ExecuteIfBound(Asset);
	}
}

TSharedPtr<SWindow> SStoryContentLibrary::ResolveDialogParentWindow() const
{
	if (!FSlateApplication::IsInitialized())
	{
		return nullptr;
	}
	if (const TSharedPtr<SWindow> WidgetWindow =
		FSlateApplication::Get().FindWidgetWindow(AsShared()))
	{
		return WidgetWindow;
	}
	if (FModuleManager::Get().IsModuleLoaded(TEXT("MainFrame")))
	{
		if (const TSharedPtr<SWindow> MainFrameWindow = IMainFrameModule::Get().GetParentWindow())
		{
			return MainFrameWindow;
		}
	}
	return FSlateApplication::Get().GetActiveTopLevelWindow();
}

void SStoryContentLibrary::ShowError(const FText& Error) const
{
	if (!Error.IsEmpty())
	{
		FMessageDialog::Open(EAppMsgType::Ok, Error);
	}
}

FReply SStoryContentLibrary::HandleNew()
{
	if (!AreContentActionsEnabled())
	{
		return FReply::Handled();
	}

	FSaveAssetDialogConfig DialogConfig;
	DialogConfig.DialogTitleOverride = LOCTEXT("CreateAssetTitle", "新建故事内容");
	DialogConfig.DefaultPath = GetDefault<UStoryWorkspaceEditorSettings>()->ContentScanRoot.Path;
	DialogConfig.DefaultAssetName = TEXT("DA_StoryContent_New");
	DialogConfig.AssetClassNames.Add(GetCategoryClass(SelectedCategory)->GetClassPathName());
	DialogConfig.WindowOverride = ResolveDialogParentWindow();
	const FString ObjectPath = FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"))
		.Get()
		.CreateModalSaveAssetDialog(DialogConfig);
	if (ObjectPath.IsEmpty())
	{
		return FReply::Handled();
	}

	const FString LongPackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
	const FString AssetName = FPackageName::ObjectPathToObjectName(ObjectPath);
	const FString PackagePath = FPackageName::GetLongPackagePath(LongPackageName);
	UObject* CreatedAsset = nullptr;
	FText Error;
	if (!CreateNewAtPath(PackagePath, AssetName, CreatedAsset, Error))
	{
		ShowError(Error);
		return FReply::Handled();
	}
	return FReply::Handled();
}

bool SStoryContentLibrary::CreateNewAtPath(
	const FString& PackagePath,
	const FString& AssetName,
	UObject*& OutAsset,
	FText& OutError)
{
	OutAsset = nullptr;
	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->ContentCatalog == nullptr)
	{
		OutError = LOCTEXT("CreateMissingCatalog", "A content Catalog is required.");
		return false;
	}

	UObject* CreatedAsset = nullptr;
	if (!Service.CreateUnregisteredAsset(SelectedCategory, PackagePath, AssetName, CreatedAsset, OutError))
	{
		return false;
	}
	if (!FStoryContentLibraryCommandTransaction::Execute(
		ValidCampaign->ContentCatalog,
		LOCTEXT("CreateTransaction", "新建故事内容"),
		[this, ValidCampaign, CreatedAsset, &OutError]()
		{
			return Service.AddExisting(ValidCampaign->ContentCatalog, SelectedCategory, CreatedAsset, OutError);
		}))
	{
		Service.RollBackCreatedUnregisteredAsset(CreatedAsset);
		return false;
	}

	OutAsset = CreatedAsset;
	RefreshContent(FSoftObjectPath(CreatedAsset));
	RefreshValidation();
	return true;
}

FReply SStoryContentLibrary::HandleAddExisting()
{
	if (!AreContentActionsEnabled())
	{
		return FReply::Handled();
	}

	FOpenAssetDialogConfig DialogConfig;
	DialogConfig.DialogTitleOverride = LOCTEXT("AddAssetTitle", "添加已有故事内容");
	DialogConfig.DefaultPath = GetDefault<UStoryWorkspaceEditorSettings>()->ContentScanRoot.Path;
	DialogConfig.AssetClassNames.Add(GetCategoryClass(SelectedCategory)->GetClassPathName());
	DialogConfig.bAllowMultipleSelection = false;
	DialogConfig.WindowOverride = ResolveDialogParentWindow();
	const TArray<FAssetData> SelectedAssets =
		FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"))
		.Get()
		.CreateModalOpenAssetDialog(DialogConfig);
	if (SelectedAssets.Num() == 0)
	{
		return FReply::Handled();
	}

	UObject* Asset = SelectedAssets[0].GetAsset();
	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->ContentCatalog == nullptr)
	{
		return FReply::Handled();
	}
	FText Error;
	if (!FStoryContentLibraryCommandTransaction::Execute(
		ValidCampaign->ContentCatalog,
		LOCTEXT("AddExistingTransaction", "添加故事内容"),
		[this, ValidCampaign, Asset, &Error]()
		{
			return Service.AddExisting(ValidCampaign->ContentCatalog, SelectedCategory, Asset, Error);
		}))
	{
		ShowError(Error);
		return FReply::Handled();
	}
	RefreshContent(FSoftObjectPath(Asset));
	RefreshValidation();
	return FReply::Handled();
}

FReply SStoryContentLibrary::HandleScan()
{
	if (!AreContentActionsEnabled())
	{
		return FReply::Handled();
	}

	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->ContentCatalog == nullptr)
	{
		return FReply::Handled();
	}
	FText Error;
	const TArray<FStoryContentListItem> Candidates = Service.ScanUnregistered(
		ValidCampaign->ContentCatalog, SelectedCategory, Error);
	if (!Error.IsEmpty())
	{
		ShowError(Error);
		return FReply::Handled();
	}
	if (Candidates.Num() == 0)
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("NoCandidates", "没有发现未登记内容。"));
		return FReply::Handled();
	}

	TArray<TSharedPtr<FScannedContentEntry>> ScanEntries;
	for (const FStoryContentListItem& Candidate : Candidates)
	{
		TSharedPtr<FScannedContentEntry> Entry = MakeShared<FScannedContentEntry>();
		Entry->Item = Candidate;
		ScanEntries.Add(MoveTemp(Entry));
	}

	bool bConfirmed = false;
	TSharedRef<SWindow> Window = SNew(SWindow)
		.Title(LOCTEXT("ScanWindowTitle", "扫描未登记内容"))
		.ClientSize(FVector2D(720.0f, 480.0f))
		.SupportsMaximize(false)
		.SupportsMinimize(false);
	const TWeakPtr<SWindow> WeakWindow = Window;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (const TSharedPtr<FScannedContentEntry>& Entry : ScanEntries)
	{
		Rows->AddSlot()
		.AutoHeight()
		.Padding(2.0f)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([Entry]()
			{
				return Entry->bRegister ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
			})
			.OnCheckStateChanged_Lambda([Entry](const ECheckBoxState State)
			{
				Entry->bRegister = State == ECheckBoxState::Checked;
			})
			[
				SNew(STextBlock).Text(FText::FromString(Entry->Item.AssetPath.ToString()))
			]
		];
	}
	Window->SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.0f).Padding(8.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()[Rows]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(8.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("BatchRegister", "批量登记"))
				.OnClicked_Lambda([&bConfirmed, WeakWindow]()
				{
					bConfirmed = true;
					if (const TSharedPtr<SWindow> PinnedWindow = WeakWindow.Pin())
					{
						PinnedWindow->RequestDestroyWindow();
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("Cancel", "取消"))
				.OnClicked_Lambda([WeakWindow]()
				{
					if (const TSharedPtr<SWindow> PinnedWindow = WeakWindow.Pin())
					{
						PinnedWindow->RequestDestroyWindow();
					}
					return FReply::Handled();
				})
			]
		]);
	FSlateApplication::Get().AddModalWindow(Window, ResolveDialogParentWindow());
	if (!bConfirmed)
	{
		return FReply::Handled();
	}
	ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->ContentCatalog == nullptr)
	{
		return FReply::Handled();
	}
	if (!ScanEntries.ContainsByPredicate([](const TSharedPtr<FScannedContentEntry>& Entry)
	{
		return Entry.IsValid() && Entry->bRegister;
	}))
	{
		return FReply::Handled();
	}

	FSoftObjectPath LastAddedPath;
	const bool bAddedAny = FStoryContentLibraryCommandTransaction::Execute(
		ValidCampaign->ContentCatalog,
		LOCTEXT("ScanTransaction", "批量登记故事内容"),
		[this, ValidCampaign, &ScanEntries, &LastAddedPath, &Error]()
		{
			bool bAddedAny = false;
			for (const TSharedPtr<FScannedContentEntry>& Entry : ScanEntries)
			{
				if (!Entry->bRegister)
				{
					continue;
				}
				UObject* Asset = Entry->Item.AssetPath.TryLoad();
				if (!Service.AddExisting(ValidCampaign->ContentCatalog, SelectedCategory, Asset, Error))
				{
					ShowError(Error);
					continue;
				}
				bAddedAny = true;
				LastAddedPath = Entry->Item.AssetPath;
			}
			return bAddedAny;
		});
	if (!bAddedAny)
	{
		return FReply::Handled();
	}
	RefreshContent(LastAddedPath);
	RefreshValidation();
	return FReply::Handled();
}

FReply SStoryContentLibrary::HandleRemove()
{
	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->ContentCatalog == nullptr || !HasSelectedPath())
	{
		return FReply::Handled();
	}
	if (FMessageDialog::Open(
		EAppMsgType::YesNo,
		LOCTEXT("RemoveConfirmation", "只从目录移除引用，不删除资产。继续？")) != EAppReturnType::Yes)
	{
		return FReply::Handled();
	}

	FText Error;
	if (!RemoveSelectedReference(Error))
	{
		ShowError(Error);
	}
	return FReply::Handled();
}

bool SStoryContentLibrary::RemoveSelectedReference(FText& OutError)
{
	UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->ContentCatalog == nullptr)
	{
		OutError = LOCTEXT("RemoveMissingCatalog", "A content Catalog is required.");
		return false;
	}
	if (!SelectedAssetPath.IsValid())
	{
		OutError = LOCTEXT("RemoveMissingSelection", "A selected content path is required.");
		return false;
	}
	if (!FStoryContentLibraryCommandTransaction::Execute(
		ValidCampaign->ContentCatalog,
		LOCTEXT("RemoveTransaction", "移出故事内容"),
		[this, ValidCampaign, &OutError]()
		{
			return Service.RemoveReference(ValidCampaign->ContentCatalog, SelectedAssetPath, OutError);
		}))
	{
		return false;
	}
	RefreshContent();
	RefreshValidation();
	return true;
}

FReply SStoryContentLibrary::HandleLocate()
{
	if (UObject* Asset = GetSelectedAsset(); Asset != nullptr && GEditor != nullptr)
	{
		TArray<UObject*> Objects{Asset};
		GEditor->SyncBrowserToObjects(Objects);
	}
	return FReply::Handled();
}

#if WITH_DEV_AUTOMATION_TESTS
void SStoryContentLibrary::SetSelectedCategoryForTesting(const EStoryContentCategory Category)
{
	const TSharedPtr<FStoryContentCategoryListEntry>* Entry = Categories.FindByPredicate(
		[Category](const TSharedPtr<FStoryContentCategoryListEntry>& Candidate)
		{
			return Candidate.IsValid() && Candidate->Category == Category;
		});
	if (Entry != nullptr && CategoryListView.IsValid())
	{
		CategoryListView->SetSelection(*Entry, ESelectInfo::Direct);
	}
}

void SStoryContentLibrary::RefreshForTesting()
{
	RefreshContent(SelectedAssetPath);
	RefreshValidation();
}

bool SStoryContentLibrary::SelectAssetForTesting(const FSoftObjectPath& AssetPath)
{
	const TSharedPtr<FStoryContentListItem>* Item = DisplayedItems.FindByPredicate(
		[&AssetPath](const TSharedPtr<FStoryContentListItem>& Candidate)
		{
			return Candidate.IsValid() && Candidate->AssetPath == AssetPath;
		});
	if (Item == nullptr || !ContentListView.IsValid())
	{
		return false;
	}
	ContentListView->SetSelection(*Item, ESelectInfo::Direct);
	return SelectedAssetPath == AssetPath;
}

void SStoryContentLibrary::SetSearchTextForTesting(const FString& InSearchText)
{
	HandleSearchChanged(FText::FromString(InSearchText));
}

bool SStoryContentLibrary::RemoveSelectedReferenceForTesting()
{
	FText Error;
	return RemoveSelectedReference(Error);
}

bool SStoryContentLibrary::CreateNewAtPathForTesting(
	const FString& PackagePath,
	const FString& AssetName,
	UObject*& OutAsset,
	FText& OutError)
{
	return CreateNewAtPath(PackagePath, AssetName, OutAsset, OutError);
}

UObject* SStoryContentLibrary::GetDetailsObjectForTesting() const
{
	if (!DetailsView.IsValid())
	{
		return nullptr;
	}
	const TArray<TWeakObjectPtr<UObject>>& SelectedObjects = DetailsView->GetSelectedObjects();
	return SelectedObjects.Num() == 1 ? SelectedObjects[0].Get() : nullptr;
}

TSharedPtr<SWindow> SStoryContentLibrary::GetDialogParentWindowForTesting() const
{
	return ResolveDialogParentWindow();
}
#endif

#undef LOCTEXT_NAMESPACE
