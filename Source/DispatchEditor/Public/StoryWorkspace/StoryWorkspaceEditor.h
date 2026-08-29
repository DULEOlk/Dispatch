#pragma once

#include "CoreMinimal.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/GCObject.h"

class FTabManager;
class FStoryWorkspaceEditorSurface;
class FStoryUIPreviewCoordinator;
class IToolkitHost;
class SWidget;
class UStoryCampaignDefinition;

class DISPATCHEDITOR_API FStoryWorkspaceEditor final
	: public FAssetEditorToolkit
	, public FGCObject
{
public:
	static const FName ContentTabId;
	static const FName NarrativeTabId;
	static const FName FlowTabId;
	static const FName ValidationPreviewTabId;

	static bool OpenEditor(
		UStoryCampaignDefinition* Campaign,
		TSharedPtr<IToolkitHost> InToolkitHost = nullptr);

	virtual ~FStoryWorkspaceEditor() override;

	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;
	virtual FString GetWorldCentricTabPrefix() const override;
	virtual FLinearColor GetWorldCentricTabColorScale() const override;

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override;

#if WITH_DEV_AUTOMATION_TESTS
	// This is a pure layout helper for the non-notifying automation seam.  It
	// never initializes an FAssetEditorToolkit or talks to UAssetEditorSubsystem.
	static TSharedPtr<SWidget> RestoreDefaultLayoutForPureTestSeam(
		const TSharedRef<FTabManager>& InTabManager);

	// Uses the same owned-preview stop path as the real toolkit destructor,
	// without initializing an FAssetEditorToolkit or entering PIE.
	static void ShutdownPreviewCoordinatorForTesting(
		TSharedPtr<FStoryUIPreviewCoordinator>& InOutCoordinator);
#endif

private:
	bool Initialize(
		UStoryCampaignDefinition* InCampaign,
		const TSharedPtr<IToolkitHost>& InToolkitHost);

	TWeakPtr<FTabManager> RegisteredTabManager;
	TSharedPtr<FStoryUIPreviewCoordinator> PreviewCoordinator;
	TSharedPtr<FStoryWorkspaceEditorSurface> WorkspaceSurface;
};
