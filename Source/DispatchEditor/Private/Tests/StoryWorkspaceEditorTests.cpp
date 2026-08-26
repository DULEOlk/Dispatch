#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "DispatchEditorModule.h"
#include "EdGraph/EdGraph.h"
#include "Editor.h"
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
	FStoryWorkspaceToolkitTabsTest,
	"Dispatch.Editor.StoryWorkspace.Editor.ToolkitTabs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceToolkitTabsTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Opening a null Campaign is refused"),
		FStoryWorkspaceEditor::OpenEditor(nullptr, nullptr));
	TestFalse(TEXT("A null Campaign cannot create a test toolkit"),
		FStoryWorkspaceEditor::CreateForTesting(nullptr).IsValid());

	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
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

	TSharedPtr<FStoryWorkspaceEditor> Toolkit =
		FStoryWorkspaceEditor::CreateForTesting(Campaign.Get());
	TestTrue(TEXT("A valid transient Campaign creates a non-window toolkit"), Toolkit.IsValid());
	TestEqual(TEXT("Toolkit retains the exact edited Campaign"),
		Toolkit->GetEditedCampaignForTesting(), Campaign.Get());
	TestEqual(TEXT("Content contract exposes the exact assigned Catalog"),
		Toolkit->GetContentCatalogForTesting(), Catalog.Get());

	TSharedRef<SDockTab> OwnerTab = SNew(SDockTab).TabRole(ETabRole::MajorTab);
	TSharedRef<FTabManager> LocalTabManager =
		FGlobalTabmanager::Get()->NewTabManager(OwnerTab);
	Toolkit->RegisterTabSpawners(LocalTabManager);
	TestTrue(TEXT("Content tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Content"))));
	TestTrue(TEXT("Narrative tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Narrative"))));
	TestTrue(TEXT("Flow tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Flow"))));
	TestTrue(TEXT("Validation tab spawner uses the exact public ID"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.ValidationPreview"))));

	const TSharedPtr<SStoryContentLibrary> ContentWidget =
		Toolkit->CreateContentWidgetForTesting();
	TestTrue(TEXT("Content tab creates the functional Content Library"),
		ContentWidget.IsValid());
	TestEqual(TEXT("Content Library reads the exact assigned Catalog"),
		ContentWidget->GetDisplayedItemCount(), 1);

	Toolkit.Reset();
	TestNull(TEXT("Toolkit destruction clears editor-subsystem ownership"),
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->FindEditorForAsset(
			Campaign.Get(), false));
	TestFalse(TEXT("Toolkit destruction unregisters Content spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Content"))));
	TestFalse(TEXT("Toolkit destruction unregisters Narrative spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Narrative"))));
	TestFalse(TEXT("Toolkit destruction unregisters Flow spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.Flow"))));
	TestFalse(TEXT("Toolkit destruction unregisters Validation spawner"),
		LocalTabManager->HasTabSpawner(FName(TEXT("StoryWorkspace.ValidationPreview"))));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceGCReferenceTest,
	"Dispatch.Editor.StoryWorkspace.Editor.GCReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceGCReferenceTest::RunTest(const FString& Parameters)
{
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	FWeakObjectPtr WeakCampaign(Campaign);
	TSharedPtr<FStoryWorkspaceEditor> Toolkit =
		FStoryWorkspaceEditor::CreateForTesting(Campaign);
	Campaign = nullptr;

	CollectGarbage(RF_NoFlags);
	TestTrue(TEXT("FGCObject retains the edited Campaign across collection"),
		WeakCampaign.IsValid());
	TestEqual(TEXT("Toolkit still exposes the retained Campaign"),
		Toolkit->GetEditedCampaignForTesting(),
		Cast<UStoryCampaignDefinition>(WeakCampaign.Get()));

	Toolkit.Reset();
	CollectGarbage(RF_NoFlags);
	TestFalse(TEXT("Toolkit destruction releases its Campaign reference"),
		WeakCampaign.IsValid());
	return true;
}

#endif
