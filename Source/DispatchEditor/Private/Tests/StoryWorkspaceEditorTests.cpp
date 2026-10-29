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
#endif
