#include "StoryWorkspace/StoryWorkspaceEditor.h"

#include "Editor.h"
#include "Framework/Docking/TabManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryUIPreviewCoordinator.h"
#include "StoryWorkspace/StoryWorkspaceEditorSurface.h"
#include "Subsystems/AssetEditorSubsystem.h"

#define LOCTEXT_NAMESPACE "StoryWorkspaceEditor"

const FName FStoryWorkspaceEditor::ContentTabId(TEXT("StoryWorkspace.Content"));
const FName FStoryWorkspaceEditor::NarrativeTabId(TEXT("StoryWorkspace.Narrative"));
const FName FStoryWorkspaceEditor::FlowTabId(TEXT("StoryWorkspace.Flow"));
const FName FStoryWorkspaceEditor::ValidationPreviewTabId(
	TEXT("StoryWorkspace.ValidationPreview"));

namespace
{
const FName StoryWorkspaceAppIdentifier(TEXT("DispatchStoryWorkspaceApp"));

TSharedRef<FTabManager::FLayout> CreateStoryWorkspaceDefaultLayout()
{
	return FTabManager::NewLayout(TEXT("DispatchStoryWorkspaceLayout_v1"))
		->AddArea(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Horizontal)
			->Split(
				FTabManager::NewStack()
					->SetSizeCoefficient(0.65f)
					->AddTab(FStoryWorkspaceEditor::ContentTabId, ETabState::OpenedTab)
					->SetHideTabWell(true))
			->Split(
				FTabManager::NewStack()
					->SetSizeCoefficient(0.35f)
					->AddTab(FStoryWorkspaceEditor::NarrativeTabId, ETabState::OpenedTab)
					->AddTab(FStoryWorkspaceEditor::FlowTabId, ETabState::OpenedTab)
					->AddTab(
						FStoryWorkspaceEditor::ValidationPreviewTabId,
						ETabState::OpenedTab)
					->SetForegroundTab(FStoryWorkspaceEditor::NarrativeTabId)));
}

void StopOwnedPreview(const TSharedPtr<FStoryUIPreviewCoordinator>& Coordinator)
{
	if (Coordinator.IsValid())
	{
		Coordinator->StopPreview();
	}
}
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
	StopOwnedPreview(PreviewCoordinator);
	WorkspaceSurface.Reset();
	PreviewCoordinator.Reset();
}

bool FStoryWorkspaceEditor::Initialize(
	UStoryCampaignDefinition* InCampaign,
	const TSharedPtr<IToolkitHost>& InToolkitHost)
{
	if (InCampaign == nullptr || GEditor == nullptr)
	{
		return false;
	}
	PreviewCoordinator = MakeShared<FStoryUIPreviewCoordinator>();
	WorkspaceSurface = MakeShared<FStoryWorkspaceEditorSurface>(
		InCampaign,
		PreviewCoordinator);

	const TSharedRef<FTabManager::FLayout> Layout =
		CreateStoryWorkspaceDefaultLayout();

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
void FStoryWorkspaceEditor::RegisterTabSpawners(
	const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);
	RegisteredTabManager = InTabManager;
	if (WorkspaceSurface)
	{
		WorkspaceSurface->RegisterTabSpawners(InTabManager, AssetEditorTabsCategory);
	}
}

void FStoryWorkspaceEditor::UnregisterTabSpawners(
	const TSharedRef<FTabManager>& InTabManager)
{
	if (WorkspaceSurface)
	{
		WorkspaceSurface->UnregisterTabSpawners(InTabManager);
	}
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

void FStoryWorkspaceEditor::AddReferencedObjects(FReferenceCollector& Collector)
{
	if (WorkspaceSurface)
	{
		WorkspaceSurface->AddReferencedObjects(Collector);
	}
}

FString FStoryWorkspaceEditor::GetReferencerName() const
{
	return TEXT("FStoryWorkspaceEditor");
}

#if WITH_DEV_AUTOMATION_TESTS
TSharedPtr<SWidget> FStoryWorkspaceEditor::RestoreDefaultLayoutForPureTestSeam(
	const TSharedRef<FTabManager>& InTabManager)
{
	return InTabManager->RestoreFrom(
		CreateStoryWorkspaceDefaultLayout(),
		nullptr);
}

void FStoryWorkspaceEditor::ShutdownPreviewCoordinatorForTesting(
	TSharedPtr<FStoryUIPreviewCoordinator>& InOutCoordinator)
{
	StopOwnedPreview(InOutCoordinator);
	InOutCoordinator.Reset();
}
#endif

#undef LOCTEXT_NAMESPACE
