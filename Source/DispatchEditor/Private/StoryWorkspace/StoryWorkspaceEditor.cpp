#include "StoryWorkspace/StoryWorkspaceEditor.h"

#include "Editor.h"
#include "Framework/Docking/TabManager.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/SStoryContentLibrary.h"
#include "StoryWorkspace/SStoryValidationPreview.h"
#include "StoryWorkspace/SStoryWorkspaceSummary.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "StoryWorkspaceEditor"

const FName FStoryWorkspaceEditor::ContentTabId(TEXT("StoryWorkspace.Content"));
const FName FStoryWorkspaceEditor::NarrativeTabId(TEXT("StoryWorkspace.Narrative"));
const FName FStoryWorkspaceEditor::FlowTabId(TEXT("StoryWorkspace.Flow"));
const FName FStoryWorkspaceEditor::ValidationPreviewTabId(
	TEXT("StoryWorkspace.ValidationPreview"));

namespace
{
const FName StoryWorkspaceAppIdentifier(TEXT("DispatchStoryWorkspaceApp"));
}

bool FStoryWorkspaceEditor::OpenEditor(
	UStoryCampaignDefinition* Campaign,
	TSharedPtr<IToolkitHost> InToolkitHost)
{
	if (Campaign == nullptr || GEditor == nullptr)
	{
		return false;
	}

	if (UAssetEditorSubsystem* AssetEditorSubsystem =
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
	{
		if (AssetEditorSubsystem->FindEditorForAsset(Campaign, true) != nullptr)
		{
			return true;
		}
	}

	TSharedRef<FStoryWorkspaceEditor> Editor = MakeShared<FStoryWorkspaceEditor>();
	return Editor->Initialize(Campaign, InToolkitHost);
}

FStoryWorkspaceEditor::~FStoryWorkspaceEditor()
{
	if (const TSharedPtr<FTabManager> RegisteredManager = RegisteredTabManager.Pin())
	{
		UnregisterTabSpawners(RegisteredManager.ToSharedRef());
	}
	ReleaseWidgets();
	Campaign = nullptr;
}

bool FStoryWorkspaceEditor::Initialize(
	UStoryCampaignDefinition* InCampaign,
	const TSharedPtr<IToolkitHost>& InToolkitHost)
{
	if (InCampaign == nullptr || GEditor == nullptr)
	{
		return false;
	}
	SetCampaign(InCampaign);

	const TSharedRef<FTabManager::FLayout> Layout =
		FTabManager::NewLayout(TEXT("DispatchStoryWorkspaceLayout_v1"))
		->AddArea(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Horizontal)
			->Split(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.65f)
				->AddTab(ContentTabId, ETabState::OpenedTab)
				->SetHideTabWell(true))
			->Split(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.35f)
				->AddTab(NarrativeTabId, ETabState::OpenedTab)
				->AddTab(FlowTabId, ETabState::OpenedTab)
				->AddTab(ValidationPreviewTabId, ETabState::OpenedTab)
				->SetForegroundTab(NarrativeTabId)));

	const EToolkitMode::Type Mode = InToolkitHost.IsValid()
		? EToolkitMode::WorldCentric
		: EToolkitMode::Standalone;
	InitAssetEditor(
		Mode,
		InToolkitHost,
		StoryWorkspaceAppIdentifier,
		Layout,
		true,
		true,
		InCampaign);
	return true;
}

void FStoryWorkspaceEditor::SetCampaign(UStoryCampaignDefinition* InCampaign)
{
	Campaign = InCampaign;
}

void FStoryWorkspaceEditor::RegisterTabSpawners(
	const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);
	RegisteredTabManager = InTabManager;

	InTabManager->RegisterTabSpawner(
		ContentTabId,
		FOnSpawnTab::CreateSP(this, &FStoryWorkspaceEditor::SpawnContentTab))
		.SetDisplayName(LOCTEXT("ContentTab", "Content Library"))
		.SetGroup(AssetEditorTabsCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(
		NarrativeTabId,
		FOnSpawnTab::CreateSP(this, &FStoryWorkspaceEditor::SpawnNarrativeTab))
		.SetDisplayName(LOCTEXT("NarrativeTab", "Narrative"))
		.SetGroup(AssetEditorTabsCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(
		FlowTabId,
		FOnSpawnTab::CreateSP(this, &FStoryWorkspaceEditor::SpawnFlowTab))
		.SetDisplayName(LOCTEXT("FlowTab", "Flow"))
		.SetGroup(AssetEditorTabsCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(
		ValidationPreviewTabId,
		FOnSpawnTab::CreateSP(this, &FStoryWorkspaceEditor::SpawnValidationPreviewTab))
		.SetDisplayName(LOCTEXT("ValidationPreviewTab", "Validation & Preview"))
		.SetGroup(AssetEditorTabsCategory.ToSharedRef());
}

void FStoryWorkspaceEditor::UnregisterTabSpawners(
	const TSharedRef<FTabManager>& InTabManager)
{
	InTabManager->UnregisterTabSpawner(ContentTabId);
	InTabManager->UnregisterTabSpawner(NarrativeTabId);
	InTabManager->UnregisterTabSpawner(FlowTabId);
	InTabManager->UnregisterTabSpawner(ValidationPreviewTabId);
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);

	if (RegisteredTabManager.Pin() == InTabManager)
	{
		RegisteredTabManager.Reset();
	}
}

FName FStoryWorkspaceEditor::GetToolkitFName() const
{
	return StoryWorkspaceAppIdentifier;
}

FText FStoryWorkspaceEditor::GetBaseToolkitName() const
{
	return LOCTEXT("ToolkitName", "Story Workspace");
}

FString FStoryWorkspaceEditor::GetWorldCentricTabPrefix() const
{
	return LOCTEXT("WorldCentricPrefix", "Story Workspace ").ToString();
}

FLinearColor FStoryWorkspaceEditor::GetWorldCentricTabColorScale() const
{
	return FLinearColor(0.24f, 0.10f, 0.45f, 0.5f);
}

bool FStoryWorkspaceEditor::IncludeAssetInRestoreOpenAssetsPrompt(UObject* Asset) const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bNonWindowTestToolkit)
	{
		return false;
	}
#endif
	return FAssetEditorToolkit::IncludeAssetInRestoreOpenAssetsPrompt(Asset);
}

void FStoryWorkspaceEditor::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(Campaign);
}

FString FStoryWorkspaceEditor::GetReferencerName() const
{
	return TEXT("FStoryWorkspaceEditor");
}

void FStoryWorkspaceEditor::ReleaseWidgets()
{
	ContentWidget.Reset();
	NarrativeWidget.Reset();
	FlowWidget.Reset();
	ValidationWidget.Reset();
}

TSharedRef<SStoryContentLibrary> FStoryWorkspaceEditor::GetOrCreateContentWidget()
{
	if (!ContentWidget.IsValid())
	{
		SAssignNew(ContentWidget, SStoryContentLibrary).Campaign(Campaign);
	}
	return ContentWidget.ToSharedRef();
}

TSharedRef<SStoryWorkspaceSummary> FStoryWorkspaceEditor::GetOrCreateNarrativeWidget()
{
	if (!NarrativeWidget.IsValid())
	{
		SAssignNew(NarrativeWidget, SStoryWorkspaceSummary)
			.Campaign(Campaign)
			.Mode(EStoryWorkspaceSummaryMode::Narrative);
	}
	return NarrativeWidget.ToSharedRef();
}

TSharedRef<SStoryWorkspaceSummary> FStoryWorkspaceEditor::GetOrCreateFlowWidget()
{
	if (!FlowWidget.IsValid())
	{
		SAssignNew(FlowWidget, SStoryWorkspaceSummary)
			.Campaign(Campaign)
			.Mode(EStoryWorkspaceSummaryMode::Flow);
	}
	return FlowWidget.ToSharedRef();
}

TSharedRef<SStoryValidationPreview> FStoryWorkspaceEditor::GetOrCreateValidationWidget()
{
	if (!ValidationWidget.IsValid())
	{
		SAssignNew(ValidationWidget, SStoryValidationPreview).Campaign(Campaign);
	}
	return ValidationWidget.ToSharedRef();
}

TSharedRef<SDockTab> FStoryWorkspaceEditor::SpawnContentTab(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == ContentTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("ContentTabLabel", "Content Library"))
		[GetOrCreateContentWidget()];
}

TSharedRef<SDockTab> FStoryWorkspaceEditor::SpawnNarrativeTab(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == NarrativeTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("NarrativeTabLabel", "Narrative"))
		[GetOrCreateNarrativeWidget()];
}

TSharedRef<SDockTab> FStoryWorkspaceEditor::SpawnFlowTab(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == FlowTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("FlowTabLabel", "Flow"))
		[GetOrCreateFlowWidget()];
}

TSharedRef<SDockTab> FStoryWorkspaceEditor::SpawnValidationPreviewTab(
	const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == ValidationPreviewTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("ValidationPreviewTabLabel", "Validation & Preview"))
		[GetOrCreateValidationWidget()];
}

#if WITH_DEV_AUTOMATION_TESTS
TSharedPtr<FStoryWorkspaceEditor> FStoryWorkspaceEditor::CreateForTesting(
	UStoryCampaignDefinition* InCampaign)
{
	if (InCampaign == nullptr)
	{
		return nullptr;
	}
	TSharedPtr<FStoryWorkspaceEditor> Editor = MakeShared<FStoryWorkspaceEditor>();
	Editor->SetCampaign(InCampaign);
	Editor->bNonWindowTestToolkit = true;
	if (GEditor == nullptr)
	{
		return nullptr;
	}
	UAssetEditorSubsystem* AssetEditorSubsystem =
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
	if (AssetEditorSubsystem == nullptr)
	{
		return nullptr;
	}
	AssetEditorSubsystem->NotifyAssetOpened(InCampaign, Editor.Get());
	return Editor;
}

UStoryContentCatalog* FStoryWorkspaceEditor::GetContentCatalogForTesting() const
{
	return Campaign != nullptr ? Campaign->ContentCatalog.Get() : nullptr;
}

TSharedPtr<SStoryContentLibrary> FStoryWorkspaceEditor::CreateContentWidgetForTesting()
{
	return GetOrCreateContentWidget();
}
#endif

#undef LOCTEXT_NAMESPACE
