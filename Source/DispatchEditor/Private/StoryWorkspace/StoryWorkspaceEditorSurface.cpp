#include "StoryWorkspace/StoryWorkspaceEditorSurface.h"

#include "Framework/Docking/TabManager.h"
#include "Framework/Docking/WorkspaceItem.h"
#include "StoryWorkspace/SStoryContentLibrary.h"
#include "StoryWorkspace/SStoryValidationPreview.h"
#include "StoryWorkspace/SStoryWorkspaceSummary.h"
#include "StoryWorkspace/StoryWorkspaceEditor.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "StoryWorkspaceEditorSurface"

namespace
{
void ConfigureTabSpawner(
	FTabSpawnerEntry& Entry,
	const FText& DisplayName,
	const TSharedPtr<FWorkspaceItem>& TabGroup)
{
	Entry.SetDisplayName(DisplayName);
	if (TabGroup.IsValid())
	{
		Entry.SetGroup(TabGroup.ToSharedRef());
	}
}
}

FStoryWorkspaceEditorSurface::FStoryWorkspaceEditorSurface(
	UStoryCampaignDefinition* InCampaign,
	TSharedPtr<FStoryUIPreviewCoordinator> InPreviewCoordinator)
	: Campaign(InCampaign)
	, PreviewCoordinator(MoveTemp(InPreviewCoordinator))
{
}

FStoryWorkspaceEditorSurface::~FStoryWorkspaceEditorSurface()
{
	if (const TSharedPtr<FTabManager> RegisteredManager = RegisteredTabManager.Pin())
	{
		UnregisterTabSpawners(RegisteredManager.ToSharedRef());
	}
	ReleaseWidgets();
	Campaign = nullptr;
}

void FStoryWorkspaceEditorSurface::RegisterTabSpawners(
	const TSharedRef<FTabManager>& InTabManager,
	const TSharedPtr<FWorkspaceItem>& InTabGroup)
{
	RegisteredTabManager = InTabManager;

	ConfigureTabSpawner(
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::ContentTabId,
			FOnSpawnTab::CreateRaw(
				this,
				&FStoryWorkspaceEditorSurface::SpawnContentTab)),
		LOCTEXT("ContentTab", "Content Library"),
		InTabGroup);
	ConfigureTabSpawner(
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::NarrativeTabId,
			FOnSpawnTab::CreateRaw(
				this,
				&FStoryWorkspaceEditorSurface::SpawnNarrativeTab)),
		LOCTEXT("NarrativeTab", "Narrative"),
		InTabGroup);
	ConfigureTabSpawner(
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::FlowTabId,
			FOnSpawnTab::CreateRaw(
				this,
				&FStoryWorkspaceEditorSurface::SpawnFlowTab)),
		LOCTEXT("FlowTab", "Flow"),
		InTabGroup);
	ConfigureTabSpawner(
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::ValidationPreviewTabId,
			FOnSpawnTab::CreateRaw(
				this,
				&FStoryWorkspaceEditorSurface::SpawnValidationPreviewTab)),
		LOCTEXT("ValidationPreviewTab", "Validation & Preview"),
		InTabGroup);
}

void FStoryWorkspaceEditorSurface::UnregisterTabSpawners(
	const TSharedRef<FTabManager>& InTabManager)
{
	InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::ContentTabId);
	InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::NarrativeTabId);
	InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::FlowTabId);
	InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::ValidationPreviewTabId);

	if (RegisteredTabManager.Pin() == InTabManager)
	{
		RegisteredTabManager.Reset();
	}
}

UStoryCampaignDefinition* FStoryWorkspaceEditorSurface::GetCampaign() const
{
	return Campaign;
}

TSharedPtr<SStoryContentLibrary> FStoryWorkspaceEditorSurface::GetContentWidget() const
{
	return ContentWidget;
}

TSharedPtr<SStoryValidationPreview> FStoryWorkspaceEditorSurface::GetValidationWidget() const
{
	return ValidationWidget.Pin();
}

bool FStoryWorkspaceEditorSurface::AreAllWorkspaceWidgetsConstructed() const
{
	return ContentWidget.IsValid()
		&& NarrativeWidget.IsValid()
		&& FlowWidget.IsValid()
		&& ValidationWidget.IsValid();
}

void FStoryWorkspaceEditorSurface::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(Campaign);
}

void FStoryWorkspaceEditorSurface::ReleaseWidgets()
{
	ContentWidget.Reset();
	NarrativeWidget.Reset();
	FlowWidget.Reset();
	ValidationWidget.Reset();
}

TSharedRef<SStoryContentLibrary> FStoryWorkspaceEditorSurface::GetOrCreateContentWidget()
{
	if (!ContentWidget.IsValid())
	{
		SAssignNew(ContentWidget, SStoryContentLibrary).Campaign(Campaign);
	}
	return ContentWidget.ToSharedRef();
}

TSharedRef<SStoryWorkspaceSummary>
FStoryWorkspaceEditorSurface::GetOrCreateNarrativeWidget()
{
	if (!NarrativeWidget.IsValid())
	{
		SAssignNew(NarrativeWidget, SStoryWorkspaceSummary)
			.Campaign(Campaign)
			.Mode(EStoryWorkspaceSummaryMode::Narrative);
	}
	return NarrativeWidget.ToSharedRef();
}

TSharedRef<SStoryWorkspaceSummary>
FStoryWorkspaceEditorSurface::GetOrCreateFlowWidget()
{
	if (!FlowWidget.IsValid())
	{
		SAssignNew(FlowWidget, SStoryWorkspaceSummary)
			.Campaign(Campaign)
			.Mode(EStoryWorkspaceSummaryMode::Flow);
	}
	return FlowWidget.ToSharedRef();
}

TSharedRef<SStoryValidationPreview>
FStoryWorkspaceEditorSurface::GetOrCreateValidationWidget()
{
	if (const TSharedPtr<SStoryValidationPreview> ExistingWidget = ValidationWidget.Pin())
	{
		return ExistingWidget.ToSharedRef();
	}

	const TSharedRef<SStoryValidationPreview> NewWidget =
		SNew(SStoryValidationPreview)
		.Campaign(Campaign)
		.PreviewCoordinator(PreviewCoordinator.Pin());
	ValidationWidget = NewWidget;
	return NewWidget;
}

TSharedRef<SDockTab> FStoryWorkspaceEditorSurface::SpawnContentTab(
	const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == FStoryWorkspaceEditor::ContentTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("ContentTabLabel", "Content Library"))
		[GetOrCreateContentWidget()];
}

TSharedRef<SDockTab> FStoryWorkspaceEditorSurface::SpawnNarrativeTab(
	const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == FStoryWorkspaceEditor::NarrativeTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("NarrativeTabLabel", "Narrative"))
		[GetOrCreateNarrativeWidget()];
}

TSharedRef<SDockTab> FStoryWorkspaceEditorSurface::SpawnFlowTab(
	const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == FStoryWorkspaceEditor::FlowTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("FlowTabLabel", "Flow"))
		[GetOrCreateFlowWidget()];
}

TSharedRef<SDockTab> FStoryWorkspaceEditorSurface::SpawnValidationPreviewTab(
	const FSpawnTabArgs& Args)
{
	check(Args.GetTabId().TabType == FStoryWorkspaceEditor::ValidationPreviewTabId);
	return SNew(SDockTab)
		.Label(LOCTEXT("ValidationPreviewTabLabel", "Validation & Preview"))
		[GetOrCreateValidationWidget()];
}

#undef LOCTEXT_NAMESPACE
