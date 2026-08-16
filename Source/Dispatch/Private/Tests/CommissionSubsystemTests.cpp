#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionSubsystem.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "NPC/NPCSceneTypes.h"
#include "NPC/NPCSceneSubsystem.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Quest/LetterDefinition.h"
#include "Quest/QuestContentSubsystem.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"
#include "Tests/AutomationEditorCommon.h"

namespace Dispatch::CommissionSubsystemTests
{
FCommissionPreparationRef Prep(const ECommissionPreparationType Type, const TCHAR* ID)
{
	FCommissionPreparationRef Result;
	Result.Type = Type;
	Result.ContentID = ID;
	return Result;
}

FCommissionBranchRule Branch(const TCHAR* OutcomeID, const int32 Priority)
{
	FCommissionBranchRule Result;
	Result.OutcomeID = OutcomeID;
	Result.Priority = Priority;
	Result.Outcome.OutcomeID = OutcomeID;
	return Result;
}

struct FFixture
{
	UWorld* World = nullptr;
	UGameInstance* GameInstance = nullptr;
	APlayerCharacter* Player = nullptr;
	ANPCCharacter* NPC = nullptr;
	UQuestContentSubsystem* QuestContent = nullptr;
	UClueSubsystem* Clues = nullptr;
	UStoryWorldStateSubsystem* WorldState = nullptr;
	UCommissionSubsystem* Commissions = nullptr;
	UDialogueSubsystem* Dialogue = nullptr;
	UNPCSceneSubsystem* Scenes = nullptr;
	AStoryDirector* Director = nullptr;
	UDataTable* QuestTable = nullptr;
	UDataTable* DocumentTable = nullptr;
	UDataTable* ClueTable = nullptr;
	UDataTable* RuleTable = nullptr;
	UDataTable* DialogueTable = nullptr;
	UDataTable* SceneTable = nullptr;
	FCommissionRuleSetRow RuleSet;

	FFixture()
	{
		FAutomationEditorCommonUtils::CreateNewMap();
		World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		Player = World ? World->SpawnActor<APlayerCharacter>() : nullptr;
		NPC = World ? World->SpawnActor<ANPCCharacter>() : nullptr;
		GameInstance = NewObject<UGameInstance>();

		QuestTable = NewObject<UDataTable>();
		QuestTable->RowStruct = FQuestContentRow::StaticStruct();
		FQuestContentRow Quest;
		Quest.Title = FText::FromString(TEXT("Demo Commission"));
		Quest.DocumentID = TEXT("Document.Demo");
		Quest.DispatchRuleID = TEXT("Rule.Demo");
		QuestTable->AddRow(TEXT("Quest.Demo"), Quest);

		DocumentTable = NewObject<UDataTable>();
		DocumentTable->RowStruct = FReadableDocumentRow::StaticStruct();
		FReadableDocumentRow Document;
		FReadableTextSegment Segment;
		Segment.Text = FText::FromString(TEXT("Bring back a safe report."));
		Document.Segments.Add(Segment);
		DocumentTable->AddRow(TEXT("Document.Demo"), Document);

		ClueTable = NewObject<UDataTable>();
		ClueTable->RowStruct = FClueDefinitionRow::StaticStruct();
		FClueDefinitionRow RouteClue;
		RouteClue.Title = FText::FromString(TEXT("Route Map"));
		RouteClue.CategoryID = TEXT("Clue");
		ClueTable->AddRow(TEXT("Clue.Route"), RouteClue);
		FClueDefinitionRow SealEvidence;
		SealEvidence.Title = FText::FromString(TEXT("Broken Seal"));
		SealEvidence.CategoryID = TEXT("Evidence");
		ClueTable->AddRow(TEXT("Evidence.Seal"), SealEvidence);
		FClueDefinitionRow RewardClue;
		RewardClue.Title = FText::FromString(TEXT("Recovered Ledger"));
		RewardClue.CategoryID = TEXT("Clue");
		ClueTable->AddRow(TEXT("Clue.Reward"), RewardClue);

		RuleSet.QuestID = TEXT("Quest.Demo");
		RuleSet.MaxPreparationSlots = 3;
		RuleSet.AllowedPreparationTypes = {
			ECommissionPreparationType::Item,
			ECommissionPreparationType::Clue,
			ECommissionPreparationType::Evidence
		};
		RuleSet.DefaultOutcomeID = TEXT("Outcome.Default");
		RuleSet.Branches.Add(Branch(TEXT("Outcome.Default"), 0));
		FCommissionBranchRule Prepared = Branch(TEXT("Outcome.Prepared"), 100);
		Prepared.Conditions.RequiredPreparations = {
			Prep(ECommissionPreparationType::Item, TEXT("Item.Rope")),
			Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"))
		};
		Prepared.PreviewReactionText = FText::FromString(TEXT("The rope and seal make this workable."));
		RuleSet.Branches.Add(Prepared);

		RuleTable = NewObject<UDataTable>();
		RuleTable->RowStruct = FCommissionRuleSetRow::StaticStruct();
		RuleTable->AddRow(TEXT("Rule.Demo"), RuleSet);
		DialogueTable = NewObject<UDataTable>();
		DialogueTable->RowStruct = FDialogueNodeRow::StaticStruct();
		SceneTable = NewObject<UDataTable>();
		SceneTable->RowStruct = FNPCSceneRow::StaticStruct();

		QuestContent = NewObject<UQuestContentSubsystem>(GameInstance);
		QuestContent->SetTablesForTesting(QuestTable, DocumentTable, ClueTable);
		Clues = NewObject<UClueSubsystem>(GameInstance);
		Clues->SetClueTableForTesting(ClueTable);
		WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
		Commissions = NewObject<UCommissionSubsystem>(GameInstance);
		Commissions->SetDependenciesForTesting(
			QuestContent, RuleTable, DialogueTable, SceneTable, Clues, WorldState, Player);
		Dialogue = NewObject<UDialogueSubsystem>(GameInstance);
		Dialogue->SetDialogueTableForTesting(DialogueTable);
		Scenes = World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
		if (Scenes)
		{
			Scenes->SetNPCSceneTableForTesting(SceneTable);
			Scenes->SetDialogueSubsystemForTesting(Dialogue);
		}
		Director = NewObject<AStoryDirector>();
		Commissions->SetOutcomeDependenciesForTesting(Dialogue, Scenes, Director);

		if (NPC)
		{
			NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.Mara");
			NPC->NPCInfoComponent->NPCInfo.TrustLevel = ENPCTrustLevel::Friendly;
		}
		if (Player)
		{
			FDispatchItemInfo Rope;
			Rope.ItemID = TEXT("Item.Rope");
			Rope.ItemName = FText::FromString(TEXT("Rope"));
			Rope.Count = 1;
			Player->AddItem(Rope);
		}
	}

	void ReplaceRuleSet(const FCommissionRuleSetRow& NewRuleSet)
	{
		RuleSet = NewRuleSet;
		RuleTable->AddRow(TEXT("Rule.Demo"), RuleSet);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSubsystemDefinitionDraftTest,
	"Dispatch.Commission.Subsystem.DefinitionAndDraft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSubsystemDefinitionDraftTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSubsystemTests;
	FFixture Fixture;
	TestNotNull(TEXT("Commission subsystem created"), Fixture.Commissions);
	TestNotNull(TEXT("Test NPC created"), Fixture.NPC);
	if (!Fixture.Commissions || !Fixture.NPC)
	{
		return false;
	}

	FResolvedCommissionDefinition Definition;
	TestTrue(TEXT("Valid definition resolves"), Fixture.Commissions->ResolveCommissionDefinition(TEXT("Quest.Demo"), Definition));
	TestEqual(TEXT("Definition keeps commission ID"), Definition.CommissionID, FName(TEXT("Quest.Demo")));
	TestEqual(TEXT("Definition follows DispatchRuleID"), Definition.RuleSetID, FName(TEXT("Rule.Demo")));
	TestEqual(TEXT("Definition includes quest title"), Definition.QuestContent.Title.ToString(), FString(TEXT("Demo Commission")));
	TestFalse(TEXT("Unknown commission fails safely"), Fixture.Commissions->ResolveCommissionDefinition(TEXT("Quest.Missing"), Definition));
	TestFalse(TEXT("Resolution failure has diagnostic text"), Fixture.Commissions->GetLastErrorText().IsEmpty());

	TestTrue(TEXT("Pending commission accepts valid ID"), Fixture.Commissions->SetPendingDispatchCommission(TEXT("Quest.Demo")));
	TestTrue(TEXT("Available NPC can open pending commission"), Fixture.Commissions->CanOpenPendingCommissionForNPC(Fixture.NPC));
	TestTrue(TEXT("Draft begins"), Fixture.Commissions->BeginDraft(TEXT("Quest.Demo"), Fixture.NPC));
	TestEqual(TEXT("Draft has exactly three slots"), Fixture.Commissions->GetCurrentDraft().Preparations.Num(), 3);
	for (const FCommissionPreparationRef& Slot : Fixture.Commissions->GetCurrentDraft().Preparations)
	{
		TestTrue(TEXT("Draft slot starts empty"), Slot.ContentID.IsNone());
	}

	FCommissionEvaluation Evaluation;
	TestTrue(TEXT("Empty draft evaluates"), Fixture.Commissions->EvaluateCurrentDraft(Evaluation));
	TestEqual(TEXT("Empty draft selects default"), Evaluation.OutcomeID, FName(TEXT("Outcome.Default")));
	TestTrue(TEXT("Owned item fills a mixed slot"), Fixture.Commissions->SetPreparationSlot(0, Prep(ECommissionPreparationType::Item, TEXT("Item.Rope"))));
	TestFalse(TEXT("Uncollected evidence is rejected"), Fixture.Commissions->SetPreparationSlot(1, Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"))));
	TestTrue(TEXT("Evidence can be collected"), Fixture.Clues->CollectClue(TEXT("Evidence.Seal")));
	FDispatchItemInfo SecondRopeStack;
	SecondRopeStack.ItemID = TEXT("Item.Rope");
	SecondRopeStack.ItemName = FText::FromString(TEXT("Rope"));
	SecondRopeStack.Count = 2;
	Fixture.Player->InventoryItems.Add(SecondRopeStack);
	TArray<FCommissionPreparationViewData> AvailablePreparations;
	TestTrue(TEXT("Subsystem aggregates available preparations"), Fixture.Commissions->GetAvailablePreparations(AvailablePreparations));
	TestTrue(TEXT("Available preparations include inventory item"), AvailablePreparations.ContainsByPredicate(
		[](const FCommissionPreparationViewData& Entry)
		{
			return Entry.Preparation == Prep(ECommissionPreparationType::Item, TEXT("Item.Rope"));
		}));
	int32 RopeEntryCount = 0;
	for (const FCommissionPreparationViewData& Entry : AvailablePreparations)
	{
		RopeEntryCount += Entry.Preparation == Prep(ECommissionPreparationType::Item, TEXT("Item.Rope")) ? 1 : 0;
	}
	TestEqual(TEXT("Duplicate inventory stacks produce one preparation entry"), RopeEntryCount, 1);
	const FCommissionPreparationViewData* RopeView = AvailablePreparations.FindByPredicate(
		[](const FCommissionPreparationViewData& Entry)
		{
			return Entry.Preparation == Prep(ECommissionPreparationType::Item, TEXT("Item.Rope"));
		});
	TestEqual(TEXT("Preparation entry aggregates stack counts"), RopeView ? RopeView->AvailableCount : 0, 3);
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	TestTrue(TEXT("Fixture player collects a letter"), Fixture.Player->CollectLetter(Letter));
	AvailablePreparations.Reset();
	TestTrue(TEXT("Subsystem refreshes available preparations"),
		Fixture.Commissions->GetAvailablePreparations(AvailablePreparations));
	TestFalse(TEXT("Collected letters are excluded from commission materials"),
		AvailablePreparations.ContainsByPredicate(
			[](const FCommissionPreparationViewData& Entry)
			{
				return Entry.Preparation == Prep(ECommissionPreparationType::Item, TEXT("Letter.Day01.Merchant"));
			}));
	TestFalse(TEXT("A collected letter cannot fill a commission item slot"),
		Fixture.Commissions->SetPreparationSlot(
			2, Prep(ECommissionPreparationType::Item, TEXT("Letter.Day01.Merchant"))));
	TestTrue(TEXT("Available preparations include collected evidence"), AvailablePreparations.ContainsByPredicate(
		[](const FCommissionPreparationViewData& Entry)
		{
			return Entry.Preparation == Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"));
		}));
	TestTrue(TEXT("Collected evidence fills another mixed slot"), Fixture.Commissions->SetPreparationSlot(1, Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"))));
	TestFalse(TEXT("Duplicate preparation is rejected"), Fixture.Commissions->SetPreparationSlot(2, Prep(ECommissionPreparationType::Item, TEXT("Item.Rope"))));
	TestTrue(TEXT("Prepared draft evaluates"), Fixture.Commissions->EvaluateCurrentDraft(Evaluation));
	TestEqual(TEXT("Prepared draft selects specialized result"), Evaluation.OutcomeID, FName(TEXT("Outcome.Prepared")));
	TestEqual(TEXT("Preview reaction comes from specialized result"), Evaluation.PreviewReactionText.ToString(), FString(TEXT("The rope and seal make this workable.")));
	TestTrue(TEXT("Slot can be cleared"), Fixture.Commissions->ClearPreparationSlot(1));
	TestTrue(TEXT("Cleared draft returns to default"), Fixture.Commissions->EvaluateCurrentDraft(Evaluation));
	TestEqual(TEXT("Cleared draft selects default"), Evaluation.OutcomeID, FName(TEXT("Outcome.Default")));

	const int32 RopeBeforeCancel = Fixture.Player->GetItemCount(TEXT("Item.Rope"));
	Fixture.Commissions->CancelDraft();
	TestFalse(TEXT("Cancel clears current draft"), Fixture.Commissions->HasCurrentDraft());
	TestEqual(TEXT("Cancel does not consume inventory"), Fixture.Player->GetItemCount(TEXT("Item.Rope")), RopeBeforeCancel);
	TestTrue(TEXT("Cancel does not occupy NPC"), Fixture.NPC->NPCCommissionComponent->IsAvailable());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSubsystemDispatchTest,
	"Dispatch.Commission.Subsystem.DispatchAndLock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSubsystemDispatchTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSubsystemTests;
	FFixture Fixture;
	if (!Fixture.Commissions || !Fixture.NPC || !Fixture.Player)
	{
		return false;
	}

	Fixture.Clues->CollectClue(TEXT("Evidence.Seal"));
	TestTrue(TEXT("Draft begins"), Fixture.Commissions->BeginDraft(TEXT("Quest.Demo"), Fixture.NPC));
	TestTrue(TEXT("Item preparation selected"), Fixture.Commissions->SetPreparationSlot(0, Prep(ECommissionPreparationType::Item, TEXT("Item.Rope"))));
	TestTrue(TEXT("Evidence preparation selected"), Fixture.Commissions->SetPreparationSlot(1, Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"))));

	FCommissionInstance Instance;
	TestTrue(TEXT("Dispatch confirms"), Fixture.Commissions->ConfirmDispatch(Instance));
	TestTrue(TEXT("Dispatch creates instance GUID"), Instance.InstanceID.IsValid());
	TestEqual(TEXT("Dispatch stores active state"), Instance.State, ECommissionInstanceState::Active);
	TestEqual(TEXT("Dispatch locks specialized outcome"), Instance.ResolvedOutcomeID, FName(TEXT("Outcome.Prepared")));
	TestEqual(TEXT("Dispatch snapshots all three slots"), Instance.Preparations.Num(), 3);
	TestEqual(TEXT("Dispatch consumes selected item exactly once"), Fixture.Player->GetItemCount(TEXT("Item.Rope")), 0);
	TestEqual(TEXT("NPC stores the same instance"), Fixture.NPC->NPCCommissionComponent->ActiveCommissionInstanceID, Instance.InstanceID);
	TestFalse(TEXT("NPC cannot begin a second draft while occupied"), Fixture.Commissions->BeginDraft(TEXT("Quest.Demo"), Fixture.NPC));

	FCommissionInstance Stored;
	TestTrue(TEXT("Active instance is queryable"), Fixture.Commissions->FindCommissionInstance(Instance.InstanceID, Stored));
	TestEqual(TEXT("Stored outcome remains locked"), Stored.ResolvedOutcomeID, FName(TEXT("Outcome.Prepared")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSubsystemExternalValidationTest,
	"Dispatch.Commission.Subsystem.ExternalValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSubsystemExternalValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSubsystemTests;
	FFixture Fixture;
	FResolvedCommissionDefinition Definition;

	FCommissionRuleSetRow Invalid = Fixture.RuleSet;
	Invalid.Branches[0].Outcome.ReturnDialogueTreeID = TEXT("Dialogue.Missing");
	Fixture.ReplaceRuleSet(Invalid);
	TestFalse(TEXT("Missing configured dialogue fails definition"), Fixture.Commissions->ResolveCommissionDefinition(TEXT("Quest.Demo"), Definition));

	Invalid = Fixture.RuleSet;
	Invalid.Branches[0].Outcome.ReturnDialogueTreeID = NAME_None;
	Invalid.Branches[0].Outcome.FollowUpSceneID = TEXT("Scene.Missing");
	Fixture.ReplaceRuleSet(Invalid);
	TestFalse(TEXT("Missing configured scene fails definition"), Fixture.Commissions->ResolveCommissionDefinition(TEXT("Quest.Demo"), Definition));

	Invalid = Fixture.RuleSet;
	Invalid.Branches[0].Outcome.FollowUpSceneID = NAME_None;
	Invalid.Branches[0].Outcome.GrantedClueIDs.Add(TEXT("Clue.Missing"));
	Fixture.ReplaceRuleSet(Invalid);
	TestFalse(TEXT("Missing configured clue fails definition"), Fixture.Commissions->ResolveCommissionDefinition(TEXT("Quest.Demo"), Definition));
	TestFalse(TEXT("External validation failure is diagnosable"), Fixture.Commissions->GetLastErrorText().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSubsystemSettlementTest,
	"Dispatch.Commission.Subsystem.Settlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSubsystemSettlementTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSubsystemTests;
	FFixture Fixture;
	if (!Fixture.Commissions || !Fixture.NPC || !Fixture.Player || !Fixture.Dialogue || !Fixture.Scenes || !Fixture.Director)
	{
		return false;
	}

	FDialogueNodeRow ReturnNode;
	ReturnNode.NodeType = EDialogueNodeType::LineNode;
	ReturnNode.LineText = FText::FromString(TEXT("I made it back."));
	Fixture.DialogueTable->AddRow(TEXT("Dialogue.Commission.Return"), ReturnNode);
	FNPCSceneRow Scene;
	Scene.NPCID = TEXT("NPC.Mara");
	Scene.ArrivalMode = ENPCSceneArrivalMode::KeepPosition;
	Fixture.SceneTable->AddRow(TEXT("Scene.Commission.FollowUp"), Scene);

	FCommissionRuleSetRow SettlementRule = Fixture.RuleSet;
	FCommissionOutcome& Outcome = SettlementRule.Branches[1].Outcome;
	Outcome.ReturnDialogueTreeID = TEXT("Dialogue.Commission.Return");
	Outcome.FollowUpSceneID = TEXT("Scene.Commission.FollowUp");
	Outcome.GrantedItems.Add({TEXT("Item.Reward"), 2});
	Outcome.ConsumedItems.Add({TEXT("Item.Token"), 1});
	Outcome.GrantedClueIDs.Add(TEXT("Clue.Reward"));
	Outcome.NamedResults.Add({TEXT("Commission.Demo.Result"), TEXT("Outcome.Prepared")});
	const FGameplayTag SignalTag = FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.ItemCollected"));
	Outcome.StorySignalTags.AddTag(SignalTag);
	Outcome.bSetNPCBodyState = true;
	Outcome.ResultNPCBodyState = ENPCBodyState::Injured;
	Outcome.bSetNPCCommissionState = true;
	Outcome.ResultNPCCommissionState = ENPCCommissionState::Resting;
	Fixture.ReplaceRuleSet(SettlementRule);

	FDispatchItemInfo Token;
	Token.ItemID = TEXT("Item.Token");
	Token.Count = 2;
	Fixture.Player->AddItem(Token);
	Fixture.Clues->CollectClue(TEXT("Evidence.Seal"));
	TestTrue(TEXT("Settlement draft begins"), Fixture.Commissions->BeginDraft(TEXT("Quest.Demo"), Fixture.NPC));
	TestTrue(TEXT("Settlement item selected"), Fixture.Commissions->SetPreparationSlot(0, Prep(ECommissionPreparationType::Item, TEXT("Item.Rope"))));
	TestTrue(TEXT("Settlement evidence selected"), Fixture.Commissions->SetPreparationSlot(1, Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"))));
	FCommissionInstance Instance;
	TestTrue(TEXT("Settlement dispatch confirms"), Fixture.Commissions->ConfirmDispatch(Instance));

	FCommissionOutcome ResolvedOutcome;
	TestFalse(TEXT("Active instance cannot settle before ready"), Fixture.Commissions->ResolveCommission(Instance.InstanceID, ResolvedOutcome));
	TestEqual(TEXT("Rejected early settlement changes no result item"), Fixture.Player->GetItemCount(TEXT("Item.Reward")), 0);
	TestTrue(TEXT("Instance can be marked ready"), Fixture.Commissions->MarkCommissionReady(Instance.InstanceID));
	const uint64 SignalSerialBefore = Fixture.Director->GetSubmittedSignalSerial();
	TestTrue(TEXT("Ready instance settles"), Fixture.Commissions->ResolveCommission(Instance.InstanceID, ResolvedOutcome));
	TestEqual(TEXT("Settlement returns locked outcome"), ResolvedOutcome.OutcomeID, FName(TEXT("Outcome.Prepared")));
	TestEqual(TEXT("Outcome grants result items"), Fixture.Player->GetItemCount(TEXT("Item.Reward")), 2);
	TestEqual(TEXT("Outcome consumes result items"), Fixture.Player->GetItemCount(TEXT("Item.Token")), 1);
	TestTrue(TEXT("Outcome grants clue"), Fixture.Clues->HasClue(TEXT("Clue.Reward")));
	TestEqual(TEXT("Outcome writes named result"), Fixture.WorldState->GetNamedResult(TEXT("Commission.Demo.Result")), FName(TEXT("Outcome.Prepared")));
	TestEqual(TEXT("Outcome emits one story signal"), Fixture.Director->GetSubmittedSignalSerial(), SignalSerialBefore + 1);
	TestEqual(TEXT("Signal keeps commission source"), Fixture.Director->LastSubmittedSignal.SourceID, FName(TEXT("Quest.Demo")));
	TestEqual(TEXT("Signal keeps outcome context"), Fixture.Director->LastSubmittedSignal.ContextName, FName(TEXT("Outcome.Prepared")));
	TestEqual(TEXT("Outcome changes NPC body state"), Fixture.NPC->NPCInfoComponent->NPCInfo.BodyState, ENPCBodyState::Injured);
	TestEqual(TEXT("Outcome changes NPC commission state"), Fixture.NPC->NPCCommissionComponent->CommissionState, ENPCCommissionState::Resting);
	TestFalse(TEXT("Resolved NPC no longer has active commission"), Fixture.NPC->NPCCommissionComponent->bHasActiveCommission);
	TestEqual(TEXT("Return dialogue uses locked tree"), Fixture.Dialogue->GetActiveDialogueID(), FName(TEXT("Dialogue.Commission.Return")));
	TestEqual(TEXT("Return dialogue uses exact NPC"), Fixture.Dialogue->GetCurrentDialogueNPC(), Fixture.NPC);
	TestEqual(TEXT("Follow-up waits for return dialogue"), Fixture.Scenes->GetActiveSceneID(TEXT("NPC.Mara")), NAME_None);
	Fixture.Dialogue->EndDialogue();
	TestEqual(TEXT("Follow-up scene starts after dialogue"), Fixture.Scenes->GetActiveSceneID(TEXT("NPC.Mara")), FName(TEXT("Scene.Commission.FollowUp")));

	FCommissionInstance Stored;
	TestTrue(TEXT("Resolved instance remains queryable"), Fixture.Commissions->FindCommissionInstance(Instance.InstanceID, Stored));
	TestEqual(TEXT("Stored instance is resolved"), Stored.State, ECommissionInstanceState::Resolved);
	TestTrue(TEXT("Stored effects-applied guard is set"), Stored.bOutcomeEffectsApplied);
	TestFalse(TEXT("Repeated settlement is rejected idempotently"), Fixture.Commissions->ResolveCommission(Instance.InstanceID, ResolvedOutcome));
	TestEqual(TEXT("Repeated settlement does not duplicate reward"), Fixture.Player->GetItemCount(TEXT("Item.Reward")), 2);
	TestEqual(TEXT("Repeated settlement does not duplicate signal"), Fixture.Director->GetSubmittedSignalSerial(), SignalSerialBefore + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSubsystemSettlementFailureTest,
	"Dispatch.Commission.Subsystem.SettlementFailureSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSubsystemSettlementFailureTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSubsystemTests;
	{
		FFixture Fixture;
		if (!Fixture.Commissions || !Fixture.NPC || !Fixture.Player || !Fixture.Scenes)
		{
			return false;
		}
		FNPCSceneRow MissingAnchorScene;
		MissingAnchorScene.NPCID = TEXT("NPC.Mara");
		MissingAnchorScene.ArrivalMode = ENPCSceneArrivalMode::Teleport;
		MissingAnchorScene.AnchorID = TEXT("Anchor.Missing");
		Fixture.SceneTable->AddRow(TEXT("Scene.Commission.MissingAnchor"), MissingAnchorScene);
		FCommissionRuleSetRow Rule = Fixture.RuleSet;
		FCommissionOutcome& Outcome = Rule.Branches[0].Outcome;
		Outcome.GrantedItems.Add({TEXT("Item.Reward"), 1});
		Outcome.FollowUpSceneID = TEXT("Scene.Commission.MissingAnchor");
		Fixture.ReplaceRuleSet(Rule);
		TestTrue(TEXT("Failure-safety draft begins"), Fixture.Commissions->BeginDraft(TEXT("Quest.Demo"), Fixture.NPC));
		FCommissionInstance Instance;
		TestTrue(TEXT("Failure-safety dispatch confirms"), Fixture.Commissions->ConfirmDispatch(Instance));
		TestTrue(TEXT("Failure-safety instance is ready"), Fixture.Commissions->MarkCommissionReady(Instance.InstanceID));
		FCommissionOutcome ResolvedOutcome;
		TestTrue(TEXT("Presentation failure does not undo core settlement"), Fixture.Commissions->ResolveCommission(Instance.InstanceID, ResolvedOutcome));
		TestEqual(TEXT("Core reward is applied despite scene failure"), Fixture.Player->GetItemCount(TEXT("Item.Reward")), 1);
		TestFalse(TEXT("Presentation failure cannot replay settlement"), Fixture.Commissions->ResolveCommission(Instance.InstanceID, ResolvedOutcome));
		TestEqual(TEXT("Presentation failure still cannot duplicate reward"), Fixture.Player->GetItemCount(TEXT("Item.Reward")), 1);
	}

	{
		FFixture Fixture;
		FCommissionRuleSetRow Rule = Fixture.RuleSet;
		FCommissionOutcome& Outcome = Rule.Branches[0].Outcome;
		Outcome.ConsumedItems.Add({TEXT("Item.Missing"), 1});
		Outcome.GrantedItems.Add({TEXT("Item.Reward"), 1});
		Outcome.NamedResults.Add({TEXT("Commission.Atomic"), TEXT("Applied")});
		Fixture.ReplaceRuleSet(Rule);
		TestTrue(TEXT("Atomic-preflight draft begins"), Fixture.Commissions->BeginDraft(TEXT("Quest.Demo"), Fixture.NPC));
		FCommissionInstance Instance;
		TestTrue(TEXT("Atomic-preflight dispatch confirms"), Fixture.Commissions->ConfirmDispatch(Instance));
		TestTrue(TEXT("Atomic-preflight instance is ready"), Fixture.Commissions->MarkCommissionReady(Instance.InstanceID));
		FCommissionOutcome ResolvedOutcome;
		TestFalse(TEXT("Missing consumed item rejects the whole core settlement"), Fixture.Commissions->ResolveCommission(Instance.InstanceID, ResolvedOutcome));
		TestEqual(TEXT("Failed preflight grants no reward"), Fixture.Player->GetItemCount(TEXT("Item.Reward")), 0);
		TestEqual(TEXT("Failed preflight writes no named result"), Fixture.WorldState->GetNamedResult(TEXT("Commission.Atomic")), NAME_None);
		TestTrue(TEXT("Failed preflight leaves NPC commission active"), Fixture.NPC->NPCCommissionComponent->bHasActiveCommission);
		FCommissionInstance Stored;
		TestTrue(TEXT("Failed-preflight instance remains queryable"), Fixture.Commissions->FindCommissionInstance(Instance.InstanceID, Stored));
		TestEqual(TEXT("Failed-preflight instance remains ready for a corrected retry"), Stored.State, ECommissionInstanceState::ReadyToResolve);
		TestFalse(TEXT("Failed-preflight guard remains clear"), Stored.bOutcomeEffectsApplied);
	}
	return true;
}

#endif
