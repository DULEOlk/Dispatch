#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionSubsystem.h"
#include "Commission/CommissionTypes.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "NPC/NPCSceneTypes.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Quest/QuestContentSubsystem.h"
#include "Quest/QuestTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/StoryDirector.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/CommissionPreparationViewModel.h"
#include "Widget/UCommissionUIBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionUIBaseApiTest, "Dispatch.Widget.CommissionUIBase.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionUIBaseApiTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("TargetNPC property exists"), FindFProperty<FObjectProperty>(UCommissionUIBase::StaticClass(), TEXT("TargetNPC")));
	TestNotNull(TEXT("AvailableQuests property exists"), FindFProperty<FArrayProperty>(UCommissionUIBase::StaticClass(), TEXT("AvailableQuests")));
	TestNotNull(TEXT("SelectedQuest property exists"), FindFProperty<FStructProperty>(UCommissionUIBase::StaticClass(), TEXT("SelectedQuest")));
	TestNotNull(TEXT("SelectedQuestIndex property exists"), FindFProperty<FIntProperty>(UCommissionUIBase::StaticClass(), TEXT("SelectedQuestIndex")));
	TestNotNull(TEXT("CurrentNPCInfo property exists"), FindFProperty<FStructProperty>(UCommissionUIBase::StaticClass(), TEXT("CurrentNPCInfo")));

	const TArray<FName> RequiredCallableNames = {
		TEXT("InitializeCommissionUI"),
		TEXT("SelectQuestByIndex"),
		TEXT("ConfirmCommission")
	};

	for (const FName FunctionName : RequiredCallableNames)
	{
		const UFunction* Function = UCommissionUIBase::StaticClass()->FindFunctionByName(FunctionName);
		TestNotNull(FString::Printf(TEXT("%s exists"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint callable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	const TArray<FName> RequiredEventNames = {
		TEXT("OnNPCInfoUpdated"),
		TEXT("OnQuestListUpdated"),
		TEXT("OnSelectedQuestUpdated"),
		TEXT("OnCommissionAssigned")
	};

	for (const FName EventName : RequiredEventNames)
	{
		const UFunction* Function = UCommissionUIBase::StaticClass()->FindFunctionByName(EventName);
		TestNotNull(FString::Printf(TEXT("%s event exists"), *EventName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint event"), *EventName.ToString()), Function->HasAnyFunctionFlags(FUNC_Event));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionUIBaseBehaviorTest, "Dispatch.Widget.CommissionUIBase.Behavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionUIBaseBehaviorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ANPCCharacter* NPC = TestWorld->SpawnActor<ANPCCharacter>();
	UCommissionUIBase* Widget = NewObject<UCommissionUIBase>(TestWorld);
	TestNotNull(TEXT("NPC spawned"), NPC);
	TestNotNull(TEXT("Commission widget created"), Widget);
	if (!NPC || !Widget)
	{
		return false;
	}

	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("Mara");
	NPC->NPCInfoComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Mara"));

	FQuestInfo FirstQuest;
	FirstQuest.QuestID = TEXT("BridgeRun");
	FirstQuest.QuestTitle = FText::FromString(TEXT("Bridge Run"));

	FQuestInfo SecondQuest;
	SecondQuest.QuestID = TEXT("MillDelivery");
	SecondQuest.QuestTitle = FText::FromString(TEXT("Mill Delivery"));

	const TArray<FQuestInfo> Quests = {FirstQuest, SecondQuest};
	Widget->InitializeCommissionUI(NPC, Quests);

	TestEqual(TEXT("Initialize stores target NPC"), Widget->TargetNPC.Get(), NPC);
	TestEqual(TEXT("Initialize stores quest list"), Widget->AvailableQuests.Num(), 2);
	TestEqual(TEXT("Initialize clears selected quest index"), Widget->SelectedQuestIndex, INDEX_NONE);
	TestEqual(TEXT("Initialize clears selected quest"), Widget->SelectedQuest.QuestID, NAME_None);
	TestEqual(TEXT("Initialize stores current NPC info"), Widget->CurrentNPCInfo.NPCID, FName(TEXT("Mara")));

	TestFalse(TEXT("Invalid selection is rejected"), Widget->SelectQuestByIndex(5));
	TestEqual(TEXT("Invalid selection keeps index cleared"), Widget->SelectedQuestIndex, INDEX_NONE);

	TestTrue(TEXT("Valid selection succeeds"), Widget->SelectQuestByIndex(1));
	TestEqual(TEXT("Selection stores index"), Widget->SelectedQuestIndex, 1);
	TestEqual(TEXT("Selection stores quest"), Widget->SelectedQuest.QuestID, FName(TEXT("MillDelivery")));

	TestTrue(TEXT("Confirm forwards selected quest to NPC commission component"), Widget->ConfirmCommission());
	TestTrue(TEXT("NPC commission component has active commission"), NPC->NPCCommissionComponent->bHasActiveCommission);
	TestEqual(TEXT("NPC commission component stores selected quest"), NPC->NPCCommissionComponent->ActiveCommission.QuestID, FName(TEXT("MillDelivery")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionUIBaseUnifiedBehaviorTest,
	"Dispatch.Widget.CommissionUIBase.UnifiedBehavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionUIBaseUnifiedBehaviorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	APlayerCharacter* Player = World ? World->SpawnActor<APlayerCharacter>() : nullptr;
	ANPCCharacter* NPC = World ? World->SpawnActor<ANPCCharacter>() : nullptr;
	ADayFlowManager* DayFlow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	AStoryDirector* Director = World ? World->SpawnActor<AStoryDirector>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	if (!World || !Player || !NPC || !DayFlow || !Director || !GameInstance)
	{
		return false;
	}
	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.Mara");
	NPC->NPCInfoComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Mara"));
	DayFlow->CurrentDay = 1;
	DayFlow->Phase = EStoryDayPhase::PlayingDay;

	FDispatchItemInfo Rope;
	Rope.ItemID = TEXT("Item.Rope");
	Rope.ItemName = FText::FromString(TEXT("Rope"));
	Player->AddItem(Rope);

	UDataTable* QuestTable = NewObject<UDataTable>();
	QuestTable->RowStruct = FQuestContentRow::StaticStruct();
	FQuestContentRow Quest;
	Quest.Title = FText::FromString(TEXT("Demo Commission"));
	Quest.DocumentID = TEXT("Document.Demo");
	Quest.DispatchRuleID = TEXT("Rule.Demo");
	QuestTable->AddRow(TEXT("Quest.Demo"), Quest);

	UDataTable* DocumentTable = NewObject<UDataTable>();
	DocumentTable->RowStruct = FReadableDocumentRow::StaticStruct();
	FReadableDocumentRow Document;
	FReadableTextSegment Segment;
	Segment.Text = FText::FromString(TEXT("Demo summary."));
	Document.Segments.Add(Segment);
	DocumentTable->AddRow(TEXT("Document.Demo"), Document);

	UDataTable* ClueTable = NewObject<UDataTable>();
	ClueTable->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow Evidence;
	Evidence.Title = FText::FromString(TEXT("Seal"));
	Evidence.CategoryID = TEXT("Evidence");
	ClueTable->AddRow(TEXT("Evidence.Seal"), Evidence);

	FCommissionRuleSetRow RuleSet;
	RuleSet.QuestID = TEXT("Quest.Demo");
	RuleSet.MaxPreparationSlots = 3;
	RuleSet.AllowedPreparationTypes = {
		ECommissionPreparationType::Item,
		ECommissionPreparationType::Clue,
		ECommissionPreparationType::Evidence
	};
	RuleSet.DefaultOutcomeID = TEXT("Outcome.Default");
	FCommissionBranchRule Default;
	Default.OutcomeID = RuleSet.DefaultOutcomeID;
	Default.Outcome.OutcomeID = Default.OutcomeID;
	RuleSet.Branches.Add(Default);
	FCommissionBranchRule Prepared;
	Prepared.OutcomeID = TEXT("Outcome.Prepared");
	Prepared.Outcome.OutcomeID = Prepared.OutcomeID;
	Prepared.Priority = 100;
	FCommissionPreparationRef RequiredRope;
	RequiredRope.Type = ECommissionPreparationType::Item;
	RequiredRope.ContentID = TEXT("Item.Rope");
	Prepared.Conditions.RequiredPreparations.Add(RequiredRope);
	Prepared.PreviewReactionText = FText::FromString(TEXT("That rope will help."));
	RuleSet.Branches.Add(Prepared);
	UDataTable* RuleTable = NewObject<UDataTable>();
	RuleTable->RowStruct = FCommissionRuleSetRow::StaticStruct();
	RuleTable->AddRow(TEXT("Rule.Demo"), RuleSet);

	UDataTable* DialogueTable = NewObject<UDataTable>();
	DialogueTable->RowStruct = FDialogueNodeRow::StaticStruct();
	UDataTable* SceneTable = NewObject<UDataTable>();
	SceneTable->RowStruct = FNPCSceneRow::StaticStruct();
	UQuestContentSubsystem* QuestContent = NewObject<UQuestContentSubsystem>(GameInstance);
	QuestContent->SetTablesForTesting(QuestTable, DocumentTable, ClueTable);
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	Clues->SetClueTableForTesting(ClueTable);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UCommissionSubsystem* Commissions = NewObject<UCommissionSubsystem>(GameInstance);
	Commissions->SetDependenciesForTesting(QuestContent, RuleTable, DialogueTable, SceneTable, Clues, State, Player);
	Commissions->SetOutcomeDependenciesForTesting(nullptr, nullptr, Director);
	TestTrue(TEXT("Pending demo commission is valid"), Commissions->SetPendingDispatchCommission(TEXT("Quest.Demo")));

	UCommissionUIBase* Widget = NewObject<UCommissionUIBase>(World);
	Widget->SetCommissionSubsystemForTesting(Commissions);
	TestTrue(TEXT("Unified UI initializes without Blueprint business logic"), Widget->InitializeCommissionDraft(NPC));
	TestEqual(TEXT("Unified UI stores current definition"), Widget->CurrentDefinition.CommissionID, FName(TEXT("Quest.Demo")));
	TestEqual(TEXT("Unified UI stores current NPC"), Widget->CurrentNPCInfo.NPCID, FName(TEXT("NPC.Mara")));
	TestEqual(TEXT("Unified UI exposes exactly three slots"), Widget->PreparationSlots.Num(), 3);
	TestTrue(TEXT("Empty slots do not expose the hidden default outcome"), Widget->CurrentOutcomeID.IsNone());
	TestTrue(TEXT("Valid default evaluation enables dispatch"), Widget->bCanDispatch);

	TestTrue(TEXT("First mixed slot can be selected"), Widget->SelectPreparationSlot(0));
	const TArray<UCommissionPreparationViewModel*> ViewModels = Widget->GetAvailablePreparationViewModels();
	UCommissionPreparationViewModel* RopeViewModel = nullptr;
	for (UCommissionPreparationViewModel* ViewModel : ViewModels)
	{
		if (ViewModel && ViewModel->Preparation == RequiredRope)
		{
			RopeViewModel = ViewModel;
			break;
		}
	}
	TestNotNull(TEXT("C++ view models include owned rope"), RopeViewModel);
	TestTrue(TEXT("Choosing view model updates the draft"), Widget->ChoosePreparation(RopeViewModel));
	TestEqual(TEXT("Slot mirrors selected rope"), Widget->PreparationSlots[0], RequiredRope);
	TestTrue(TEXT("Slot change does not expose the hidden matched outcome"), Widget->CurrentOutcomeID.IsNone());
	TestEqual(TEXT("Slot change refreshes NPC reaction"), Widget->CurrentPreviewReaction.ToString(), FString(TEXT("That rope will help.")));

	TestTrue(TEXT("Unified UI clears a slot"), Widget->ClearUnifiedPreparationSlot(0));
	TestTrue(TEXT("Cleared slot still exposes no hidden outcome"), Widget->CurrentOutcomeID.IsNone());
	Widget->CancelCommission();
	TestFalse(TEXT("Cancel discards subsystem draft"), Commissions->HasCurrentDraft());
	TestTrue(TEXT("Cancel leaves NPC available"), NPC->NPCCommissionComponent->IsAvailable());

	FCommissionBranchRule Ambiguous;
	Ambiguous.OutcomeID = TEXT("Outcome.Ambiguous");
	Ambiguous.Outcome.OutcomeID = Ambiguous.OutcomeID;
	RuleSet.Branches.Add(Ambiguous);
	FCommissionBranchRule AlsoAmbiguous;
	AlsoAmbiguous.OutcomeID = TEXT("Outcome.AlsoAmbiguous");
	AlsoAmbiguous.Outcome.OutcomeID = AlsoAmbiguous.OutcomeID;
	RuleSet.Branches.Add(AlsoAmbiguous);
	RuleTable->AddRow(TEXT("Rule.Demo"), RuleSet);
	TestTrue(TEXT("Pending commission can be selected again"), Commissions->SetPendingDispatchCommission(TEXT("Quest.Demo")));
	UCommissionUIBase* ErrorWidget = NewObject<UCommissionUIBase>(World);
	ErrorWidget->SetCommissionSubsystemForTesting(Commissions);
	TestTrue(TEXT("Valid definition still opens when current evaluation is ambiguous"), ErrorWidget->InitializeCommissionDraft(NPC));
	TestFalse(TEXT("Ambiguous evaluation disables dispatch"), ErrorWidget->bCanDispatch);
	TestFalse(TEXT("Ambiguous evaluation exposes a safe visible error"), ErrorWidget->CurrentErrorMessage.IsEmpty());
	ErrorWidget->CancelCommission();
	return true;
}

#endif
