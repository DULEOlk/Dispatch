#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"
#include "DispatchEditorModule.h"
#include "EdGraph/EdGraph.h"
#include "Editor.h"
#include "Engine/DataAsset.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "IAssetTools.h"
#include "Modules/ModuleManager.h"
#include "Quest/LetterDefinition.h"
#include "StateTree.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "StoryWorkspace/SStoryContentLibrary.h"
#include "StoryWorkspace/SStoryValidationPreview.h"
#include "StoryWorkspace/SStoryWorkspaceSummary.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "StoryWorkspace/StoryWorkspaceEditor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/GarbageCollection.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"
#include "Widgets/Docking/SDockTab.h"

namespace
{
class FInheritedDataAssetActions final : public FAssetTypeActions_Base
{
public:
	virtual FText GetName() const override
	{
		return FText::FromString(TEXT("Data Asset"));
	}

	virtual FColor GetTypeColor() const override
	{
		return FColor::White;
	}

	virtual UClass* GetSupportedClass() const override
	{
		return UDataAsset::StaticClass();
	}

	virtual uint32 GetCategories() override
	{
		return EAssetTypeCategories::Misc;
	}
};

struct FFakeCampaignAssetActionRegistry
{
	FStoryCampaignAssetActionRegistryAccess MakeAccess()
	{
		return {
			[this](UClass*) { return Current; },
			[this](const TSharedRef<IAssetTypeActions>& Action)
			{
				Current = Action;
				++RegisterCount;
			},
			[this](const TSharedRef<IAssetTypeActions>&)
			{
				// AssetTools unregisters by supported class, not by pointer identity.
				Current.Reset();
				++UnregisterCount;
			}};
	}

	TSharedPtr<IAssetTypeActions> Current;
	int32 RegisterCount = 0;
	int32 UnregisterCount = 0;
};

// This is intentionally not an FAssetEditorToolkit.  It exercises the same
// Slate widgets, tab IDs, layout, and GC reference hook without ever invoking
// the UAssetEditorSubsystem lifecycle used by production editor initialization.
class FStoryWorkspacePureTestSeam final : public FGCObject
{
public:
	explicit FStoryWorkspacePureTestSeam(UStoryCampaignDefinition* InCampaign)
		: Campaign(InCampaign)
	{
	}

	virtual ~FStoryWorkspacePureTestSeam() override
	{
		if (const TSharedPtr<FTabManager> RegisteredManager = TabManager.Pin())
		{
			UnregisterTabSpawners(RegisteredManager.ToSharedRef());
		}
		ReleaseWidgets();
		Campaign = nullptr;
	}

	void RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
	{
		TabManager = InTabManager;
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::ContentTabId,
			FOnSpawnTab::CreateRaw(this, &FStoryWorkspacePureTestSeam::SpawnContentTab));
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::NarrativeTabId,
			FOnSpawnTab::CreateRaw(this, &FStoryWorkspacePureTestSeam::SpawnNarrativeTab));
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::FlowTabId,
			FOnSpawnTab::CreateRaw(this, &FStoryWorkspacePureTestSeam::SpawnFlowTab));
		InTabManager->RegisterTabSpawner(
			FStoryWorkspaceEditor::ValidationPreviewTabId,
			FOnSpawnTab::CreateRaw(
				this,
				&FStoryWorkspacePureTestSeam::SpawnValidationPreviewTab));
	}

	void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
	{
		InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::ContentTabId);
		InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::NarrativeTabId);
		InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::FlowTabId);
		InTabManager->UnregisterTabSpawner(FStoryWorkspaceEditor::ValidationPreviewTabId);
		if (TabManager.Pin() == InTabManager)
		{
			TabManager.Reset();
		}
	}

	TSharedPtr<SWidget> RestoreProductionLayout(const TSharedRef<FTabManager>& InTabManager)
	{
		return FStoryWorkspaceEditor::RestoreDefaultLayoutForPureTestSeam(InTabManager);
	}

	TSharedPtr<SStoryContentLibrary> GetContentWidget() const
	{
		return ContentWidget;
	}

	UStoryCampaignDefinition* GetCampaign() const
	{
		return Campaign;
	}

	bool AreAllWorkspaceWidgetsConstructed() const
	{
		return ContentWidget.IsValid()
			&& NarrativeWidget.IsValid()
			&& FlowWidget.IsValid()
			&& ValidationWidget.IsValid();
	}

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override
	{
		Collector.AddReferencedObject(Campaign);
	}

	virtual FString GetReferencerName() const override
	{
		return TEXT("FStoryWorkspacePureTestSeam");
	}

	TSharedRef<SDockTab> SpawnContentTab(const FSpawnTabArgs& Args)
	{
		return SNew(SDockTab)
			.Label(FText::FromString(TEXT("Content Library")))
			[GetOrCreateContentWidget()];
	}

	TSharedRef<SDockTab> SpawnNarrativeTab(const FSpawnTabArgs& Args)
	{
		return SNew(SDockTab)
			.Label(FText::FromString(TEXT("Narrative")))
			[GetOrCreateNarrativeWidget()];
	}

	TSharedRef<SDockTab> SpawnFlowTab(const FSpawnTabArgs& Args)
	{
		return SNew(SDockTab)
			.Label(FText::FromString(TEXT("Flow")))
			[GetOrCreateFlowWidget()];
	}

	TSharedRef<SDockTab> SpawnValidationPreviewTab(const FSpawnTabArgs& Args)
	{
		return SNew(SDockTab)
			.Label(FText::FromString(TEXT("Validation & Preview")))
			[GetOrCreateValidationWidget()];
	}

private:
	void ReleaseWidgets()
	{
		ContentWidget.Reset();
		NarrativeWidget.Reset();
		FlowWidget.Reset();
		ValidationWidget.Reset();
	}

	TSharedRef<SStoryContentLibrary> GetOrCreateContentWidget()
	{
		if (!ContentWidget.IsValid())
		{
			SAssignNew(ContentWidget, SStoryContentLibrary).Campaign(Campaign);
		}
		return ContentWidget.ToSharedRef();
	}

	TSharedRef<SStoryWorkspaceSummary> GetOrCreateNarrativeWidget()
	{
		if (!NarrativeWidget.IsValid())
		{
			SAssignNew(NarrativeWidget, SStoryWorkspaceSummary)
				.Campaign(Campaign)
				.Mode(EStoryWorkspaceSummaryMode::Narrative);
		}
		return NarrativeWidget.ToSharedRef();
	}

	TSharedRef<SStoryWorkspaceSummary> GetOrCreateFlowWidget()
	{
		if (!FlowWidget.IsValid())
		{
			SAssignNew(FlowWidget, SStoryWorkspaceSummary)
				.Campaign(Campaign)
				.Mode(EStoryWorkspaceSummaryMode::Flow);
		}
		return FlowWidget.ToSharedRef();
	}

	TSharedRef<SStoryValidationPreview> GetOrCreateValidationWidget()
	{
		if (!ValidationWidget.IsValid())
		{
			SAssignNew(ValidationWidget, SStoryValidationPreview).Campaign(Campaign);
		}
		return ValidationWidget.ToSharedRef();
	}

	TObjectPtr<UStoryCampaignDefinition> Campaign = nullptr;
	TWeakPtr<FTabManager> TabManager;
	TSharedPtr<SStoryContentLibrary> ContentWidget;
	TSharedPtr<SStoryWorkspaceSummary> NarrativeWidget;
	TSharedPtr<SStoryWorkspaceSummary> FlowWidget;
	TSharedPtr<SStoryValidationPreview> ValidationWidget;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCampaignAssetActionTest,
	"Dispatch.Editor.StoryWorkspace.Editor.AssetAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCampaignAssetActionTest::RunTest(const FString& Parameters)
{
	FAssetTypeActions_StoryCampaign Action;
	TestEqual(TEXT("Campaign action has the requested display name"),
		Action.GetName().ToString(), FString(TEXT("Story Campaign")));
	TestEqual(TEXT("Campaign action supports only Story Campaign assets"),
		Action.GetSupportedClass(), UStoryCampaignDefinition::StaticClass());

	FDispatchEditorModule& Module = FModuleManager::LoadModuleChecked<FDispatchEditorModule>(
		TEXT("DispatchEditor"));
	const TSharedPtr<IAssetTypeActions> OwnedAction =
		Module.GetStoryCampaignAssetActionsForTesting();
	TestTrue(TEXT("Module owns one live Campaign asset action"), OwnedAction.IsValid());
	TestEqual(TEXT("AssetTools contains the module-owned action instance"),
		IAssetTools::Get().GetAssetTypeActionsForClass(UStoryCampaignDefinition::StaticClass()).Pin(),
		OwnedAction);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCampaignAssetActionOwnershipTest,
	"Dispatch.Editor.StoryWorkspace.Editor.AssetActionOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCampaignAssetActionOwnershipTest::RunTest(const FString& Parameters)
{
	const TSharedRef<IAssetTypeActions> OldCampaignAction =
		MakeShared<FAssetTypeActions_StoryCampaign>();
	const TSharedRef<IAssetTypeActions> OwnedCampaignAction =
		MakeShared<FAssetTypeActions_StoryCampaign>();
	const TSharedRef<IAssetTypeActions> NewerCampaignAction =
		MakeShared<FAssetTypeActions_StoryCampaign>();

	FFakeCampaignAssetActionRegistry ExistingExactRegistry;
	ExistingExactRegistry.Current = OldCampaignAction;
	FStoryCampaignAssetActionRegistration::Reconcile(
		UStoryCampaignDefinition::StaticClass(),
		OwnedCampaignAction,
		ExistingExactRegistry.MakeAccess());
	TestEqual(TEXT("Startup unregisters one previously registered exact Campaign action"),
		ExistingExactRegistry.UnregisterCount, 1);
	TestEqual(TEXT("Startup registers this module instance after reconciliation"),
		ExistingExactRegistry.RegisterCount, 1);
	TestEqual(TEXT("Reconciliation leaves this module's exact action current"),
		ExistingExactRegistry.Current, TSharedPtr<IAssetTypeActions>(OwnedCampaignAction));

	FFakeCampaignAssetActionRegistry InheritedRegistry;
	const TSharedRef<IAssetTypeActions> InheritedAction =
		MakeShared<FInheritedDataAssetActions>();
	InheritedRegistry.Current = InheritedAction;
	FStoryCampaignAssetActionRegistration::Reconcile(
		UStoryCampaignDefinition::StaticClass(),
		OwnedCampaignAction,
		InheritedRegistry.MakeAccess());
	TestEqual(TEXT("Startup does not unregister an inherited Data Asset action"),
		InheritedRegistry.UnregisterCount, 0);
	TestEqual(TEXT("Startup still installs the exact Campaign action"),
		InheritedRegistry.Current, TSharedPtr<IAssetTypeActions>(OwnedCampaignAction));

	FFakeCampaignAssetActionRegistry StaleShutdownRegistry;
	StaleShutdownRegistry.Current = NewerCampaignAction;
	FStoryCampaignAssetActionRegistration::ReleaseIfOwned(
		UStoryCampaignDefinition::StaticClass(),
		OwnedCampaignAction,
		StaleShutdownRegistry.MakeAccess());
	TestEqual(TEXT("An older module shutdown never unregisters a newer action"),
		StaleShutdownRegistry.UnregisterCount, 0);
	TestEqual(TEXT("A newer action remains current after stale shutdown"),
		StaleShutdownRegistry.Current, TSharedPtr<IAssetTypeActions>(NewerCampaignAction));

	FStoryCampaignAssetActionRegistration::ReleaseIfOwned(
		UStoryCampaignDefinition::StaticClass(),
		NewerCampaignAction,
		StaleShutdownRegistry.MakeAccess());
	TestEqual(TEXT("The current owner unregisters its own action once"),
		StaleShutdownRegistry.UnregisterCount, 1);
	TestFalse(TEXT("Owner shutdown removes the owned action"),
		StaleShutdownRegistry.Current.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspacePureTestSeamTest,
	"Dispatch.Editor.StoryWorkspace.Editor.PureTestSeam",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspacePureTestSeamTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Opening a null Campaign is refused"),
		FStoryWorkspaceEditor::OpenEditor(nullptr, nullptr));

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	FWeakObjectPtr WeakCampaign(Campaign);
	TStrongObjectPtr<UStoryContentCatalog> Catalog(NewObject<UStoryContentCatalog>());
	TStrongObjectPtr<ULetterDefinition> Letter(NewObject<ULetterDefinition>(
		GetTransientPackage(), TEXT("StoryWorkspaceToolkitLetter")));
	Letter->LetterID = TEXT("Letter.Toolkit");
	Letter->Title = FText::FromString(TEXT("Toolkit Letter"));
	Campaign->ContentCatalog = Catalog.Get();
	FStoryContentCatalogEditorService Service;
	FText AddError;
	TestTrue(TEXT("Fixture Letter is registered through the authoritative service"),
		Service.AddExisting(
			Catalog.Get(), EStoryContentCategory::Letter, Letter.Get(), AddError));

	UAssetEditorSubsystem* const AssetEditorSubsystem =
		GEditor != nullptr ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
	TestNotNull(TEXT("Asset editor subsystem is available for pollution checks"),
		AssetEditorSubsystem);
	if (AssetEditorSubsystem == nullptr)
	{
		return false;
	}
	const int32 OpenEditorCountBefore = AssetEditorSubsystem->GetAllOpenEditors().Num();
	TestNull(TEXT("Fixture Campaign starts with no editor-subsystem registration"),
		AssetEditorSubsystem->FindEditorForAsset(Campaign, false));
	int32 AssetOpenedNotificationCount = 0;
	int32 AssetClosedNotificationCount = 0;
	const FDelegateHandle AssetOpenedHandle =
		AssetEditorSubsystem->OnAssetOpenedInEditor().AddLambda(
			[&AssetOpenedNotificationCount](UObject*, IAssetEditorInstance*)
			{
				++AssetOpenedNotificationCount;
			});
	const FDelegateHandle AssetClosedHandle =
		AssetEditorSubsystem->OnAssetClosedInEditor().AddLambda(
			[&AssetClosedNotificationCount](UObject*, IAssetEditorInstance*)
			{
				++AssetClosedNotificationCount;
			});
	const int32 TopLevelWindowCountBefore =
		FSlateApplication::Get().GetTopLevelWindows().Num();
	TSharedRef<SDockTab> OwnerTab = SNew(SDockTab).TabRole(ETabRole::MajorTab);
	TSharedRef<FTabManager> LocalTabManager =
		FGlobalTabmanager::Get()->NewTabManager(OwnerTab);
	TSharedPtr<FStoryWorkspacePureTestSeam> TestSeam =
		MakeShared<FStoryWorkspacePureTestSeam>(Campaign);
	TestSeam->RegisterTabSpawners(LocalTabManager);
	TestEqual(TEXT("Pure seam retains the exact edited Campaign"),
		TestSeam->GetCampaign(), Campaign);
	TestTrue(TEXT("Content tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Content"))));
	TestTrue(TEXT("Narrative tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Narrative"))));
	TestTrue(TEXT("Flow tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Flow"))));
	TestTrue(TEXT("Validation tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.ValidationPreview"))));

	TSharedPtr<SWidget> RestoredLayoutWidget =
		TestSeam->RestoreProductionLayout(LocalTabManager);
	TestTrue(TEXT("The production layout restores without creating an OS window"),
		RestoredLayoutWidget.IsValid());
	TestTrue(TEXT("Restored production layout constructs all workspace widgets"),
		TestSeam->AreAllWorkspaceWidgetsConstructed());
	TSharedPtr<SStoryContentLibrary> ContentWidget =
		TestSeam->GetContentWidget();
	TestTrue(TEXT("Content tab creates the functional Content Library"),
		ContentWidget.IsValid());
	TestEqual(TEXT("Content Library reads the exact assigned Catalog"),
		ContentWidget->GetDisplayedItemCount(), 1);

	Campaign = nullptr;
	CollectGarbage(RF_NoFlags);
	TestTrue(TEXT("Pure seam retains the edited Campaign across collection"),
		WeakCampaign.IsValid());
	TestEqual(TEXT("Pure seam still exposes the retained Campaign"),
		TestSeam->GetCampaign(), Cast<UStoryCampaignDefinition>(WeakCampaign.Get()));
	ContentWidget.Reset();
	RestoredLayoutWidget.Reset();
	TestSeam.Reset();
	TestFalse(TEXT("Pure seam destruction unregisters Content spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Content"))));
	TestFalse(TEXT("Pure seam destruction unregisters Narrative spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Narrative"))));
	TestFalse(TEXT("Pure seam destruction unregisters Flow spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Flow"))));
	TestFalse(TEXT("Pure seam destruction unregisters Validation spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.ValidationPreview"))));
	TestEqual(TEXT("Pure seam leaves top-level Slate windows unchanged"),
		FSlateApplication::Get().GetTopLevelWindows().Num(), TopLevelWindowCountBefore);
	TestEqual(TEXT("Pure seam performs no production editor registration"),
		AssetEditorSubsystem->GetAllOpenEditors().Num(), OpenEditorCountBefore);
	TestNull(TEXT("Pure seam leaves no editor registered for its Campaign"),
		AssetEditorSubsystem->FindEditorForAsset(WeakCampaign.Get(), false));
	TestEqual(TEXT("Pure seam never sends asset-open notifications"),
		AssetOpenedNotificationCount, 0);
	TestEqual(TEXT("Pure seam never sends asset-close notifications"),
		AssetClosedNotificationCount, 0);
	AssetEditorSubsystem->OnAssetOpenedInEditor().Remove(AssetOpenedHandle);
	AssetEditorSubsystem->OnAssetClosedInEditor().Remove(AssetClosedHandle);
	CollectGarbage(RF_NoFlags);
	TestFalse(TEXT("Pure seam destruction releases its Campaign reference"),
		WeakCampaign.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceSummaryTest,
	"Dispatch.Editor.StoryWorkspace.Editor.Summaries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceSummaryTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
	TStrongObjectPtr<UStoryEpisodeDefinition> Episode(NewObject<UStoryEpisodeDefinition>());
	Campaign->CampaignID = TEXT("Campaign.EditorTest");
	Episode->EpisodeID = TEXT("Episode.First");
	Episode->DayNumber = 3;
	Campaign->StartingEpisode = Episode.Get();
	Campaign->Episodes.Add(Episode.Get());

	TArray<UObject*> GraphsBefore;
	GetObjectsOfClass(UEdGraph::StaticClass(), GraphsBefore, true, RF_ClassDefaultObject);
	TSharedRef<SStoryWorkspaceSummary> Narrative = SNew(SStoryWorkspaceSummary)
		.Campaign(Campaign.Get())
		.Mode(EStoryWorkspaceSummaryMode::Narrative);
	const FString NarrativeText = Narrative->GetSummaryTextForTesting().ToString();
	TestTrue(TEXT("Narrative exposes Campaign ID"),
		NarrativeText.Contains(TEXT("Campaign.EditorTest")));
	TestTrue(TEXT("Narrative exposes Starting Episode"),
		NarrativeText.Contains(TEXT("Episode.First")));
	TestTrue(TEXT("Narrative exposes each Episode day"),
		NarrativeText.Contains(TEXT("Day 3")));
	TestTrue(TEXT("Narrative states that it visualizes existing definitions"),
		NarrativeText.Contains(TEXT("不会创建第二套运行时叙事图")));
	TArray<UObject*> GraphsAfter;
	GetObjectsOfClass(UEdGraph::StaticClass(), GraphsAfter, true, RF_ClassDefaultObject);
	TestEqual(TEXT("Narrative summary creates no graph object"),
		GraphsAfter.Num(), GraphsBefore.Num());

	TSharedRef<SStoryWorkspaceSummary> EmptyFlow = SNew(SStoryWorkspaceSummary)
		.Campaign(Campaign.Get())
		.Mode(EStoryWorkspaceSummaryMode::Flow);
	TestTrue(TEXT("Unset RootStateTree shows a warning"), EmptyFlow->HasFlowWarningForTesting());
	TestFalse(TEXT("Unset RootStateTree cannot be opened"), EmptyFlow->CanOpenFlowForTesting());

	TStrongObjectPtr<UStateTree> StateTree(NewObject<UStateTree>(
		GetTransientPackage(), TEXT("StoryWorkspaceStateTree")));
	Campaign->RootStateTree = StateTree.Get();
	TSharedRef<SStoryWorkspaceSummary> AssignedFlow = SNew(SStoryWorkspaceSummary)
		.Campaign(Campaign.Get())
		.Mode(EStoryWorkspaceSummaryMode::Flow);
	TestEqual(TEXT("Flow represents the exact StateTree path"),
		AssignedFlow->GetFlowPathForTesting(), FSoftObjectPath(StateTree.Get()));
	TestFalse(TEXT("Assigned RootStateTree clears the warning"),
		AssignedFlow->HasFlowWarningForTesting());
	TestTrue(TEXT("Resolved RootStateTree can be opened"),
		AssignedFlow->CanOpenFlowForTesting());
	TestEqual(TEXT("Flow summary never mutates the RootStateTree"),
		Campaign->RootStateTree.Get(), StateTree.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryValidationPreviewTest,
	"Dispatch.Editor.StoryWorkspace.Editor.ValidationPreview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryValidationPreviewTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
	TStrongObjectPtr<UStoryContentCatalog> Catalog(NewObject<UStoryContentCatalog>());
	TSharedPtr<SStoryValidationPreview> Widget;
	SAssignNew(Widget, SStoryValidationPreview).Campaign(Campaign.Get());

	TestEqual(TEXT("Missing Catalog and flow produce two current validation messages"),
		Widget->GetValidationMessageCountForTesting(), 2);
	TestEqual(TEXT("Preview shell uses the exact deferred prompt"),
		Widget->GetPreviewPromptForTesting().ToString(),
		FString(TEXT("选择支持预览的内容后可启动")));
	TestFalse(TEXT("Preview is intentionally disabled"), Widget->IsPreviewEnabledForTesting());
	Widget->SetPreviewEnabledForTesting(true);
	TestTrue(TEXT("Preview query reads the live Slate enabled state"),
		Widget->IsPreviewEnabledForTesting());
	Widget->SetPreviewEnabledForTesting(false);
	TestFalse(TEXT("Preview can be returned to its deferred disabled state"),
		Widget->IsPreviewEnabledForTesting());

	const void* WidgetIdentity = Widget.Get();
	TestTrue(TEXT("Live validation widget observes relevant property changes"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(WidgetIdentity));
	Campaign->ContentCatalog = Catalog.Get();
	FPropertyChangedEvent CampaignChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(Campaign.Get(), CampaignChange);
	TestEqual(TEXT("Campaign changes rebuild validation through the service"),
		Widget->GetValidationMessageCountForTesting(), 1);

	Widget.Reset();
	TestFalse(TEXT("Destroyed validation widget removes its property delegate"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(WidgetIdentity));
	return true;
}
#endif
