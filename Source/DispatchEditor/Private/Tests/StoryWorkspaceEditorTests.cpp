#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"
#include "DispatchEditorModule.h"
#include "EdGraph/EdGraph.h"
#include "Editor.h"
#include "EditorModeManager.h"
#include "Engine/DataAsset.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "IAssetTools.h"
#include "Misc/ScopeExit.h"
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
#include "Toolkits/IToolkit.h"
#include "Toolkits/IToolkitHost.h"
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

class FHeadlessStoryWorkspaceToolkitHost final : public IToolkitHost
{
public:
	FHeadlessStoryWorkspaceToolkitHost()
	{
		OwnerTab = SNew(SDockTab).TabRole(ETabRole::MajorTab);
		TabManager = FGlobalTabmanager::Get()->NewTabManager(OwnerTab.ToSharedRef());
	}

	virtual TSharedRef<SWidget> GetParentWidget() override
	{
		return OwnerTab.ToSharedRef();
	}

	virtual void BringToFront() override
	{
	}

	virtual TSharedPtr<FTabManager> GetTabManager() const override
	{
		return TabManager;
	}

	virtual void OnToolkitHostingStarted(const TSharedRef<IToolkit>& Toolkit) override
	{
		HostedToolkit = Toolkit;
		Toolkit->RegisterTabSpawners(TabManager.ToSharedRef());
	}

	virtual void OnToolkitHostingFinished(const TSharedRef<IToolkit>& Toolkit) override
	{
		Toolkit->UnregisterTabSpawners(TabManager.ToSharedRef());
		if (HostedToolkit == Toolkit)
		{
			HostedToolkit.Reset();
		}
	}

	virtual UWorld* GetWorld() const override
	{
		return nullptr;
	}

	virtual FEditorModeTools& GetEditorModeManager() const override
	{
		return ModeTools;
	}

	virtual UTypedElementCommonActions* GetCommonActions() const override
	{
		return nullptr;
	}

	virtual FName GetStatusBarName() const override
	{
		return NAME_None;
	}

	virtual FOnActiveViewportChanged& OnActiveViewportChanged() override
	{
		return ActiveViewportChanged;
	}

	bool IsHostingToolkit() const
	{
		return HostedToolkit.IsValid();
	}

private:
	TSharedPtr<SDockTab> OwnerTab;
	TSharedPtr<FTabManager> TabManager;
	TSharedPtr<IToolkit> HostedToolkit;
	mutable FEditorModeTools ModeTools;
	FOnActiveViewportChanged ActiveViewportChanged;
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
	FStoryWorkspaceToolkitTabsTest,
	"Dispatch.Editor.StoryWorkspace.Editor.ToolkitTabs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceToolkitTabsTest::RunTest(const FString& Parameters)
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

	UAssetEditorSubsystem* AssetEditorSubsystem =
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
	TestNotNull(TEXT("Asset editor subsystem is available"), AssetEditorSubsystem);
	if (AssetEditorSubsystem == nullptr)
	{
		return false;
	}
	TestNull(TEXT("Fixture Campaign starts with no open editor"),
		AssetEditorSubsystem->FindEditorForAsset(Campaign, false));
	const int32 TopLevelWindowCountBefore =
		FSlateApplication::Get().GetTopLevelWindows().Num();
	TSharedPtr<FHeadlessStoryWorkspaceToolkitHost> ToolkitHost =
		MakeShared<FHeadlessStoryWorkspaceToolkitHost>();
	bool bNeedsEditorCleanup = false;
	ON_SCOPE_EXIT
	{
		if (bNeedsEditorCleanup && WeakCampaign.IsValid())
		{
			AssetEditorSubsystem->CloseAllEditorsForAsset(WeakCampaign.Get());
			FSlateApplication::Get().Tick();
		}
	};

	TestTrue(TEXT("A valid transient Campaign opens through production initialization"),
		FStoryWorkspaceEditor::OpenEditor(Campaign, ToolkitHost));
	bNeedsEditorCleanup = true;
	IAssetEditorInstance* EditorInstance =
		AssetEditorSubsystem->FindEditorForAsset(Campaign, false);
	TestNotNull(TEXT("Production initialization registers the Campaign editor"),
		EditorInstance);
	if (EditorInstance == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("The registered instance is the Story Workspace editor"),
		EditorInstance->GetEditorName(), FName(TEXT("DispatchStoryWorkspaceApp")));
	FStoryWorkspaceEditor* Toolkit = static_cast<FStoryWorkspaceEditor*>(EditorInstance);
	TestEqual(TEXT("Toolkit retains the exact edited Campaign"),
		Toolkit->GetEditedCampaignForTesting(), Campaign);
	TestEqual(TEXT("Content contract exposes the exact assigned Catalog"),
		Toolkit->GetContentCatalogForTesting(), Catalog.Get());

	TSharedPtr<FTabManager> LocalTabManager = ToolkitHost->GetTabManager();
	TestTrue(TEXT("Controlled production host owns a tab manager"),
		LocalTabManager.IsValid());
	if (!LocalTabManager.IsValid())
	{
		return false;
	}
	TestTrue(TEXT("Content tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Content"))));
	TestTrue(TEXT("Narrative tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Narrative"))));
	TestTrue(TEXT("Flow tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Flow"))));
	TestTrue(TEXT("Validation tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.ValidationPreview"))));

	TSharedPtr<SWidget> RestoredLayoutWidget =
		Toolkit->RestoreDefaultLayoutForTesting(LocalTabManager.ToSharedRef());
	TestTrue(TEXT("The production layout restores without creating an OS window"),
		RestoredLayoutWidget.IsValid());
	TSharedPtr<SStoryContentLibrary> ContentWidget =
		Toolkit->GetContentWidgetForTesting();
	TestTrue(TEXT("Content tab creates the functional Content Library"),
		ContentWidget.IsValid());
	TestEqual(TEXT("Content Library reads the exact assigned Catalog"),
		ContentWidget->GetDisplayedItemCount(), 1);

	TestTrue(TEXT("Opening the same Campaign again focuses the existing editor"),
		FStoryWorkspaceEditor::OpenEditor(Campaign, ToolkitHost));
	TestEqual(TEXT("Duplicate open preserves the exact editor instance"),
		AssetEditorSubsystem->FindEditorForAsset(Campaign, false), EditorInstance);

	Campaign = nullptr;
	CollectGarbage(RF_NoFlags);
	TestTrue(TEXT("Production toolkit retains the edited Campaign across collection"),
		WeakCampaign.IsValid());
	UStoryCampaignDefinition* RetainedCampaign =
		Cast<UStoryCampaignDefinition>(WeakCampaign.Get());
	TestEqual(TEXT("Toolkit still exposes the retained Campaign"),
		Toolkit->GetEditedCampaignForTesting(), RetainedCampaign);

	ContentWidget.Reset();
	RestoredLayoutWidget.Reset();
	TestEqual(TEXT("Production close closes the one Campaign editor"),
		AssetEditorSubsystem->CloseAllEditorsForAsset(RetainedCampaign), 1);
	bNeedsEditorCleanup = false;
	FSlateApplication::Get().Tick();
	TestNull(TEXT("Production close removes the editor-subsystem entry"),
		AssetEditorSubsystem->FindEditorForAsset(RetainedCampaign, false));
	TestFalse(TEXT("Production close releases the controlled toolkit host"),
		ToolkitHost->IsHostingToolkit());
	TestFalse(TEXT("Production close unregisters Content spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Content"))));
	TestFalse(TEXT("Production close unregisters Narrative spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Narrative"))));
	TestFalse(TEXT("Production close unregisters Flow spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Flow"))));
	TestFalse(TEXT("Production close unregisters Validation spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.ValidationPreview"))));
	TestEqual(TEXT("Production close restores the top-level Slate window count"),
		FSlateApplication::Get().GetTopLevelWindows().Num(), TopLevelWindowCountBefore);

	Toolkit = nullptr;
	EditorInstance = nullptr;
	RetainedCampaign = nullptr;
	LocalTabManager.Reset();
	ToolkitHost.Reset();
	CollectGarbage(RF_NoFlags);
	TestFalse(TEXT("Closed toolkit releases its Campaign reference"),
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
