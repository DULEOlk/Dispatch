#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"
#include "Blueprint/UserWidget.h"
#include "DispatchEditorModule.h"
#include "EdGraph/EdGraph.h"
#include "Editor.h"
#include "Engine/DataAsset.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/DragAndDrop.h"
#include "Framework/Docking/TabManager.h"
#include "IAssetTools.h"
#include "Modules/ModuleManager.h"
#include "Quest/ClueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "StateTree.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/StoryDirector.h"
#include "StoryWorkspace/SStoryContentLibrary.h"
#include "StoryWorkspace/SArchiveBellPreview.h"
#include "Widgets/SWindow.h"
#include "Slate/SObjectWidget.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Misc/FileHelper.h"
#include "AssetCompilingManager.h"
#include "ContentStreaming.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "StoryWorkspace/SStoryValidationPreview.h"
#include "StoryWorkspace/SStoryWorkspaceSummary.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "StoryWorkspace/StoryUIPreviewCoordinator.h"
#include "StoryWorkspace/StoryWorkspaceEditorSurface.h"
#include "StoryWorkspace/StoryWorkspaceEditor.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/GarbageCollection.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"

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

// This is intentionally not an FAssetEditorToolkit.  It only provides isolated
// tab-manager setup/teardown and assertions around the shared non-notifying
// surface used by production and tests.
class FStoryWorkspacePureTestSeam final : public FGCObject
{
public:
	explicit FStoryWorkspacePureTestSeam(
		UStoryCampaignDefinition* InCampaign,
		TSharedPtr<FStoryUIPreviewCoordinator> InPreviewCoordinator = nullptr)
		: Surface(MakeUnique<FStoryWorkspaceEditorSurface>(
			InCampaign,
			MoveTemp(InPreviewCoordinator)))
	{
	}

	virtual ~FStoryWorkspacePureTestSeam() override
	{
		if (const TSharedPtr<FTabManager> RegisteredManager = TabManager.Pin())
		{
			UnregisterTabSpawners(RegisteredManager.ToSharedRef());
		}
		Surface.Reset();
	}

	void RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
	{
		TabManager = InTabManager;
		Surface->RegisterTabSpawners(InTabManager, nullptr);
	}

	void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
	{
		Surface->UnregisterTabSpawners(InTabManager);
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
		return Surface->GetContentWidget();
	}

	TSharedPtr<SStoryValidationPreview> GetValidationWidget() const
	{
		return Surface->GetValidationWidget();
	}

	UStoryCampaignDefinition* GetCampaign() const
	{
		return Surface->GetCampaign();
	}

	bool AreAllWorkspaceWidgetsConstructed() const
	{
		return Surface->AreAllWorkspaceWidgetsConstructed();
	}

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override
	{
		Surface->AddReferencedObjects(Collector);
	}

	virtual FString GetReferencerName() const override
	{
		return TEXT("FStoryWorkspacePureTestSeam");
	}

private:
	TWeakPtr<FTabManager> TabManager;
	TUniquePtr<FStoryWorkspaceEditorSurface> Surface;
};

void AddPreviewWritingSection(UDayDefinition* Day, const FName SectionID)
{
	FDailyWritingSection Section;
	Section.SectionID = SectionID;
	Section.Heading = FText::FromName(SectionID);
	FDailyWritingOption Option;
	Option.OptionID = FName(*FString::Printf(TEXT("%s.Default"), *SectionID.ToString()));
	Option.Text = FText::FromString(TEXT("Default"));
	Option.bDefaultOption = true;
	Section.Options.Add(Option);
	Day->DailyWriting.Sections.Add(Section);
}

void MakeValidPreviewDay(UDayDefinition* Day, const int32 DayNumber)
{
	Day->DayNumber = DayNumber;
	Day->DayTitle = FText::FromString(TEXT("Preview Day"));
	Day->bAllowLegacyDayWithoutWriting = false;
	AddPreviewWritingSection(Day, TEXT("Event"));
	AddPreviewWritingSection(Day, TEXT("People"));
	AddPreviewWritingSection(Day, TEXT("Judgement"));
}

void MakeValidPreviewClue(UClueDefinition* Clue, const FName ClueID, const TCHAR* Title)
{
	Clue->ClueID = ClueID;
	Clue->Title = FText::FromString(Title);
}

struct FValidationPreviewFixture
{
	TStrongObjectPtr<UStoryCampaignDefinition> Campaign =
		TStrongObjectPtr<UStoryCampaignDefinition>(NewObject<UStoryCampaignDefinition>());
	TStrongObjectPtr<UStoryContentCatalog> Catalog =
		TStrongObjectPtr<UStoryContentCatalog>(NewObject<UStoryContentCatalog>());
	TStrongObjectPtr<UDayDefinition> Day =
		TStrongObjectPtr<UDayDefinition>(NewObject<UDayDefinition>());
	TStrongObjectPtr<UDayDefinition> ForeignDay =
		TStrongObjectPtr<UDayDefinition>(NewObject<UDayDefinition>());
	TStrongObjectPtr<UClueDefinition> ClueA =
		TStrongObjectPtr<UClueDefinition>(NewObject<UClueDefinition>());
	TStrongObjectPtr<UClueDefinition> ClueB =
		TStrongObjectPtr<UClueDefinition>(NewObject<UClueDefinition>());
	TStrongObjectPtr<UClueDefinition> ClueD =
		TStrongObjectPtr<UClueDefinition>(NewObject<UClueDefinition>());
	TStrongObjectPtr<UClueDefinition> ForeignClue =
		TStrongObjectPtr<UClueDefinition>(NewObject<UClueDefinition>());
	TStrongObjectPtr<UInferenceDefinition> InferenceAB =
		TStrongObjectPtr<UInferenceDefinition>(NewObject<UInferenceDefinition>());
	TStrongObjectPtr<UInferenceDefinition> InferenceABSecond =
		TStrongObjectPtr<UInferenceDefinition>(NewObject<UInferenceDefinition>());
	TStrongObjectPtr<UInferenceDefinition> InferenceABD =
		TStrongObjectPtr<UInferenceDefinition>(NewObject<UInferenceDefinition>());

	FValidationPreviewFixture()
	{
		Campaign->ContentCatalog = Catalog.Get();
		MakeValidPreviewDay(Day.Get(), 7);
		MakeValidPreviewDay(ForeignDay.Get(), 8);
		MakeValidPreviewClue(ClueA.Get(), TEXT("Clue.Preview.A"), TEXT("Preview A"));
		MakeValidPreviewClue(ClueB.Get(), TEXT("Clue.Preview.B"), TEXT("Preview B"));
		MakeValidPreviewClue(ClueD.Get(), TEXT("Clue.Preview.D"), TEXT("Preview D"));
		MakeValidPreviewClue(
			ForeignClue.Get(), TEXT("Clue.Preview.Foreign"), TEXT("Foreign"));
		InferenceAB->InferenceID = TEXT("Inference.Preview.AB");
		InferenceAB->Title = FText::FromString(TEXT("Preview A + B"));
		InferenceAB->RequiredClues = {ClueA.Get(), ClueB.Get()};
		InferenceABSecond->InferenceID = TEXT("Inference.Preview.AB.Second");
		InferenceABSecond->Title = FText::FromString(TEXT("Preview duplicate A + B"));
		InferenceABSecond->RequiredClues = {ClueB.Get(), ClueA.Get()};
		InferenceABD->InferenceID = TEXT("Inference.Preview.ABD");
		InferenceABD->Title = FText::FromString(TEXT("Preview unsupported A + B + D"));
		InferenceABD->RequiredClues = {ClueA.Get(), ClueB.Get(), ClueD.Get()};
		Catalog->Days = {Day.Get()};
		Catalog->Clues = {ClueA.Get(), ClueB.Get(), ClueD.Get()};
		Catalog->Inferences = {InferenceAB.Get(), InferenceABSecond.Get(), InferenceABD.Get()};
		Catalog->Days.Add(nullptr);
		Catalog->Clues.Add(nullptr);
		Catalog->Inferences.Add(nullptr);
	}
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
	const TSharedRef<FStoryUIPreviewCoordinator> PreviewCoordinator =
		MakeShared<FStoryUIPreviewCoordinator>();
	const TSharedRef<FStoryUIPreviewCoordinator> OtherPreviewCoordinator =
		MakeShared<FStoryUIPreviewCoordinator>();
	TestNotEqual(TEXT("Separate toolkit seams can own unique coordinators"),
		&PreviewCoordinator.Get(), &OtherPreviewCoordinator.Get());
	UStoryWorkspaceEditorSettings* MutableSettings =
		GetMutableDefault<UStoryWorkspaceEditorSettings>();
	const FSoftObjectPath OriginalPreviewMap = MutableSettings->PreviewMap;
	const TSoftClassPtr<UPlayerNotebookWidget> OriginalNotebookClass =
		MutableSettings->NotebookWidgetClass;
	MutableSettings->PreviewMap.Reset();
	MutableSettings->NotebookWidgetClass.Reset();
	TSharedPtr<FStoryWorkspacePureTestSeam> TestSeam =
		MakeShared<FStoryWorkspacePureTestSeam>(Campaign, PreviewCoordinator);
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
	TWeakPtr<SStoryValidationPreview> ValidationWidget =
		TestSeam->GetValidationWidget();
	TestTrue(TEXT("Validation tab creates the formal preview panel"),
		ValidationWidget.IsValid());
	TestEqual(TEXT("Surface passes the toolkit-owned coordinator by identity"),
		ValidationWidget.Pin()->GetPreviewCoordinatorIdentityForTesting(),
		static_cast<const void*>(&PreviewCoordinator.Get()));
	const void* ValidationWidgetIdentity = ValidationWidget.Pin().Get();
	TestTrue(TEXT("Production Validation tab binds the property-change delegate"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(
			ValidationWidgetIdentity));
	TestTrue(TEXT("Production Validation tab binds the coordinator delegate"),
		PreviewCoordinator->OnPreviewStateChanged().IsBoundToObject(
			ValidationWidgetIdentity));
	TSharedPtr<SDockTab> ValidationTab = LocalTabManager->FindExistingLiveTab(
		FStoryWorkspaceEditor::ValidationPreviewTabId);
	TestTrue(TEXT("Production layout exposes the live Validation tab"),
		ValidationTab.IsValid());
	TestTrue(TEXT("Production Validation tab accepts a close request"),
		ValidationTab.IsValid() && ValidationTab->RequestCloseTab());
	ValidationTab.Reset();
	TestFalse(TEXT("Closing the production Validation tab expires the surface weak widget"),
		ValidationWidget.IsValid());
	TestFalse(TEXT("Closing the production Validation tab releases the surface lookup"),
		TestSeam->GetValidationWidget().IsValid());
	TestFalse(TEXT("Closing the production Validation tab removes its property delegate"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(
			ValidationWidgetIdentity));
	TestFalse(TEXT("Closing the production Validation tab removes its coordinator delegate"),
		PreviewCoordinator->OnPreviewStateChanged().IsBoundToObject(
			ValidationWidgetIdentity));
	TestEqual(TEXT("Closing the production Validation tab runs the stopped coordinator path"),
		PreviewCoordinator->GetState(), EStoryUIPreviewState::Stopped);
	TestFalse(TEXT("Closing the production Validation tab leaves no owned preview"),
		PreviewCoordinator->IsPreviewRunning());
	MutableSettings->PreviewMap = OriginalPreviewMap;
	MutableSettings->NotebookWidgetClass = OriginalNotebookClass;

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
	FStoryFormalCampaignAssetContractTest,
	"Dispatch.Editor.StoryWorkspace.Editor.FormalCampaignAssetContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFormalCampaignAssetContractTest::RunTest(const FString& Parameters)
{
	UStoryCampaignDefinition* Campaign = LoadObject<UStoryCampaignDefinition>(
		nullptr,
		TEXT("/Game/BluePrints/Story/Definition/Narrative/DA_StoryCampaign_Demo.DA_StoryCampaign_Demo"));
	UClass* DirectorClass = LoadClass<AStoryDirector>(
		nullptr, TEXT("/Game/BluePrints/Story/BP_StoryDirector.BP_StoryDirector_C"));
	UClass* DayFlowClass = LoadClass<ADayFlowManager>(
		nullptr, TEXT("/Game/BluePrints/Story/DayManager/BP_DayFlowManager.BP_DayFlowManager_C"));
	if (!TestNotNull(TEXT("Formal demo Campaign loads"), Campaign)
		|| !TestNotNull(TEXT("Formal StoryDirector Blueprint loads"), DirectorClass)
		|| !TestNotNull(TEXT("Formal DayFlow Blueprint loads"), DayFlowClass))
	{
		return false;
	}

	const AStoryDirector* DirectorDefaults = DirectorClass->GetDefaultObject<AStoryDirector>();
	const ADayFlowManager* DayFlowDefaults = DayFlowClass->GetDefaultObject<ADayFlowManager>();
	TArray<FText> CampaignErrors;
	const bool bCampaignValid = Campaign->ValidateDefinition(CampaignErrors);
	TestNotNull(TEXT("Formal Campaign references its content catalog"), Campaign->ContentCatalog.Get());
	TestNotNull(TEXT("Formal Campaign references its root StateTree"), Campaign->RootStateTree.LoadSynchronous());
	TestEqual(TEXT("Formal StoryDirector activation matches Campaign validity"),
		DirectorDefaults && DirectorDefaults->Campaign == Campaign, bCampaignValid);
	for (const FText& Error : CampaignErrors)
	{
		AddInfo(FString::Printf(TEXT("Formal Campaign validation: %s"), *Error.ToString()));
	}
	AddInfo(FString::Printf(TEXT("Formal Campaign Valid=%d MaxDays=%d CatalogDays=%d; DayFlow fallback MaxDays=%d DayDefinitions=%d"),
		bCampaignValid,
		Campaign->MaxDays,
		Campaign->ContentCatalog ? Campaign->ContentCatalog->Days.Num() : -1,
		DayFlowDefaults ? DayFlowDefaults->MaxDays : -1,
		DayFlowDefaults ? DayFlowDefaults->DayDefinitions.Num() : -1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryValidationPreviewTest,
	"Dispatch.Editor.StoryWorkspace.Editor.ValidationPreview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryValidationPreviewTest::RunTest(const FString& Parameters)
{
	FValidationPreviewFixture Fixture;
	UStoryWorkspaceEditorSettings* MutableSettings =
		GetMutableDefault<UStoryWorkspaceEditorSettings>();
	const FSoftObjectPath OriginalPreviewMap = MutableSettings->PreviewMap;
	const TSoftClassPtr<UPlayerNotebookWidget> OriginalNotebookClass =
		MutableSettings->NotebookWidgetClass;
	const FSoftObjectPath DefaultPreviewMap =
		UStoryWorkspaceEditorSettings::GetDefaultPreviewMapPath();
	const FSoftObjectPath DefaultNotebookClassPath =
		UStoryWorkspaceEditorSettings::GetDefaultNotebookWidgetClassPath();
	TestEqual(TEXT("Preview map has the formal project default"),
		DefaultPreviewMap,
		FSoftObjectPath(TEXT(
			"/Game/Developers/StoryPreview/L_StoryUIPreview.L_StoryUIPreview")));
	TestEqual(TEXT("Notebook Widget has the real blueprint default"),
		DefaultNotebookClassPath,
		FSoftObjectPath(TEXT(
			"/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C")));
	MutableSettings->PreviewMap = DefaultPreviewMap;
	MutableSettings->NotebookWidgetClass =
		TSoftClassPtr<UPlayerNotebookWidget>(DefaultNotebookClassPath);

	const TSharedRef<FStoryUIPreviewCoordinator> Coordinator =
		MakeShared<FStoryUIPreviewCoordinator>();
	TSharedPtr<SStoryValidationPreview> Widget;
	SAssignNew(Widget, SStoryValidationPreview)
		.Campaign(Fixture.Campaign.Get())
		.PreviewCoordinator(Coordinator);

	TestEqual(TEXT("Day choices come only from Catalog Days"),
		Widget->GetDayChoiceCountForTesting(), 1);
	TestEqual(TEXT("Clue choices come only from Catalog Clues"),
		Widget->GetClueChoiceCountForTesting(), 3);
	TestFalse(TEXT("A Day outside the Catalog cannot be selected"),
		Widget->SelectDayForTesting(Fixture.ForeignDay.Get()));
	TestFalse(TEXT("A Clue outside the Catalog cannot be checked"),
		Widget->SetClueCheckedForTesting(Fixture.ForeignClue.Get(), true));
	TestTrue(TEXT("Unified notebook can start empty without Day or Clues"),
		Widget->CanStartPreviewForTesting());
	TestFalse(TEXT("Unused standalone clue constraints do not block notebook: Null Catalog Day entries produce an actionable error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Catalog Day entry")));
	TestFalse(TEXT("Unused standalone clue constraints do not block notebook: Null Catalog Clue entries produce an actionable error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Catalog Clue entry")));
	TestFalse(TEXT("Unused standalone clue constraints do not block notebook: Null Catalog Inference entries produce an actionable error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Catalog Inference entry")));
	TestFalse(TEXT("Unused standalone clue constraints do not block notebook: Incomplete selection reports the missing Day"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Day <None> is required")));
	TestFalse(TEXT("Unused standalone clue constraints do not block notebook: Incomplete selection reports the minimum Clue count"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("at least two clues")));
	MutableSettings->PreviewMap.Reset();
	MutableSettings->NotebookWidgetClass.Reset();
	FPropertyChangedEvent InvalidIncompleteSettingsChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		MutableSettings, InvalidIncompleteSettingsChange);
	TestTrue(TEXT("Incomplete selection still exposes the authoritative Widget error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("请选择有效的玩家记录本Widget类。")));
	TestTrue(TEXT("Incomplete selection still exposes the authoritative map error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("预览地图无法加载")));
	MutableSettings->PreviewMap = DefaultPreviewMap;
	MutableSettings->NotebookWidgetClass =
		TSoftClassPtr<UPlayerNotebookWidget>(DefaultNotebookClassPath);
	FPropertyChangedEvent RestoredIncompleteSettingsChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		MutableSettings, RestoredIncompleteSettingsChange);
	Fixture.Catalog->Days.Remove(nullptr);
	Fixture.Catalog->Clues.Remove(nullptr);
	FPropertyChangedEvent RepairedCatalogChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		Fixture.Catalog.Get(), RepairedCatalogChange);
	UStoryContentCatalog* const OriginalCampaignCatalog =
		Fixture.Campaign->ContentCatalog;
	const TArray<TSoftObjectPtr<UDayDefinition>> OriginalCatalogDays =
		Fixture.Catalog->Days;
	const TArray<TSoftObjectPtr<UClueDefinition>> OriginalCatalogClues =
		Fixture.Catalog->Clues;
	const TArray<TSoftObjectPtr<UInferenceDefinition>> OriginalCatalogInferences =
		Fixture.Catalog->Inferences;
	Fixture.Campaign->GetOutermost()->SetDirtyFlag(false);

	TestTrue(TEXT("The one registered Day can be selected"),
		Widget->SelectDayForTesting(Fixture.Day.Get()));
	TestTrue(TEXT("The first registered Clue can be checked"),
		Widget->SetClueCheckedForTesting(Fixture.ClueA.Get(), true));
	TestTrue(TEXT("Unified notebook accepts a single registered Clue"),
		Widget->CanStartPreviewForTesting());
	TestTrue(TEXT("The second registered Clue can be checked"),
		Widget->SetClueCheckedForTesting(Fixture.ClueB.Get(), true));
	MutableSettings->PreviewMap.Reset();
	MutableSettings->NotebookWidgetClass.Reset();
	FPropertyChangedEvent InvalidSettingsChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		MutableSettings, InvalidSettingsChange);
	TestTrue(TEXT("Complete selection exposes the missing Widget error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Notebook Widget class <None> is required")));
	TestTrue(TEXT("Complete selection exposes the missing map error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Preview map <None> is required")));
	MutableSettings->PreviewMap = DefaultPreviewMap;
	MutableSettings->NotebookWidgetClass =
		TSoftClassPtr<UPlayerNotebookWidget>(DefaultNotebookClassPath);
	FPropertyChangedEvent RestoredSettingsChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		MutableSettings, RestoredSettingsChange);
	TestFalse(TEXT("Unused standalone inference constraint does not become a notebook launch error"),
		Widget->HasPreviewValidationErrorContainingForTesting(
			TEXT("Catalog Inference entry")));
	TestTrue(TEXT("A complete valid Catalog request enables Start"),
		Widget->CanStartPreviewForTesting());
	TestEqual(TEXT("The selected pair exposes the matching Catalog Inference"),
		Widget->GetMatchedInferenceCountForTesting(), 1);
	TestEqual(TEXT("The matching Inference is the registered formal asset"),
		Widget->GetMatchedInferencePathForTesting(0),
		FSoftObjectPath(Fixture.InferenceAB.Get()));
	TestTrue(TEXT("A third selected clue can be checked"),
		Widget->SetClueCheckedForTesting(Fixture.ClueD.Get(), true));
	TestEqual(TEXT("Editor preview lists only the first runtime-resolvable pair inference"),
		Widget->GetMatchedInferenceCountForTesting(), 1);
	TestEqual(TEXT("Three-clue and duplicate-pair definitions never appear as extra matches"),
		Widget->GetMatchedInferencePathForTesting(0),
		FSoftObjectPath(Fixture.InferenceAB.Get()));
	TestTrue(TEXT("The third clue can be unchecked for the remaining request assertions"),
		Widget->SetClueCheckedForTesting(Fixture.ClueD.Get(), false));

	const FStoryCluePreviewRequest Request = Widget->BuildRequestForTesting();
	TArray<FText> RequestErrors;
	TestTrue(TEXT("The panel builds a complete authoritative request"),
		Request.Validate(RequestErrors));
	TestEqual(TEXT("Request retains the selected Catalog Day"),
		Request.Day.ToSoftObjectPath(), FSoftObjectPath(Fixture.Day.Get()));
	TestEqual(TEXT("Request retains exactly two distinct checked Clues"),
		Request.CollectedClues.Num(), 2);
	TestEqual(TEXT("Stopped panel uses the exact Start label"),
		Widget->GetPreviewButtonLabelForTesting().ToString(),
		FString(TEXT("启动隔离预览")));

	Widget->HandlePreviewStateChangedForTesting(EStoryUIPreviewState::Starting);
	TestTrue(TEXT("Starting status is rendered"),
		Widget->GetPreviewStatusTextForTesting().ToString().Contains(TEXT("启动")));
	TestEqual(TEXT("Starting panel offers Stop"),
		Widget->GetPreviewButtonLabelForTesting().ToString(),
		FString(TEXT("停止预览")));
	Widget->HandlePreviewStateChangedForTesting(EStoryUIPreviewState::Running);
	TestTrue(TEXT("Running status is rendered"),
		Widget->GetPreviewStatusTextForTesting().ToString().Contains(TEXT("运行")));
	Widget->HandlePreviewStateChangedForTesting(EStoryUIPreviewState::Stopping);
	TestTrue(TEXT("Stopping status is rendered"),
		Widget->GetPreviewStatusTextForTesting().ToString().Contains(TEXT("停止")));

	FStoryCluePreviewRequest InvalidRequest;
	TestFalse(TEXT("Invalid coordinator request enters a non-PIE failure"),
		Coordinator->StartCluePreview(InvalidRequest));
	const FString CoordinatorError = Coordinator->GetLastError().ToString();
	TestEqual(TEXT("Coordinator failure is rendered by the panel"),
		Widget->GetPreviewStatusTextForTesting().ToString(),
		FString::Printf(TEXT("预览失败：%s"), *CoordinatorError));
	TestEqual(TEXT("Failed panel returns to the Start action"),
		Widget->GetPreviewButtonLabelForTesting().ToString(),
		FString(TEXT("启动隔离预览")));

	const void* WidgetIdentity = Widget.Get();
	TestTrue(TEXT("Live validation widget observes relevant property changes"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(WidgetIdentity));
	TestTrue(TEXT("Live preview widget observes coordinator state changes"),
		Coordinator->OnPreviewStateChanged().IsBoundToObject(WidgetIdentity));
	TestEqual(TEXT("Selection never replaces the Campaign Catalog"),
		Fixture.Campaign->ContentCatalog.Get(), OriginalCampaignCatalog);
	TestTrue(TEXT("Selection never modifies Catalog Days"),
		Fixture.Catalog->Days == OriginalCatalogDays);
	TestTrue(TEXT("Selection never modifies Catalog Clues"),
		Fixture.Catalog->Clues == OriginalCatalogClues);
	TestTrue(TEXT("Inference matching never modifies Catalog Inferences"),
		Fixture.Catalog->Inferences == OriginalCatalogInferences);
	TestFalse(TEXT("Selection and validation do not dirty formal packages"),
		Fixture.Campaign->GetOutermost()->IsDirty());

	const int32 OriginalDayNumber = Fixture.Day->DayNumber;
	const FName OriginalClueAID = Fixture.ClueA->ClueID;
	const TArray<TSoftObjectPtr<UClueDefinition>> OriginalInferenceClues =
		Fixture.InferenceAB->RequiredClues;
	Fixture.Catalog->Clues.Remove(Fixture.ClueB.Get());
	FPropertyChangedEvent CatalogChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		Fixture.Catalog.Get(), CatalogChange);
	TestEqual(TEXT("Catalog refresh preserves the selected Day"),
		Widget->BuildRequestForTesting().Day.ToSoftObjectPath(),
		FSoftObjectPath(Fixture.Day.Get()));
	TestTrue(TEXT("Catalog refresh preserves the still-registered Clue A"),
		Widget->IsClueCheckedForTesting(Fixture.ClueA.Get()));
	TestEqual(TEXT("Catalog refresh removes an unregistered Clue choice"),
		Widget->GetClueChoiceCountForTesting(), 2);
	TestFalse(TEXT("Catalog refresh prunes an unregistered checked Clue"),
		Widget->IsClueCheckedForTesting(Fixture.ClueB.Get()));
	TestTrue(TEXT("Remaining registered clue still permits whole-notebook preview"),
		Widget->CanStartPreviewForTesting());
	TestEqual(TEXT("Pruned selection hides the no-longer-satisfied Inference"),
		Widget->GetMatchedInferenceCountForTesting(), 0);
	TestEqual(TEXT("Selection refresh does not mutate coordinator failure state"),
		Coordinator->GetState(), EStoryUIPreviewState::Failed);
	TestEqual(TEXT("Selection refresh preserves the coordinator's actionable error"),
		Coordinator->GetLastError().ToString(), CoordinatorError);
	TestEqual(TEXT("Selection never modifies Day fields"),
		Fixture.Day->DayNumber, OriginalDayNumber);
	TestEqual(TEXT("Selection never modifies Clue fields"),
		Fixture.ClueA->ClueID, OriginalClueAID);
	TestTrue(TEXT("Inference matching is read-only"),
		Fixture.InferenceAB->RequiredClues == OriginalInferenceClues);

	MutableSettings->PreviewMap = OriginalPreviewMap;
	MutableSettings->NotebookWidgetClass = OriginalNotebookClass;
	FPropertyChangedEvent OriginalSettingsChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(
		MutableSettings, OriginalSettingsChange);
	Widget.Reset();
	TestFalse(TEXT("Destroyed validation widget removes its property delegate"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(WidgetIdentity));
	TestFalse(TEXT("Destroyed validation widget removes its coordinator delegate"),
		Coordinator->OnPreviewStateChanged().IsBoundToObject(WidgetIdentity));
	TestFalse(TEXT("Destroyed validation widget leaves the stopped coordinator stopped"),
		Coordinator->IsPreviewRunning());

	Coordinator->StopPreview();
	TestFalse(TEXT("Explicit stopped-coordinator lifecycle stays stopped"),
		Coordinator->IsPreviewRunning());
	TSharedPtr<FStoryUIPreviewCoordinator> ToolkitOwnedCoordinator = Coordinator;
	FStoryWorkspaceEditor::ShutdownPreviewCoordinatorForTesting(
		ToolkitOwnedCoordinator);
	TestFalse(TEXT("Toolkit close releases its coordinator"),
		ToolkitOwnedCoordinator.IsValid());
	TestFalse(TEXT("Toolkit close preserves the stopped coordinator lifecycle"),
		Coordinator->IsPreviewRunning());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCommissionPreviewModeTest,
	"Dispatch.Editor.StoryWorkspace.Editor.CommissionPreviewMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCommissionPreviewModeTest::RunTest(const FString& Parameters)
{
	FValidationPreviewFixture Fixture;
	UStoryWorkspaceEditorSettings* MutableSettings =
		GetMutableDefault<UStoryWorkspaceEditorSettings>();
	const FSoftObjectPath OriginalPreviewMap = MutableSettings->PreviewMap;
	const TSoftClassPtr<UCommissionSelectionUIBase> OriginalSelectionClass =
		MutableSettings->CommissionSelectionWidgetClass;
	const TSoftClassPtr<UCommissionCardWidgetBase> OriginalCardClass =
		MutableSettings->CommissionCardWidgetClass;
	const TSoftClassPtr<UUserWidget> OriginalDispatchClass =
		MutableSettings->CommissionDispatchWidgetClass;
	const bool OriginalUseAssets = MutableSettings->bUseCommissionPreviewAssets;
	const auto OriginalAssets = MutableSettings->CommissionPreviewAssets;
	MutableSettings->bUseCommissionPreviewAssets = false;
	MutableSettings->CommissionPreviewAssets.Reset();

	MutableSettings->PreviewMap = FSoftObjectPath(TEXT("/Game/Maps/L_MainMenu.L_MainMenu"));
	MutableSettings->CommissionSelectionWidgetClass =
		UCommissionSelectionUIBase::StaticClass();
	MutableSettings->CommissionCardWidgetClass =
		UCommissionCardWidgetBase::StaticClass();
	MutableSettings->CommissionDispatchWidgetClass = UCommissionDispatchUIBase::StaticClass();

	const TSharedRef<FStoryUIPreviewCoordinator> Coordinator =
		MakeShared<FStoryUIPreviewCoordinator>();
	TSharedPtr<SStoryValidationPreview> Widget;
	SAssignNew(Widget, SStoryValidationPreview)
		.Campaign(Fixture.Campaign.Get())
		.PreviewCoordinator(Coordinator);

	TestEqual(TEXT("Validation page defaults to the unified notebook"),
		Widget->GetPreviewTypeForTesting(),
		EStoryWorkspacePreviewType::PlayerNotebook);
	TestTrue(TEXT("Commission dispatch can be selected as a second preview type"),
		Widget->SetPreviewTypeForTesting(
			EStoryWorkspacePreviewType::CommissionDispatch));
	TestFalse(TEXT("Commission preview cannot start without a formal Commission/NPC pair"),
		Widget->CanStartPreviewForTesting());

	const FStoryCommissionPreviewRequest Request =
		Widget->BuildCommissionRequestForTesting();
	TArray<FText> Errors;
	TestFalse(TEXT("Commission page rejects the former fallback request"),
		Request.Validate(Errors));
	TestEqual(TEXT("Selection class comes from editor settings"),
		Request.SelectionWidgetClass.Get(),
		UCommissionSelectionUIBase::StaticClass());
	TestEqual(TEXT("Card class comes from editor settings"),
		Request.CardWidgetClass.Get(),
		UCommissionCardWidgetBase::StaticClass());
	TestEqual(TEXT("Dispatch page class comes from editor settings"),
		Request.DispatchWidgetClass.Get(),
		UCommissionDispatchUIBase::StaticClass());

	auto* Commission = NewObject<UCommissionDefinition>();
	Commission->CommissionID = TEXT("EditedCommission");
	auto* NPC = NewObject<UNPCDefinition>();
	NPC->NPCID = TEXT("EditedNPC");
	MutableSettings->bUseCommissionPreviewAssets = true;
	MutableSettings->CommissionPreviewAssets = {{Commission, NPC}};
	FPropertyChangedEvent SettingsChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(MutableSettings, SettingsChange);
	const auto AssetRequest = Widget->BuildCommissionRequestForTesting();
	TestTrue(TEXT("Page always builds formal DA mode"), AssetRequest.bUseAssets);
	TestEqual(TEXT("Page reads configured DA rows"), AssetRequest.Assets.Num(), 1);
	TestEqual(TEXT("Page forwards commission reference without replacement"), AssetRequest.Assets[0].Commission.Get(), Commission);
	TestEqual(TEXT("Page forwards matched NPC reference"), AssetRequest.Assets[0].NPC.Get(), NPC);
	TestTrue(TEXT("DA preview needs no catalog membership or business prerequisites"), AssetRequest.Validate(Errors));
	TestTrue(TEXT("Configured formal DA pair enables preview"), Widget->CanStartPreviewForTesting());

	NPC->DisplayName = FText::FromString(TEXT("Valid NPC name"));
	Fixture.Catalog->NPCs.Add(NPC);
	FPropertyChangedEvent CatalogChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(Fixture.Catalog.Get(), CatalogChange);
	const int32 ValidMessageCount = Widget->GetValidationMessageCountForTesting();
	NPC->DisplayName = FText::GetEmpty();
	FPropertyChangedEvent NPCChange(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(NPC, NPCChange);
	TestEqual(TEXT("NPC edits also refresh existing catalog validation"), Widget->GetValidationMessageCountForTesting(), ValidMessageCount + 1);
	NPC->DisplayName = FText::FromString(TEXT("Repaired NPC name"));
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(NPC, NPCChange);
	TestEqual(TEXT("Repairing NPC removes the stale validation error"), Widget->GetValidationMessageCountForTesting(), ValidMessageCount);

	Widget.Reset();
	MutableSettings->PreviewMap = OriginalPreviewMap;
	MutableSettings->CommissionSelectionWidgetClass = OriginalSelectionClass;
	MutableSettings->CommissionCardWidgetClass = OriginalCardClass;
	MutableSettings->CommissionDispatchWidgetClass = OriginalDispatchClass;
	MutableSettings->bUseCommissionPreviewAssets = OriginalUseAssets;
	MutableSettings->CommissionPreviewAssets = OriginalAssets;
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryBellDraftTest, "Dispatch.Editor.StoryWorkspace.Editor.ArchiveDeskPreviewBellDraft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryBellDraftTest::RunTest(const FString& Parameters)
{
	const TSharedRef<SArchiveBellPreview> Bell = SNew(SArchiveBellPreview);
	Bell->OpenEvent();
	auto FindAction = [](const TSharedRef<SWidget>& Root, const FString& Prefix, auto&& Self) -> TSharedPtr<SButton>
	{
		if ((Root->GetType() == FName("SButton") || Root->GetType() == FName("SBellSocket")))
		{
			auto Button = StaticCastSharedRef<SButton>(Root);
			if (Root->GetTag().ToString()==Prefix) return Button;
			auto Label = Button->GetContent();
			if (Label->GetType() == FName("STextBlock") && StaticCastSharedRef<STextBlock>(Label)->GetText().ToString().StartsWith(Prefix))
				return Button;
		}
		auto* Children = Root->GetChildren();
		for (int32 I = 0; I < Children->Num(); ++I)
			if (auto Match = Self(Children->GetChildAt(I), Prefix, Self)) return Match;
		return nullptr;
	};
	TestFalse(TEXT("Board has no legacy link picker"), FindAction(Bell, TEXT("由什么引起"), FindAction).IsValid());
	TestEqual(TEXT("The original material rail has eight rows"), Bell->MaterialRows.Num(), 8);
	const FVector2D Center = Bell->MainlineRects[ArchiveBoardLayout::Middle].GetCenter();
	TestFalse(TEXT("The event cannot land before the add button is clicked"), Bell->PlaceMaterial(3, Center));
	const auto AddEvent = FindAction(Bell, TEXT("BellOpenEventSlot"), FindAction);
	if (!TestTrue(TEXT("The add button is available before the slot is opened"), AddEvent.IsValid())) return false;
	TestTrue(TEXT("The add button uses the supplied normal image"),
		Bell->AddEventStyle.Normal.GetResourceName().ToString().EndsWith(TEXT("BoardAddEventNormal.png")));
	TestTrue(TEXT("Hover and press use their own supplied images"),
		Bell->AddEventStyle.Hovered.GetResourceName().ToString().EndsWith(TEXT("BoardAddEventHovered.png"))
		&& Bell->AddEventStyle.Pressed.GetResourceName().ToString().EndsWith(TEXT("BoardAddEventPressed.png")));
	using ESlot = SArchiveBellPreview::EOpenSlot;
	Bell->SelectedCard = ArchiveBoardLayout::Start;
	const auto UpperPlus = FindAction(Bell, TEXT("BellStartBranchQuestion"), FindAction);
	const auto LowerPlus = FindAction(Bell, TEXT("BellStartBranchAlert"), FindAction);
	const auto* UpperCandidate = Bell->BranchCandidates.Find(ESlot::StartQuestion);
	const auto* LowerCandidate = Bell->BranchCandidates.Find(ESlot::StartAlert);
	if (!TestTrue(TEXT("The start has both branch candidates"), UpperPlus && LowerPlus && UpperCandidate && LowerCandidate)) return false;
	TestTrue(TEXT("Both directions show when clear"), UpperPlus->GetVisibility().IsVisible() && LowerPlus->GetVisibility().IsVisible());
	const FBox2D BlockingCard = (*UpperCandidate)();
	const FBox2D Parent = Bell->OccupiedCardRects[0]();
	const FBox2D Down = (*LowerCandidate)();
	Bell->OccupiedCardRects.Add([BlockingCard]{ return BlockingCard; });
	TestFalse(TEXT("An occupied upper landing area blocks the upper plus"), Bell->CanOpenBranch(Parent, BlockingCard,
		FVector2D(Parent.GetCenter().X, Parent.Min.Y), FVector2D(BlockingCard.Min.X, BlockingCard.GetCenter().Y), false));
	TestTrue(TEXT("The same card does not block a clear lower direction"), Bell->CanOpenBranch(Parent, Down,
		FVector2D(Parent.GetCenter().X, Parent.Max.Y), FVector2D(Down.Min.X, Down.GetCenter().Y), false));
	Bell->OccupiedCardRects.Pop();
	Bell->SelectedCard = INDEX_NONE;
	Bell->SetOpenSlot(ESlot::StartQuestion);
	TestTrue(TEXT("The branch starts its zoom at the current scale"), FMath::IsNearlyEqual(Bell->BoardScale(), 1.));
	Bell->ExtraSlotLayout.JumpToEnd();
	TestTrue(TEXT("The opening-stage branch zooms out far enough to fit above the first card"), Bell->BoardScale() < .9);
	Bell->SetOpenSlot(ESlot::None);
	Bell->ExtraSlotLayout.JumpToEnd();
	TestTrue(TEXT("Closing the branch restores the opening scale"), FMath::IsNearlyEqual(Bell->BoardScale(), 1.));
	FindAction(Bell, TEXT("BellOpenEventSlot"), FindAction)->SimulateClick();
	TestTrue(TEXT("Opening begins a transition instead of immediately changing scale"), Bell->BoardScale() > .90);
	Bell->SlotOpening.JumpToEnd();
	const FBox2D OpenedSlot = Bell->MainlineRect(ArchiveBoardLayout::Middle);
	TestTrue(TEXT("Opening the slot scales the whole board"), FMath::IsNearlyEqual(Bell->BoardScale(), .90));
	TestTrue(TEXT("The original middle slot size is preserved in board coordinates"),
		OpenedSlot.GetSize().Equals(Bell->MainlineRects[ArchiveBoardLayout::Middle].GetSize(), .1));
	TestTrue(TEXT("A fact can fill the middle"), Bell->PlaceMaterial(0, OpenedSlot.GetCenter()));
	TestTrue(TEXT("An event can be dropped directly into the preset slot"), Bell->PlaceMaterial(3, OpenedSlot.GetCenter()));
	Bell->Expansion.JumpToEnd();
	const double PlacedScale = Bell->BoardScale();
	const double PlacedMiddleX = Bell->MainlineRect(ArchiveBoardLayout::Middle).Min.X;
	Bell->SetOpenSlot(ESlot::BeforeEvent);
	Bell->ExtraSlotLayout.JumpToEnd();
	TestTrue(TEXT("An inline slot scales the board and makes room between adjacent cards"),
		Bell->BoardScale() < PlacedScale && Bell->MainlineRect(ArchiveBoardLayout::Middle).Min.X > PlacedMiddleX);
	Bell->SetOpenSlot(ESlot::None);
	Bell->ExtraSlotLayout.JumpToEnd();
	TestTrue(TEXT("Closing the inline slot restores the placed layout"), FMath::IsNearlyEqual(Bell->BoardScale(), PlacedScale)
		&& FMath::IsNearlyEqual(Bell->MainlineRect(ArchiveBoardLayout::Middle).Min.X, PlacedMiddleX));
	const FVector2D MovedCenter = Bell->MainlineRect(ArchiveBoardLayout::Middle).GetCenter();
	TestTrue(TEXT("The placed event can be replaced"), Bell->PlaceMaterial(1, MovedCenter));
	TestEqual(TEXT("Only the replacement remains"), Bell->Entries[0].MiddleMaterial, 1);
	TestFalse(TEXT("The witness question is hidden in the current preview"),
		FindAction(Bell, TEXT("BellWitnessQuestion"), FindAction).IsValid());
	// Keep exercising witness data handling while its entry point is hidden.
	Bell->OpenSlot = SArchiveBellPreview::EOpenSlot::LegacyWitness;
	const FVector2D WitnessCenter = Bell->WitnessSlot().GetCenter();
	TestFalse(TEXT("An unrelated fact cannot fill the witness slot"), Bell->PlaceMaterial(6, WitnessCenter));
	TestTrue(TEXT("The merchant testimony fills the witness slot"), Bell->PlaceMaterial(0, WitnessCenter));
	TestTrue(TEXT("The witness is retained in the draft"), Bell->Entries[0].bHasWitness);
	TestFalse(TEXT("An already recorded witness cannot be added again"), Bell->PlaceMaterial(0, WitnessCenter));
	for (const TCHAR* Prefix : {TEXT("撰写记录"), TEXT("昨夜"), TEXT("听见钟声的人"), TEXT("撤回上一笔"),
		TEXT("这番解释"), TEXT("封存当日"), TEXT("预览第五日"), TEXT("第五日 ·"), TEXT("撰写记录"),
		TEXT("我先记下"), TEXT("返回日期总览"), TEXT("第三日 ·") })
	{
		auto Action = FindAction(Bell, Prefix, FindAction);
		if (!TestTrue(Prefix, Action.IsValid())) return false;
		Action->SimulateClick();
	}
	TestEqual(TEXT("Earlier event carries over"), Bell->Entries[1].MiddleMaterial, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryArchiveDeskPreviewTest,
	"Dispatch.Editor.StoryWorkspace.Editor.ArchiveDeskPreview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryArchiveDeskPreviewTest::RunTest(const FString& Parameters)
{
	const TSharedRef<SStoryValidationPreview> Widget = SNew(SStoryValidationPreview);
	TestTrue(TEXT("Archive desk can be selected in the preview panel"),
		Widget->SetPreviewTypeForTesting(EStoryWorkspacePreviewType::ArchiveDesk));
	if (!TestTrue(TEXT("Archive desk can open with no campaign or preview coordinator"),
		Widget->CanStartPreviewForTesting()))
	{
		return false;
	}

	Widget->ClickPreviewButtonForTesting();
	TestTrue(TEXT("Click opens the archive desk window"), Widget->IsArchiveDeskWindowOpenForTesting());
	if (Widget->IsArchiveDeskWindowOpenForTesting())
	{
		auto Window = Widget->GetArchiveDeskWindowForTesting().ToSharedRef();
		auto FindView = [](TSharedRef<SWidget> Item, FName Marker, auto&& Self) -> UUserWidget* {
			if (Item->GetType() == FName("SObjectWidget"))
			{
				auto* Object = StaticCastSharedRef<SObjectWidget>(Item)->GetWidgetObject();
				if (Object && Object->GetWidgetFromName(Marker)) return Object;
			}
			auto* Children = Item->GetChildren();
			for (int32 I=0; I<Children->Num(); ++I)
				if (auto* Match = Self(Children->GetChildAt(I), Marker, Self)) return Match;
			return nullptr;
		};
		auto* Desk = FindView(Window->GetContent(),TEXT("EventCard_1"),FindView);
		if (TestNotNull(TEXT("Desk widget"),Desk))
		{
			auto* Card = CastChecked<UUserWidget>(Desk->GetWidgetFromName(TEXT("EventCard_1")));
			auto* Button = CastChecked<UButton>(Card->GetWidgetFromName(TEXT("Button_Event")));
			StaticCastSharedRef<SButton>(Button->TakeWidget())->SimulateClick();
			TestEqual(TEXT("Card opens workspace"),Desk->GetWidgetFromName(TEXT("Workspace_Empty"))->GetVisibility(),ESlateVisibility::Collapsed);
            if (FParse::Param(FCommandLine::Get(),TEXT("CheckBellEndpoints")))
            {
                auto& App = FSlateApplication::Get();
                FAssetCompilingManager::Get().FinishAllCompilation();
                IStreamingManager::Get().StreamAllResources(0.f);
                FlushRenderingCommands();
                App.Tick();
                TArray<FColor> Pixels;
                FIntVector Size;
                if(App.TakeScreenshot(Window->GetContent(),Pixels,Size))
                    FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/TEXT("BellEndpointPins.bmp")),Size.X,Size.Y,Pixels.GetData());
            }
			if (FParse::Param(FCommandLine::Get(),TEXT("CaptureArchiveBell")))
			{
				auto& App = FSlateApplication::Get();
				App.Tick();
				auto FindTag = [](const TSharedRef<SWidget>& Item, FName Tag, auto&& Self) -> TSharedPtr<SWidget>
				{
					if (Item->GetTag() == Tag) return Item;
					auto* Children = Item->GetChildren();
					for (int32 Index = 0; Index < Children->Num(); ++Index)
						if (auto Found = Self(Children->GetChildAt(Index), Tag, Self)) return Found;
					return nullptr;
				};
				auto* MaterialView = FindView(Window->GetContent(), TEXT("Button_MaterialGoToTower"), FindView);
				const auto Board = FindTag(Window->GetContent(), TEXT("BellBoardViewport"), FindTag);
				if (!TestTrue(TEXT("Material rail and board available"), MaterialView && Board)) return false;
				TestFalse(TEXT("The drop slot is hidden on first open"),
					FindTag(Window->GetContent(), TEXT("BellInitialMiddleGuide"), FindTag).IsValid());
				const auto AddEvent = FindTag(Window->GetContent(), TEXT("BellOpenEventSlot"), FindTag);
				if (!TestTrue(TEXT("The initial timeline has a clickable add button"), AddEvent.IsValid())) return false;
				const FGeometry& AddGeometry = AddEvent->GetCachedGeometry();
				const FVector2D AtAdd = AddGeometry.LocalToAbsolute(AddGeometry.GetLocalSize() * .5);
				const TSet<FKey> LeftPressed{EKeys::LeftMouseButton};
				App.ProcessMouseMoveEvent(FPointerEvent(0, AtAdd, App.GetCursorPos(), {}, EKeys::Invalid, 0.f, FModifierKeysState()));
				App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),
					FPointerEvent(0, AtAdd, AtAdd, LeftPressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
				App.ProcessMouseButtonUpEvent(
					FPointerEvent(0, AtAdd, AtAdd, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
				App.Tick(ESlateTickType::TimeAndWidgets);
				const auto FooterText = [&](const TCHAR* Tag) {
					const auto Label = FindTag(Window->GetContent(), Tag, FindTag);
					return Label ? StaticCastSharedPtr<STextBlock>(Label)->GetText().ToString() : FString();
				};
				TestEqual(TEXT("An empty mainline counts both red endpoint marks"), FooterText(TEXT("BellFooterStatus")), FString(TEXT("待处理事件：2")));
				const auto InitialGuide = FindTag(Window->GetContent(), TEXT("BellInitialMiddleGuide"), FindTag);
				if (!TestTrue(TEXT("Clicking the add button reveals the first-stage slot"), InitialGuide.IsValid())) return false;
				FPlatformProcess::Sleep(.30f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				if (FParse::Param(FCommandLine::Get(), TEXT("CheckBellEndpoints")))
				{
					TArray<FColor> OpenedPixels;
					FIntVector OpenedSize;
					if (TestTrue(TEXT("Capture the opened middle slot"), App.TakeScreenshot(Window->GetContent(), OpenedPixels, OpenedSize)))
									FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellOpenedBoardScale.bmp")), OpenedSize.X, OpenedSize.Y, OpenedPixels.GetData());
				}
				const auto CloseEvent = FindTag(Window->GetContent(), TEXT("BellCloseEventSlot"), FindTag);
				if (!TestTrue(TEXT("The opened slot has a close control"), CloseEvent.IsValid())) return false;
				auto ClickAt = [&](const FVector2D& Position) {
					App.ProcessMouseMoveEvent(FPointerEvent(0, Position, App.GetCursorPos(), {}, EKeys::Invalid, 0.f, FModifierKeysState()));
					App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),
						FPointerEvent(0, Position, Position, LeftPressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
					App.ProcessMouseButtonUpEvent(FPointerEvent(0, Position, Position, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
					App.Tick(ESlateTickType::TimeAndWidgets);
				};
				const FGeometry& CloseGeometry = CloseEvent->GetCachedGeometry();
				ClickAt(CloseGeometry.LocalToAbsolute(CloseGeometry.GetLocalSize() * .5f));
				auto ReopenedAdd = FindTag(Window->GetContent(), TEXT("BellOpenEventSlot"), FindTag);
				if (!TestTrue(TEXT("Clicking close restores the add button"), ReopenedAdd.IsValid())) return false;
				TestFalse(TEXT("Clicking close hides the empty slot"),
					FindTag(Window->GetContent(), TEXT("BellInitialMiddleGuide"), FindTag).IsValid());
				FPlatformProcess::Sleep(.30f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				const auto ClickOpeningWidget = [&](const TCHAR* WidgetTag) {
					const auto Target = FindTag(Window->GetContent(), WidgetTag, FindTag);
					if (!TestTrue(WidgetTag, Target.IsValid())) return;
					const auto Geometry = Target->GetCachedGeometry();
					ClickAt(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f));
					FPlatformProcess::Sleep(.30f);
					App.Tick(ESlateTickType::TimeAndWidgets);
				};
				ClickOpeningWidget(TEXT("BellCardStart"));
				ClickOpeningWidget(TEXT("BellStartBranchQuestion"));
				const auto OpeningBranch = FindTag(Window->GetContent(), TEXT("BellBranchSlotGuide"), FindTag);
				if (!TestTrue(TEXT("The opening question reveals its slot"), OpeningBranch.IsValid())) return false;
				const auto& BranchGeometry = OpeningBranch->GetCachedGeometry();
				const auto& ViewportGeometry = Board->GetCachedGeometry();
				TestTrue(TEXT("The whole upper branch slot fits inside the board"),
					ViewportGeometry.IsUnderLocation(BranchGeometry.LocalToAbsolute(FVector2D::ZeroVector))
					&& ViewportGeometry.IsUnderLocation(BranchGeometry.LocalToAbsolute(BranchGeometry.GetLocalSize())));
				TArray<FColor> BranchPixels;
				FIntVector BranchSize;
				if (App.TakeScreenshot(Window->GetContent(), BranchPixels, BranchSize))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellOpeningBranchFit.bmp")),
						BranchSize.X, BranchSize.Y, BranchPixels.GetData());
				ClickOpeningWidget(TEXT("BellCloseBranchSlot"));
				ReopenedAdd = FindTag(Window->GetContent(), TEXT("BellOpenEventSlot"), FindTag);
				if (!TestTrue(TEXT("The initial plus is still available"), ReopenedAdd.IsValid())) return false;
				const FGeometry& ReopenedGeometry = ReopenedAdd->GetCachedGeometry();
				ClickAt(ReopenedGeometry.LocalToAbsolute(ReopenedGeometry.GetLocalSize() * .5f));
				if (!TestTrue(TEXT("The add button can reopen the slot"),
					FindTag(Window->GetContent(), TEXT("BellInitialMiddleGuide"), FindTag).IsValid())) return false;
				FPlatformProcess::Sleep(.30f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				if (FParse::Param(FCommandLine::Get(), TEXT("CheckMaterialHover")))
				{
					const TCHAR* Names[] = {TEXT("Button_MaterialGoToTower"), TEXT("Button_MaterialBellWitness")};
					const TCHAR* Captures[] = {TEXT("ArchiveHoverSingle.bmp"), TEXT("ArchiveHoverDouble.bmp")};
					const FName HoverBrush = CastChecked<UButton>(MaterialView->GetWidgetFromName(Names[0]))->GetStyle().Hovered.GetResourceName();
					TestTrue(TEXT("Hover brush uses the supplied gold paper"), HoverBrush.ToString().EndsWith(TEXT("material-hover-box.png")));
					for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
					{
						auto* Row = CastChecked<UButton>(MaterialView->GetWidgetFromName(Names[Index]));
						const auto& Geometry = Row->GetCachedGeometry();
						const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
						App.ProcessMouseMoveEvent(FPointerEvent(0, Center, App.GetCursorPos(), {}, EKeys::Invalid, 0.f, FModifierKeysState()));
						TestTrue(Names[Index], Row->IsHovered());
						TestEqual(TEXT("Both rows use the same hover image"), Row->GetStyle().Hovered.GetResourceName(), HoverBrush);
						TestTrue(TEXT("Hover preserves the edge thickness"), Row->GetStyle().Hovered.DrawAs == ESlateBrushDrawType::Box
							&& Row->GetStyle().Hovered.GetMargin().Top > 0.f);
						App.Tick();
						TArray<FColor> Pixels;
						FIntVector Size;
						if (TestTrue(TEXT("Capture material hover"), App.TakeScreenshot(Window->GetContent(), Pixels, Size)))
							TestTrue(TEXT("Save material hover"), FFileHelper::CreateBitmap(
								*(FPaths::ProjectLogDir() / Captures[Index]), Size.X, Size.Y, Pixels.GetData()));
					}
				}
				auto Drag = [&](const TCHAR* Name, FVector2D To, bool bExpectPreview = false)
				{
					const auto Row = MaterialView->GetWidgetFromName(FName(Name))->TakeWidget();
					const auto& Geometry = Row->GetCachedGeometry();
					const FVector2D From = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
					const FVector2D Between = From + FVector2D(Geometry.GetAbsoluteSize().X * .30, 0);
					const TSet<FKey> Left{EKeys::LeftMouseButton};
					auto Event = [&](FVector2D Position, FVector2D Last, const TSet<FKey>& Buttons, FKey Key)
					{
						return FPointerEvent(0, Position, Last, Buttons, Key, 0.f, FModifierKeysState());
					};
					App.ProcessMouseMoveEvent(Event(From, From, {}, EKeys::Invalid));
					App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), Event(From, From, Left, EKeys::LeftMouseButton));
					App.ProcessMouseMoveEvent(Event(Between, From, Left, EKeys::Invalid));
					const auto Lifting = App.GetDragDroppingContent();
					TestTrue(TEXT("Tethered row reserves its slot while painted above the rail"), Lifting && !Lifting->GetDefaultDecorator()
						&& Row->GetRenderOpacity() == 1.f && Row->GetVisibility() == EVisibility::Hidden);
					if (FParse::Param(FCommandLine::Get(), TEXT("CaptureMaterialPull")))
					{
						App.Tick();
						TArray<FColor> Pixels;
						FIntVector Size;
						if (TestTrue(TEXT("Capture lifted row"), App.TakeScreenshot(Window->GetContent(), Pixels, Size)))
							FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/FString::Printf(TEXT("Pull_%s.bmp"), Name)), Size.X, Size.Y, Pixels.GetData());
					}
					App.ProcessMouseMoveEvent(Event(To, Between, Left, EKeys::Invalid));
					const auto Operation = App.GetDragDroppingContent();
					App.Tick(ESlateTickType::Widgets);
					const auto Preview = FindTag(Window->GetContent(), TEXT("BellMiddlePreview"), FindTag);
					TestTrue(TEXT("Dragging over the center slot shows the card preview"),
						Preview && Preview->GetVisibility().IsVisible() == bExpectPreview);
					TestTrue(TEXT("Detached material still paints the original strip above the board"),
						Operation && Operation->IsWindowlessOperation() && !Operation->GetDefaultDecorator()
						&& Row->GetVisibility() == EVisibility::Hidden);
					if (FParse::Param(FCommandLine::Get(), TEXT("CaptureMaterialPull")) && To.X > From.X)
					{
						FPlatformProcess::Sleep(.13f);
						App.Tick(ESlateTickType::Time);
						App.ProcessMouseMoveEvent(Event(To, Between, Left, EKeys::Invalid));
						TArray<FColor> Pixels;
						FIntVector Size;
						if (TestTrue(TEXT("Capture level strip"), App.TakeScreenshot(Window->GetContent(), Pixels, Size)))
							FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/FString::Printf(TEXT("Detached_%s.bmp"), Name)), Size.X, Size.Y, Pixels.GetData());
						const auto& StripGeometry = Row->GetCachedGeometry();
						const FVector2D StripCenter = StripGeometry.LocalToAbsolute(StripGeometry.GetLocalSize() * .5);
						TestTrue(FString::Printf(TEXT("Level strip grab point %s matches cursor %s"), *StripCenter.ToString(), *To.ToString()),
							StripCenter.Equals(To, 1.0));
						TestTrue(TEXT("Detached strip returns to horizontal"),
							FMath::IsNearlyEqual(StripGeometry.LocalToAbsolute(FVector2D::ZeroVector).Y,
								StripGeometry.LocalToAbsolute(FVector2D(StripGeometry.GetLocalSize().X, 0)).Y, 1.0));
					}
					if (bExpectPreview && Preview)
					{
						FPlatformProcess::Sleep(.40f);
						App.Tick(ESlateTickType::TimeAndWidgets);
						const FVector2D Outside = Board->GetCachedGeometry().LocalToAbsolute(FVector2D(500, 100));
						App.ProcessMouseMoveEvent(Event(Outside, To, Left, EKeys::Invalid));
						App.Tick(ESlateTickType::Widgets);
						TestTrue(TEXT("Leaving the slot preserves the start of the fade"), Preview->GetVisibility().IsVisible());
						FPlatformProcess::Sleep(.14f);
						App.Tick(ESlateTickType::TimeAndWidgets);
						TestTrue(TEXT("The preview remains visible during its fade"), Preview->GetVisibility().IsVisible());
						if (FParse::Param(FCommandLine::Get(), TEXT("CaptureMaterialPull")))
						{
							TArray<FColor> Pixels;
							FIntVector Size;
							if (TestTrue(TEXT("Capture preview fading out"), App.TakeScreenshot(Window->GetContent(), Pixels, Size)))
								FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/TEXT("ArchiveMiddleFadeOut.bmp")), Size.X, Size.Y, Pixels.GetData());
						}
						FPlatformProcess::Sleep(.40f);
						App.Tick(ESlateTickType::TimeAndWidgets);
						TestTrue(TEXT("Card preview clears after fading out"), !Preview->GetVisibility().IsVisible());
						App.ProcessMouseMoveEvent(Event(To, Outside, Left, EKeys::Invalid));
					}
					App.ProcessMouseButtonUpEvent(Event(To, To, {}, EKeys::LeftMouseButton));
					if (bExpectPreview && FParse::Param(FCommandLine::Get(), TEXT("CaptureMaterialPull")))
					{
						auto CaptureLanding = [&](const TCHAR* File)
						{
							TArray<FColor> Pixels;
							FIntVector Size;
							if (TestTrue(TEXT("Capture card landing"), App.TakeScreenshot(Window->GetContent(), Pixels, Size)))
								FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/File), Size.X, Size.Y, Pixels.GetData());
						};
						CaptureLanding(TEXT("ArchiveLandingStart.bmp"));
						FPlatformProcess::Sleep(.19f);
						App.Tick(ESlateTickType::Time);
						CaptureLanding(TEXT("ArchiveLandingEnd.bmp"));
						FPlatformProcess::Sleep(.32f);
						App.Tick(ESlateTickType::TimeAndWidgets);
						CaptureLanding(TEXT("ArchivePresetSlotsAfterEvent.bmp"));
					}
					App.Tick();
					const auto IdlePreview = FindTag(Window->GetContent(), TEXT("BellMiddlePreview"), FindTag);
					if (bExpectPreview && IdlePreview && IdlePreview->GetVisibility().IsVisible())
					{
						FPlatformProcess::Sleep(.30f);
						App.Tick(ESlateTickType::TimeAndWidgets);
					}
					TestTrue(TEXT("Card preview clears when the drag ends"), IdlePreview && !IdlePreview->GetVisibility().IsVisible());
					const auto Button = StaticCastSharedRef<SButton>(Row);
					TestFalse(TEXT("Released material clears its hover state"), Button->IsHovered());
					const auto* MaterialButton = CastChecked<UButton>(MaterialView->GetWidgetFromName(FName(Name)));
					TestEqual(TEXT("Released material restores its normal paper"),
						Button->GetBorderImage()->GetResourceName(), MaterialButton->GetStyle().Normal.GetResourceName());
					App.ProcessMouseMoveEvent(Event(From, To, {}, EKeys::Invalid));
					TestTrue(TEXT("Returning the pointer to the row re-enables hover"), Button->IsHovered());
					App.ProcessMouseMoveEvent(Event(To, From, {}, EKeys::Invalid));
				};
				const auto& BoardGeometry = Board->GetCachedGeometry();
				Drag(TEXT("Button_MaterialGoToTower"), BoardGeometry.LocalToAbsolute(FVector2D(500, 300)), true);
				TestTrue(TEXT("Pointer drag from rail places the card"), FindTag(Window->GetContent(), TEXT("BellMaterial_3"), FindTag).IsValid());
				FPlatformProcess::Sleep(.52f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				Drag(TEXT("Button_MaterialPullRope"), BoardGeometry.LocalToAbsolute(FVector2D(500, 100)));
				TestFalse(TEXT("Pointer drop in empty canvas cancels"), FindTag(Window->GetContent(), TEXT("BellMaterial_1"), FindTag).IsValid());
				Drag(TEXT("Button_MaterialPullRope"), BoardGeometry.LocalToAbsolute(FVector2D(-25, 290)));
				TestFalse(TEXT("Pointer drop outside the canvas cancels"), FindTag(Window->GetContent(), TEXT("BellMaterial_1"), FindTag).IsValid());
				TestTrue(TEXT("Rejected pointer drops preserve the placed event"), FindTag(Window->GetContent(), TEXT("BellMaterial_3"), FindTag).IsValid());
				for (const TCHAR* HintTag : {TEXT("BellInsertBeforeHint"), TEXT("BellInsertAfterHint"), TEXT("BellObjectBranchHint"), TEXT("BellFactBranchHint")})
					TestFalse(TEXT("The three-card mainline has no preset branch slots"),
						FindTag(Window->GetContent(), HintTag, FindTag).IsValid());
				FAssetCompilingManager::Get().FinishAllCompilation();
				IStreamingManager::Get().StreamAllResources(0.f);
				FlushRenderingCommands();
				FSlateApplication::Get().Tick();
				TArray<FColor> Pixels;
				FIntVector Size;
				if (TestTrue(TEXT("Capture desk"),FSlateApplication::Get().TakeScreenshot(Window->GetContent(),Pixels,Size)))
					TestTrue(TEXT("Save desk"),FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/TEXT("ArchiveBellScaledMainline.bmp")),Size.X,Size.Y,Pixels.GetData()));
				const auto BeforePlus = FindTag(Window->GetContent(), TEXT("BellBeforeEventPlus"), FindTag);
				const auto AfterPlus = FindTag(Window->GetContent(), TEXT("BellAfterEventPlus"), FindTag);
				TestTrue(TEXT("Mainline plus buttons stay hidden before a card is selected"),
					BeforePlus && AfterPlus && !BeforePlus->GetVisibility().IsVisible() && !AfterPlus->GetVisibility().IsVisible());
				TestFalse(TEXT("There is no witness button below the bell"),
					FindTag(Window->GetContent(), TEXT("BellOpenWitnessSlot"), FindTag).IsValid());
				auto SettleCardFeedback = [&] {
					for (int32 Frame = 0; Frame < 12; ++Frame)
					{
						FPlatformProcess::Sleep(.016f);
						App.Tick(ESlateTickType::TimeAndWidgets);
					}
				};
				const auto StartCard = FindTag(Window->GetContent(), TEXT("BellCardStart"), FindTag);
				if (!TestTrue(TEXT("The start card has a selectable surface"), StartCard.IsValid())) return false;
				const auto MiddleCard = FindTag(Window->GetContent(), TEXT("BellCardMiddle"), FindTag);
				const auto EndCardAtRest = FindTag(Window->GetContent(), TEXT("BellCardEnd"), FindTag);
				if (!TestTrue(TEXT("The middle and end cards are visible"), MiddleCard && EndCardAtRest)) return false;
				const auto HorizontalGap = [](const TSharedPtr<SWidget>& Left, const TSharedPtr<SWidget>& Right) {
					const auto& LeftGeometry = Left->GetCachedGeometry();
					const auto& RightGeometry = Right->GetCachedGeometry();
					return RightGeometry.LocalToAbsolute(FVector2D::ZeroVector).X
						- LeftGeometry.LocalToAbsolute(LeftGeometry.GetLocalSize()).X;
				};
				const double RestingLeftGap = HorizontalGap(StartCard, MiddleCard);
				const double RestingRightGap = HorizontalGap(MiddleCard, EndCardAtRest);
				const auto CornersVisible = [&](const TCHAR* Tag) {
					const auto Corners = FindTag(Window->GetContent(), Tag, FindTag);
					return Corners && Corners->GetVisibility().IsVisible();
				};
				const FGeometry BeforePress = StartCard->GetCachedGeometry();
				const FVector2D StartCenter = BeforePress.LocalToAbsolute(BeforePress.GetLocalSize() * .5f);
				App.ProcessMouseMoveEvent(FPointerEvent(0, StartCenter, App.GetCursorPos(), {}, EKeys::Invalid, 0.f, FModifierKeysState()));
				SettleCardFeedback();
				TestTrue(TEXT("Hovering shows the copper corners before any click"), CornersVisible(TEXT("BellSelectedStart")));
				App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),
					FPointerEvent(0, StartCenter, StartCenter, LeftPressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
				FPlatformProcess::Sleep(.06f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				TestTrue(TEXT("The pressed card contracts"),
					StartCard->GetCachedGeometry().GetAbsoluteSize().X < BeforePress.GetAbsoluteSize().X);
				App.ProcessMouseButtonUpEvent(FPointerEvent(0, StartCenter, StartCenter, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
				SettleCardFeedback();
				TestTrue(TEXT("The card rebounds to its resting size"),
					FMath::IsNearlyEqual(StartCard->GetCachedGeometry().GetAbsoluteSize().X, BeforePress.GetAbsoluteSize().X, 1.f));
				TestTrue(TEXT("Corners stay visible while still hovering"), CornersVisible(TEXT("BellSelectedStart")));
				TestEqual(TEXT("Selecting a red card shows its conflict status"), FooterText(TEXT("BellFooterStatus")), FString(TEXT("存在疑点")));
				const auto IsBranchVisible = [&](const TCHAR* Tag) {
					const auto Branch = FindTag(Window->GetContent(), Tag, FindTag);
					return Branch && Branch->GetVisibility().IsHitTestVisible();
				};
				TestTrue(TEXT("The start card shows its upper branch"), IsBranchVisible(TEXT("BellStartBranchQuestion")));
				TestTrue(TEXT("The start card shows its lower branch"), IsBranchVisible(TEXT("BellStartBranchAlert")));
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellCardSelection.bmp")), Size.X, Size.Y, Pixels.GetData());
				for (const auto& SelectionTags : {TPair<const TCHAR*, const TCHAR*>(TEXT("BellCardEnd"), TEXT("BellSelectedEnd")),
					TPair<const TCHAR*, const TCHAR*>(TEXT("BellCardMiddle"), TEXT("BellSelectedMiddle"))})
				{
					const auto Surface = FindTag(Window->GetContent(), SelectionTags.Key, FindTag);
					if (!TestTrue(SelectionTags.Key, Surface.IsValid())) return false;
					const FGeometry& SurfaceGeometry = Surface->GetCachedGeometry();
					ClickAt(SurfaceGeometry.LocalToAbsolute(SurfaceGeometry.GetLocalSize() * .5f));
					SettleCardFeedback();
					TestTrue(SelectionTags.Value, CornersVisible(SelectionTags.Value));
					TestEqual(TEXT("Selecting a yellow card shows its evidence status"), FooterText(TEXT("BellFooterNote")),
						FString(TEXT("这张卡尚缺少关键材料支撑")));
					TestFalse(TEXT("Previous selection clears when another card is clicked"), CornersVisible(TEXT("BellSelectedStart")));
					const bool bMiddle = FCString::Strcmp(SelectionTags.Key, TEXT("BellCardMiddle")) == 0;
					TestEqual(TEXT("The middle card shows the question branch"), IsBranchVisible(TEXT("BellBranchQuestion")), bMiddle);
					TestEqual(TEXT("The end card shows the alert branch"), IsBranchVisible(TEXT("BellEndBranchAlert")), !bMiddle);
					TestFalse(TEXT("The start card's branches lose hit testing when deselected"),
						IsBranchVisible(TEXT("BellStartBranchQuestion")) || IsBranchVisible(TEXT("BellStartBranchAlert")));
				}
				const FVector2D EmptyPoint = BoardGeometry.LocalToAbsolute(FVector2D(500, 100));
				TestTrue(TEXT("The selected middle card can open all four directions"),
					IsBranchVisible(TEXT("BellMiddleBranchBelow")) && IsBranchVisible(TEXT("BellBranchQuestion"))
					&& IsBranchVisible(TEXT("BellAfterEventPlus")) && IsBranchVisible(TEXT("BellBeforeEventPlus")));
				TestTrue(TEXT("Only showing the plus buttons opens up both surrounding gaps"),
					HorizontalGap(StartCard, MiddleCard) > RestingLeftGap + 8.
					&& HorizontalGap(MiddleCard, EndCardAtRest) > RestingRightGap + 8.);
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellMiddleFourWays.bmp")), Size.X, Size.Y, Pixels.GetData());
				{
					const auto Branch = FindTag(Window->GetContent(), TEXT("BellBranchQuestion"), FindTag);
					if (!TestTrue(TEXT("The question branch can be pressed"), Branch.IsValid())) return false;
					const auto Geometry = Branch->GetCachedGeometry();
					ClickAt(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f));
					TestEqual(TEXT("Pressing a branch keeps the event selected"), FooterText(TEXT("BellFooterNote")),
						FString(TEXT("这张卡尚缺少关键材料支撑")));
				}
				SettleCardFeedback();
				const auto HasSlot = [&](const TCHAR* WidgetTag) {
					return FindTag(Window->GetContent(), WidgetTag, FindTag).IsValid();
				};
				const auto ClickWidget = [&](const TCHAR* WidgetTag) {
					const auto Target = FindTag(Window->GetContent(), WidgetTag, FindTag);
					if (!TestTrue(WidgetTag, Target.IsValid())) return;
					const auto Geometry = Target->GetCachedGeometry();
					ClickAt(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f));
					SettleCardFeedback();
				};
				TestTrue(TEXT("The event question opens a branch slot"), HasSlot(TEXT("BellBranchSlotGuide")));
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellCurvedSlot.bmp")), Size.X, Size.Y, Pixels.GetData());
				ClickWidget(TEXT("BellCardStart"));
				ClickWidget(TEXT("BellStartBranchQuestion"));
				TestFalse(TEXT("The active start question is replaced by its slot"), HasSlot(TEXT("BellStartBranchQuestion")));
				ClickWidget(TEXT("BellStartBranchAlert"));
				TestTrue(TEXT("Switching branches restores the first question button"), IsBranchVisible(TEXT("BellStartBranchQuestion")));
				TestTrue(TEXT("The alert opens a branch slot"), HasSlot(TEXT("BellBranchSlotGuide")));
				ClickWidget(TEXT("BellBeforeEventPlus"));
				TestFalse(TEXT("Opening a plus closes the branch slot"), HasSlot(TEXT("BellBranchSlotGuide")));
				TestTrue(TEXT("The plus opens an inline slot"), HasSlot(TEXT("BellInlineEventGuide")));
				SettleCardFeedback();
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellInlineSlotFit.bmp")), Size.X, Size.Y, Pixels.GetData());
				ClickWidget(TEXT("BellCardEnd"));
				TestTrue(TEXT("Selecting the end exposes only the left, upper and lower add controls"),
					IsBranchVisible(TEXT("BellAfterEventPlus")) && IsBranchVisible(TEXT("BellEndBranchAbove"))
					&& IsBranchVisible(TEXT("BellEndBranchAlert")) && !IsBranchVisible(TEXT("BellBeforeEventPlus"))
					&& !HasSlot(TEXT("BellAfterEndPlus")));
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellEndThreeWays.bmp")), Size.X, Size.Y, Pixels.GetData());
				ClickWidget(TEXT("BellAfterEventPlus"));
				TestTrue(TEXT("The end card's left add control opens the preceding slot"), HasSlot(TEXT("BellInlineEventGuide")));
				TestTrue(TEXT("Opening the second plus restores the first"), HasSlot(TEXT("BellBeforeEventPlus")));
				ClickWidget(TEXT("BellCardEnd"));
				ClickWidget(TEXT("BellEndBranchAlert"));
				TestFalse(TEXT("Opening a branch closes the inline slot"), HasSlot(TEXT("BellInlineEventGuide")));
				ClickWidget(TEXT("BellCloseBranchSlot"));
				TestTrue(TEXT("Closing the slot restores its alert button"), IsBranchVisible(TEXT("BellEndBranchAlert")));
				ClickWidget(TEXT("BellCardMiddle"));
				App.ProcessMouseMoveEvent(FPointerEvent(0, EmptyPoint, App.GetCursorPos(), {}, EKeys::Invalid, 0.f, FModifierKeysState()));
				SettleCardFeedback();
				TestFalse(TEXT("Leaving the card fades its corners without a click"), CornersVisible(TEXT("BellSelectedMiddle")));
				ClickAt(EmptyPoint);
				TestEqual(TEXT("Clicking blank canvas restores the count of remaining red marks"),
					FooterText(TEXT("BellFooterStatus")), FString(TEXT("待处理事件：1")));

				auto DragPlacedCard = [&](bool bReturnToSlot) {
					const auto Placed = FindTag(Window->GetContent(), TEXT("BellMaterial_3"), FindTag);
					if (!TestTrue(TEXT("The event card is available to drag"), Placed.IsValid())) return;
					const auto& PlacedGeometry = Placed->GetCachedGeometry();
					const FVector2D From = PlacedGeometry.LocalToAbsolute(PlacedGeometry.GetLocalSize() * .5f);
					const FVector2D Away = From - FVector2D(0, 145);
					const FVector2D End = bReturnToSlot ? From : Away;
					App.ProcessMouseMoveEvent(FPointerEvent(0, From, App.GetCursorPos(), {}, EKeys::Invalid, 0.f, FModifierKeysState()));
					App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),
						FPointerEvent(0, From, From, LeftPressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
					App.ProcessMouseMoveEvent(FPointerEvent(0, Away, From, LeftPressed, EKeys::Invalid, 0.f, FModifierKeysState()));
					TestTrue(TEXT("The placed card starts a pointer drag"), App.GetDragDroppingContent().IsValid());
					FPlatformProcess::Sleep(.10f);
					App.Tick(ESlateTickType::TimeAndWidgets);
					const auto LiftedGuide = FindTag(Window->GetContent(), TEXT("BellLiftedMiddleGuide"), FindTag);
					TestTrue(TEXT("The original slot is visible before the card is released"),
						LiftedGuide && LiftedGuide->GetVisibility().IsVisible());
					if (!bReturnToSlot && App.TakeScreenshot(Window->GetContent(), Pixels, Size))
						FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellLiftedSlotFade.bmp")), Size.X, Size.Y, Pixels.GetData());
					if (bReturnToSlot)
						App.ProcessMouseMoveEvent(FPointerEvent(0, End, Away, LeftPressed, EKeys::Invalid, 0.f, FModifierKeysState()));
					App.ProcessMouseButtonUpEvent(FPointerEvent(0, End, End, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
					App.Tick(ESlateTickType::TimeAndWidgets);
				};
				DragPlacedCard(true);
				TestTrue(TEXT("Dropping the card back into its slot keeps it in the draft"),
					FindTag(Window->GetContent(), TEXT("BellMaterial_3"), FindTag).IsValid());
				DragPlacedCard(false);
				TestFalse(TEXT("Dragging the card away removes it from the draft"),
					FindTag(Window->GetContent(), TEXT("BellMaterial_3"), FindTag).IsValid());
				TestTrue(TEXT("Dragging the card away restores the empty slot"),
					FindTag(Window->GetContent(), TEXT("BellInitialMiddleGuide"), FindTag).IsValid());
				FPlatformProcess::Sleep(.50f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellSlotAfterRemoval.bmp")), Size.X, Size.Y, Pixels.GetData());
				const auto DropInto = [&](const TCHAR* MaterialRow, const TCHAR* SlotTag, bool bExpectMiddlePreview = false) {
					const auto Slot = FindTag(Window->GetContent(), SlotTag, FindTag);
					if (!TestTrue(SlotTag, Slot.IsValid())) return;
					const auto Geometry = Slot->GetCachedGeometry();
					Drag(MaterialRow, Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f), bExpectMiddlePreview);
					SettleCardFeedback();
				};
				DropInto(TEXT("Button_MaterialBellWitness"), TEXT("BellInitialMiddleGuide"), true);
				TestTrue(TEXT("A fact can be dragged into the center"), HasSlot(TEXT("BellMaterial_0")));
				FPlatformProcess::Sleep(.52f);
				App.Tick(ESlateTickType::TimeAndWidgets);
				ClickWidget(TEXT("BellCardStart"));
				ClickWidget(TEXT("BellBeforeEventPlus"));
				DropInto(TEXT("Button_MaterialNorthWind"), TEXT("BellInlineEventGuide"));
				TestFalse(TEXT("A placed object replaces the inline guide"), HasSlot(TEXT("BellInlineEventGuide")));
				ClickWidget(TEXT("BellCardEnd"));
				ClickWidget(TEXT("BellEndBranchAlert"));
				SettleCardFeedback();
				const auto EndBranchSlot = FindTag(Window->GetContent(), TEXT("BellBranchSlotGuide"), FindTag);
				const auto EndCard = FindTag(Window->GetContent(), TEXT("BellCardEnd"), FindTag);
				if (!TestTrue(TEXT("The end card and its branch slot are visible"), EndBranchSlot && EndCard)) return false;
				const FGeometry& EndSlotGeometry = EndBranchSlot->GetCachedGeometry();
				const FGeometry& EndCardGeometry = EndCard->GetCachedGeometry();
				TestTrue(TEXT("The end branch opens to the right and fits in the viewport"),
					EndSlotGeometry.GetAbsolutePosition().X > EndCardGeometry.LocalToAbsolute(EndCardGeometry.GetLocalSize()).X
					&& BoardGeometry.IsUnderLocation(EndSlotGeometry.LocalToAbsolute(EndSlotGeometry.GetLocalSize())));
				DropInto(TEXT("Button_MaterialPullRope"), TEXT("BellBranchSlotGuide"));
				TestFalse(TEXT("A placed event replaces the branch guide"), HasSlot(TEXT("BellBranchSlotGuide")));
				TestTrue(TEXT("The extra cards stay on the board after later placement"),
					HasSlot(TEXT("BellExtraMaterial_4")) && HasSlot(TEXT("BellExtraMaterial_1")));
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellFreePlacement.bmp")), Size.X, Size.Y, Pixels.GetData());
				ClickWidget(TEXT("BellExtraMaterial_1"));
				SettleCardFeedback();
				TestTrue(TEXT("Selecting the lower branch card offers another lower layer and a right connection"),
					IsBranchVisible(TEXT("BellChildPlus_9_0")) && IsBranchVisible(TEXT("BellChildPlus_9_1")));
				TestFalse(TEXT("The route back to its parent has no plus"), HasSlot(TEXT("BellChildPlus_9_-1")));
				ClickWidget(TEXT("BellChildPlus_9_1"));
				DropInto(TEXT("Button_MaterialBellTower"), TEXT("BellBranchSlotGuide"));
				TestTrue(TEXT("A third-layer card can be placed by pointer"), HasSlot(TEXT("BellExtraMaterial_5")));
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellThirdLayer.bmp")), Size.X, Size.Y, Pixels.GetData());
				const auto ZoomCard = FindTag(Window->GetContent(), TEXT("BellCardStart"), FindTag);
				const auto ZoomSlider = FindTag(Window->GetContent(), TEXT("BellZoomSlider"), FindTag);
				if (!TestTrue(TEXT("The desk has a canvas zoom slider"), ZoomCard && ZoomSlider)) return false;
				const auto CardWidth = [&]{ return ZoomCard->GetCachedGeometry().GetAbsoluteSize().X; };
				const double FittedWidth = CardWidth();
				ClickWidget(TEXT("BellZoomIn"));
				TestTrue(TEXT("Zoom in enlarges the cards"), CardWidth() > FittedWidth + 1.);
				const auto SliderGeometry = ZoomSlider->GetCachedGeometry();
				ClickAt(SliderGeometry.LocalToAbsolute(SliderGeometry.GetLocalSize() * FVector2D(.8, .5)));
				SettleCardFeedback();
				TestTrue(TEXT("Clicking the axis changes the canvas zoom"), CardWidth() > FittedWidth + 10.);
				const double ClickedLevelWidth = CardWidth();
				ClickAt(SliderGeometry.LocalToAbsolute(SliderGeometry.GetLocalSize() * FVector2D(.78, .5)));
				SettleCardFeedback();
				TestTrue(TEXT("Nearby positions on the track snap to the same level"),
					FMath::IsNearlyEqual(CardWidth(), ClickedLevelWidth, 1.));
				ClickWidget(TEXT("BellZoomIn"));
				TestTrue(TEXT("Zoom in advances to the next level"), CardWidth() > ClickedLevelWidth + 1.);
				ClickWidget(TEXT("BellZoomOut"));
				TestTrue(TEXT("Zoom out returns to the previous level"), FMath::IsNearlyEqual(CardWidth(), ClickedLevelWidth, 1.));
				ClickWidget(TEXT("BellZoomReset"));
				TestTrue(TEXT("Reset restores the fitted canvas scale"), FMath::IsNearlyEqual(CardWidth(), FittedWidth, 1.));
				if (App.TakeScreenshot(Window->GetContent(), Pixels, Size))
					FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir() / TEXT("ArchiveBellZoomFooter.bmp")), Size.X, Size.Y, Pixels.GetData());
                if (FParse::Param(FCommandLine::Get(), TEXT("CheckMaterialScroll")))
                {
                    auto* View = FindView(Window->GetContent(),TEXT("Scroll_Materials"),FindView);
                    auto* Scroll = View ? Cast<UScrollBox>(View->GetWidgetFromName(TEXT("Scroll_Materials"))) : nullptr;
                    if (!TestNotNull(TEXT("Material list has its own viewport"), Scroll)) return false;
                    auto* AllFilter = CastChecked<UButton>(View->GetWidgetFromName(TEXT("Button_FilterAll")));
                    auto* EventFilter = CastChecked<UButton>(View->GetWidgetFromName(TEXT("Button_FilterEvent")));
                    auto* Face = AllFilter->GetStyle().Normal.GetResourceObject();
                    TestNotNull(TEXT("Default filter shows its paper insert"), Face);
                    StaticCastSharedRef<SButton>(EventFilter->TakeWidget())->SimulateClick();
                    const double Deadline = FPlatformTime::Seconds() + .5;
                    while (EventFilter->GetBackgroundColor().A < .99f && FPlatformTime::Seconds() < Deadline)
                    {
                        FPlatformProcess::Sleep(.01f);
                        FSlateApplication::Get().Tick();
                    }
                    TestTrue(TEXT("Selection fades to event and leaves the old well"),EventFilter->GetBackgroundColor().A >= .99f && AllFilter->GetBackgroundColor().A < .2f);
                    Pixels.Reset();
                    if (TestTrue(TEXT("Capture selected event filter"),FSlateApplication::Get().TakeScreenshot(Window->GetContent(),Pixels,Size)))
                        TestTrue(TEXT("Save selected event filter"),FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/TEXT("ArchiveEventFilter.bmp")),Size.X,Size.Y,Pixels.GetData()));
                    StaticCastSharedRef<SButton>(AllFilter->TakeWidget())->SimulateClick();
                    TestTrue(TEXT("Eight material buttons fit the reference view"), Scroll->GetScrollOffsetOfEnd() < 1.f);
                    // Only this test instance gets a second page of rows to exercise overflow.
                    TStrongObjectPtr<UUserWidget> More(NewObject<UUserWidget>(GetTransientPackage(),View->GetClass()));
                    if (!More->Initialize()) return false;
                    auto* ExtraRows = More->GetWidgetFromName(TEXT("List_MaterialEntries"));
                    ExtraRows->RemoveFromParent();
                    Scroll->AddChild(ExtraRows);
                    FSlateApplication::Get().Tick();
                    TestTrue(TEXT("A second page extends the scroll range"),Scroll->GetScrollOffsetOfEnd() > 100.f);
                    Pixels.Reset();
                    if (TestTrue(TEXT("Capture material overflow"),FSlateApplication::Get().TakeScreenshot(Window->GetContent(),Pixels,Size)))
                        TestTrue(TEXT("Save material overflow"),FFileHelper::CreateBitmap(*(FPaths::ProjectLogDir()/TEXT("ArchiveMaterialOverflow.bmp")),Size.X,Size.Y,Pixels.GetData()));
                    auto Slate = Scroll->TakeWidget();
                    const FPointerEvent Wheel(0,FVector2D::ZeroVector,FVector2D::ZeroVector,{},EKeys::Invalid,-1.f,FModifierKeysState());
                    TestTrue(TEXT("Material viewport handles the wheel"),Slate->OnMouseWheel(Slate->GetCachedGeometry(),Wheel).IsEventHandled());
                    TestTrue(TEXT("Wheel advances the material list"),Scroll->GetScrollOffset() > 0.f);
                    Scroll->ScrollToEnd();
                    FSlateApplication::Get().Tick();
                    TestTrue(TEXT("Final material row can be reached"),FMath::IsNearlyEqual(Scroll->GetScrollOffset(),Scroll->GetScrollOffsetOfEnd(),1.f));
                    ExtraRows->RemoveFromParent();
                }
			}
		}
		Widget->ClickPreviewButtonForTesting();
	}
	return true;
}

#endif
