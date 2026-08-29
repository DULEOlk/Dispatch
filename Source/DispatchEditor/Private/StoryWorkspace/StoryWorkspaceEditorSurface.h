#pragma once

#include "CoreMinimal.h"

class FTabManager;
class FStoryUIPreviewCoordinator;
class FWorkspaceItem;
class SDockTab;
class SStoryContentLibrary;
class SStoryValidationPreview;
class SStoryWorkspaceSummary;
class UStoryCampaignDefinition;

class FReferenceCollector;
class FSpawnTabArgs;

/**
 * Shared non-notifying Story Workspace surface used by the real toolkit and
 * the pure automation seam.  This class never initializes an asset editor or
 * talks to UAssetEditorSubsystem.
 */
class FStoryWorkspaceEditorSurface final
{
public:
	explicit FStoryWorkspaceEditorSurface(
		UStoryCampaignDefinition* InCampaign,
		TSharedPtr<FStoryUIPreviewCoordinator> InPreviewCoordinator = nullptr);
	~FStoryWorkspaceEditorSurface();

	void RegisterTabSpawners(
		const TSharedRef<FTabManager>& InTabManager,
		const TSharedPtr<FWorkspaceItem>& InTabGroup);
	void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager);

	UStoryCampaignDefinition* GetCampaign() const;
	TSharedPtr<SStoryContentLibrary> GetContentWidget() const;
	TSharedPtr<SStoryValidationPreview> GetValidationWidget() const;
	bool AreAllWorkspaceWidgetsConstructed() const;

	void AddReferencedObjects(FReferenceCollector& Collector);

private:
	TSharedRef<SStoryContentLibrary> GetOrCreateContentWidget();
	TSharedRef<SStoryWorkspaceSummary> GetOrCreateNarrativeWidget();
	TSharedRef<SStoryWorkspaceSummary> GetOrCreateFlowWidget();
	TSharedRef<SStoryValidationPreview> GetOrCreateValidationWidget();

	TSharedRef<SDockTab> SpawnContentTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnNarrativeTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnFlowTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnValidationPreviewTab(const FSpawnTabArgs& Args);

	void ReleaseWidgets();

	TObjectPtr<UStoryCampaignDefinition> Campaign = nullptr;
	TWeakPtr<FStoryUIPreviewCoordinator> PreviewCoordinator;
	TWeakPtr<FTabManager> RegisteredTabManager;
	TSharedPtr<SStoryContentLibrary> ContentWidget;
	TSharedPtr<SStoryWorkspaceSummary> NarrativeWidget;
	TSharedPtr<SStoryWorkspaceSummary> FlowWidget;
	TWeakPtr<SStoryValidationPreview> ValidationWidget;
};
