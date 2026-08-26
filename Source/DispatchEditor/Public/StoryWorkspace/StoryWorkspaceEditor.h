#pragma once

#include "CoreMinimal.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/GCObject.h"

class FTabManager;
class IToolkitHost;
class SStoryContentLibrary;
class SStoryValidationPreview;
class SStoryWorkspaceSummary;
class UStoryCampaignDefinition;
class UStoryContentCatalog;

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
	virtual bool IncludeAssetInRestoreOpenAssetsPrompt(UObject* Asset) const override;

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override;

#if WITH_DEV_AUTOMATION_TESTS
	static TSharedPtr<FStoryWorkspaceEditor> CreateForTesting(
		UStoryCampaignDefinition* Campaign);
	UStoryCampaignDefinition* GetEditedCampaignForTesting() const { return Campaign; }
	UStoryContentCatalog* GetContentCatalogForTesting() const;
	TSharedPtr<SStoryContentLibrary> CreateContentWidgetForTesting();
#endif

private:
	bool Initialize(
		UStoryCampaignDefinition* InCampaign,
		const TSharedPtr<IToolkitHost>& InToolkitHost);
	void SetCampaign(UStoryCampaignDefinition* InCampaign);
	void ReleaseWidgets();

	TSharedRef<SStoryContentLibrary> GetOrCreateContentWidget();
	TSharedRef<SStoryWorkspaceSummary> GetOrCreateNarrativeWidget();
	TSharedRef<SStoryWorkspaceSummary> GetOrCreateFlowWidget();
	TSharedRef<SStoryValidationPreview> GetOrCreateValidationWidget();

	TSharedRef<SDockTab> SpawnContentTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnNarrativeTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnFlowTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnValidationPreviewTab(const FSpawnTabArgs& Args);

	TObjectPtr<UStoryCampaignDefinition> Campaign = nullptr;
	TWeakPtr<FTabManager> RegisteredTabManager;
	TSharedPtr<SStoryContentLibrary> ContentWidget;
	TSharedPtr<SStoryWorkspaceSummary> NarrativeWidget;
	TSharedPtr<SStoryWorkspaceSummary> FlowWidget;
	TSharedPtr<SStoryValidationPreview> ValidationWidget;

#if WITH_DEV_AUTOMATION_TESTS
	bool bNonWindowTestToolkit = false;
#endif
};
