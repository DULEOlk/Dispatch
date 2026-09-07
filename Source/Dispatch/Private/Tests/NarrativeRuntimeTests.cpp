#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Misc/AutomationTest.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"

namespace Dispatch::NarrativeRuntimeTests
{
static UNarrativeRuntimeSubsystem* NewRuntime()
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	return NewObject<UNarrativeRuntimeSubsystem>(GameInstance);
}

static FStoryFactKey FactKey(const TCHAR* SubID)
{
	FStoryFactKey Key;
	Key.Type = EStoryFactType::StoryValue;
	Key.SourceAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Test/DA_RuntimeFacts.DA_RuntimeFacts")));
	Key.SubID = SubID;
	return Key;
}

static FNarrativeEffect SetIntegerEffect(const FStoryFactKey& Key, const int32 Value)
{
	FNarrativeEffect Effect;
	Effect.Key = Key;
	Effect.Value = FStoryFactValue::MakeInteger(Value);
	return Effect;
}

static FNarrativeEffect AddIntegerEffect(const FStoryFactKey& Key, const int32 Value)
{
	FNarrativeEffect Effect = SetIntegerEffect(Key, Value);
	Effect.EffectType = ENarrativeEffectType::AddIntegerFact;
	return Effect;
}

static FStoryFactRecord IntegerFact(const FStoryFactKey& Key, const int32 Value)
{
	FStoryFactRecord Fact;
	Fact.Key = Key;
	Fact.Value = FStoryFactValue::MakeInteger(Value);
	return Fact;
}

static FNarrativeTransitionDefinition IntegerTransition(
	const TCHAR* NextNodeID,
	const FStoryFactKey& Key,
	const int32 ExpectedValue)
{
	FNarrativeTransitionDefinition Transition;
	Transition.TransitionID = FName(*FString::Printf(TEXT("To_%s"), NextNodeID));
	Transition.NextNodeID = NextNodeID;
	FNarrativeConditionSet ConditionSet;
	FNarrativeCondition Condition;
	Condition.Key = Key;
	Condition.Comparison = ENarrativeComparison::IntegerEquals;
	Condition.ExpectedValue = FStoryFactValue::MakeInteger(ExpectedValue);
	ConditionSet.AllConditions.Add(Condition);
	Transition.ConditionAlternatives.Add(ConditionSet);
	return Transition;
}

static FNarrativeTransitionDefinition DefaultTransition(const TCHAR* NextNodeID)
{
	FNarrativeTransitionDefinition Transition;
	Transition.TransitionID = FName(*FString::Printf(TEXT("To_%s"), NextNodeID));
	Transition.NextNodeID = NextNodeID;
	Transition.bDefault = true;
	return Transition;
}

static FNarrativeNodeDefinition Node(const TCHAR* NodeID, const ENarrativeActionType ActionType)
{
	FNarrativeNodeDefinition Result;
	Result.NodeID = NodeID;
	Result.Action.Type = ActionType;
	if (ActionType == ENarrativeActionType::WaitForClue) Result.Action.ContentAsset = NewObject<UClueDefinition>();
	if (ActionType == ENarrativeActionType::StartDialogue) Result.Action.ContentAsset = NewObject<UDialogueDefinition>();
	return Result;
}

static FNarrativeEpisodeExitDefinition Exit(const TCHAR* ExitID, const bool bDefault = true)
{
	FNarrativeEpisodeExitDefinition Result;
	Result.ExitID = ExitID;
	Result.bDefault = bDefault;
	return Result;
}

static UStoryEpisodeDefinition* WaitingEpisode(const TCHAR* EpisodeID)
{
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
	Episode->EpisodeID = EpisodeID;
	Episode->DefaultEntryID = TEXT("DefaultWait");

	FNarrativeNodeDefinition DefaultWait = Node(TEXT("DefaultWait"), ENarrativeActionType::WaitForClue);
	DefaultWait.Transitions.Add(DefaultTransition(TEXT("Finish")));
	FNarrativeNodeDefinition NamedWait = Node(TEXT("NamedWait"), ENarrativeActionType::StartDialogue);
	NamedWait.Transitions.Add(DefaultTransition(TEXT("Finish")));
	FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
	Finish.Action.ContextID = TEXT("Done");

	Episode->NamedEntries.Add(TEXT("CampaignEntry"), NamedWait.NodeID);
	Episode->Nodes = { DefaultWait, NamedWait, Finish };
	Episode->Exits.Add(Exit(TEXT("Done")));
	return Episode;
}

static bool FindLatestValue(
	FAutomationTestBase& Test,
	const UNarrativeRuntimeSubsystem& Runtime,
	const FStoryFactKey& Key,
	FStoryFactValue& OutValue)
{
	FStoryFactRecord Record;
	const bool bFound = Runtime.GetFactLedger().TryGetLatestFact(Key, Record);
	Test.TestTrue(TEXT("The expected fact exists"), bFound);
	if (bFound)
	{
		OutValue = Record.Value;
	}
	return bFound;
}

static int32 CountCompletedFacts(const UNarrativeRuntimeSubsystem& Runtime, const FName NodeID)
{
	int32 Count = 0;
	for (const FStoryFactRecord& Record : Runtime.GetFactLedger().GetHistory())
	{
		if (Record.Key.Type == EStoryFactType::NodeCompleted
			&& Record.Key.SubID == NodeID)
		{
			++Count;
		}
	}
	return Count;
}

static int32 CountFactsOfType(const UNarrativeRuntimeSubsystem& Runtime, const EStoryFactType Type)
{
	int32 Count = 0;
	for (const FStoryFactRecord& Record : Runtime.GetFactLedger().GetHistory())
	{
		if (Record.Key.Type == Type)
		{
			++Count;
		}
	}
	return Count;
}

static void TestHistoryEquals(
	FAutomationTestBase& Test,
	const TArray<FStoryFactRecord>& Actual,
	const TArray<FStoryFactRecord>& Expected)
{
	Test.TestEqual(TEXT("Restored history has the exact saved size"), Actual.Num(), Expected.Num());
	for (int32 Index = 0; Index < Actual.Num() && Index < Expected.Num(); ++Index)
	{
		const FString Prefix = FString::Printf(TEXT("Restored history record %d"), Index);
		Test.TestEqual(*(Prefix + TEXT(" key")), Actual[Index].Key, Expected[Index].Key);
		Test.TestEqual(*(Prefix + TEXT(" value")), Actual[Index].Value, Expected[Index].Value);
		Test.TestEqual(*(Prefix + TEXT(" day")), Actual[Index].DayNumber, Expected[Index].DayNumber);
		Test.TestEqual(*(Prefix + TEXT(" episode")), Actual[Index].SourceEpisodeID, Expected[Index].SourceEpisodeID);
		Test.TestEqual(*(Prefix + TEXT(" node")), Actual[Index].SourceNodeID, Expected[Index].SourceNodeID);
		Test.TestEqual(*(Prefix + TEXT(" sequence")), Actual[Index].Sequence, Expected[Index].Sequence);
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeSynchronousRuntimeTest,
	"Dispatch.Narrative.Runtime.Synchronous",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeSynchronousRuntimeTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuntimeTests;

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = WaitingEpisode(TEXT("CampaignEpisode"));
		UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
		Campaign->CampaignID = TEXT("Campaign");
		Campaign->StartingEpisode = Episode;
		Campaign->StartingEntryID = TEXT("CampaignEntry");
		Campaign->Episodes.Add(Episode);

		FText Error;
		TestTrue(TEXT("A valid campaign starts"), Runtime->StartCampaign(Campaign, Error));
		TestEqual(TEXT("The campaign starting entry selects its named node"), Runtime->GetActiveNodeID(), FName(TEXT("NamedWait")));
		TestEqual(TEXT("An external action waits for completion"), Runtime->GetRunState(), ENarrativeNodeRunState::WaitingForAction);
		TestEqual(TEXT("The started campaign remains active"), Runtime->GetActiveCampaign(), Campaign);

		UStoryCampaignDefinition* InvalidCampaign = NewObject<UStoryCampaignDefinition>();
		InvalidCampaign->CampaignID = TEXT("InvalidCampaign");
		TestFalse(TEXT("An invalid campaign is rejected"), Runtime->StartCampaign(InvalidCampaign, Error));
		TestEqual(TEXT("Campaign validation failure preserves the active campaign"), Runtime->GetActiveCampaign(), Campaign);
		TestEqual(TEXT("Campaign validation failure preserves the active node"), Runtime->GetActiveNodeID(), FName(TEXT("NamedWait")));
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* NextEpisode = WaitingEpisode(TEXT("NextEpisode"));
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("SynchronousEpisode");
		Episode->DayNumber = 4;
		Episode->DefaultEntryID = TEXT("Start");
		const FStoryFactKey CounterKey = FactKey(TEXT("Counter"));
		const FStoryFactKey ExitKey = FactKey(TEXT("ExitApplied"));

		FNarrativeNodeDefinition Start = Node(TEXT("Start"), ENarrativeActionType::None);
		Start.EntryEffects.Add(SetIntegerEffect(CounterKey, 1));
		Start.CompletionEffects.Add(AddIntegerEffect(CounterKey, 2));
		Start.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Episode->Nodes = { Start, Finish };

		FNarrativeEpisodeExitDefinition ConditionalExit = Exit(TEXT("Conditional"), false);
		FNarrativeConditionSet ConditionSet;
		FNarrativeCondition Condition;
		Condition.Key = CounterKey;
		Condition.Comparison = ENarrativeComparison::IntegerEquals;
		Condition.ExpectedValue = FStoryFactValue::MakeInteger(3);
		ConditionSet.AllConditions.Add(Condition);
		ConditionalExit.ConditionAlternatives.Add(ConditionSet);
		ConditionalExit.Priority = 10;
		ConditionalExit.Effects.Add(SetIntegerEffect(ExitKey, 1));
		ConditionalExit.NextEpisode = NextEpisode;
		ConditionalExit.NextEntryID = TEXT("CampaignEntry");
		Episode->Exits = { ConditionalExit, Exit(TEXT("Fallback")) };

		FText Error;
		TestTrue(TEXT("A synchronous episode completes during start"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("The runtime reports episode completion"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
		TestEqual(TEXT("The completion node remains the active node"), Runtime->GetActiveNodeID(), FName(TEXT("Finish")));
		TestEqual(TEXT("The runtime does not auto-start the next episode"), Runtime->GetActiveEpisode(), Episode);

		FStoryFactValue Value;
		if (FindLatestValue(*this, *Runtime, CounterKey, Value))
		{
			TestEqual(TEXT("Entry effects run before completion effects"), Value, FStoryFactValue::MakeInteger(3));
		}
		if (FindLatestValue(*this, *Runtime, ExitKey, Value))
		{
			TestEqual(TEXT("The selected exit applies its effects"), Value, FStoryFactValue::MakeInteger(1));
		}
		TestEqual(TEXT("The start node writes one completion fact"), CountCompletedFacts(*Runtime, TEXT("Start")), 1);
		TestEqual(TEXT("The completion node writes one completion fact"), CountCompletedFacts(*Runtime, TEXT("Finish")), 1);

		const FNarrativeEpisodeResult& Result = Runtime->GetLastEpisodeResult();
		TestTrue(TEXT("The episode result reports success"), Result.bSucceeded);
		TestEqual(TEXT("The episode result identifies the completed episode"), Result.CompletedEpisodeID, Episode->EpisodeID);
		TestEqual(TEXT("A matching conditional exit is reported"), Result.ExitID, FName(TEXT("Conditional")));
		TestEqual(TEXT("The episode result reports the next episode"), Result.NextEpisode.Get(), NextEpisode);
		TestEqual(TEXT("The episode result reports the next named entry"), Result.NextEntryID, FName(TEXT("CampaignEntry")));
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("RunOnceEpisode");
		Episode->DefaultEntryID = TEXT("Once");
		const FStoryFactKey CounterKey = FactKey(TEXT("RunOnceCounter"));
		FNarrativeNodeDefinition Once = Node(TEXT("Once"), ENarrativeActionType::None);
		Once.bRunOnce = true;
		Once.EntryEffects.Add(AddIntegerEffect(CounterKey, 1));
		Once.CompletionEffects.Add(AddIntegerEffect(CounterKey, 1));
		Once.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { Once, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));

		FText Error;
		TestTrue(TEXT("The first run-once traversal completes"), Runtime->StartEpisode(Episode, NAME_None, Error));
		const int32 FirstHistoryCount = Runtime->GetFactLedger().GetHistory().Num();
		TestTrue(TEXT("The second run-once traversal completes"), Runtime->StartEpisode(Episode, NAME_None, Error));
		FStoryFactValue Value;
		if (FindLatestValue(*this, *Runtime, CounterKey, Value))
		{
			TestEqual(TEXT("A completed run-once node does not repeat effects"), Value, FStoryFactValue::MakeInteger(2));
		}
		TestEqual(TEXT("A completed run-once node adds only the new episode-exit event"), Runtime->GetFactLedger().GetHistory().Num(), FirstHistoryCount + 1);
		TestEqual(TEXT("A run-once node has exactly one completion fact"), CountCompletedFacts(*Runtime, TEXT("Once")), 1);
		TestEqual(TEXT("The non-run-once episode completion records both traversals"), CountFactsOfType(*Runtime, EStoryFactType::EpisodeExit), 2);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* FirstNextEpisode = WaitingEpisode(TEXT("AfterRunOnceCompletionA"));
		UStoryEpisodeDefinition* CurrentNextEpisode = WaitingEpisode(TEXT("AfterRunOnceCompletionB"));
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("RunOnceCompletionEpisode");
		Episode->DefaultEntryID = TEXT("FinishOnce");
		const FStoryFactKey CounterKey = FactKey(TEXT("RunOnceCompletionCounter"));
		const FStoryFactKey ExitGateKey = FactKey(TEXT("RunOnceCompletionExitGate"));
		FNarrativeNodeDefinition FinishOnce = Node(TEXT("FinishOnce"), ENarrativeActionType::CompleteEpisode);
		FinishOnce.bRunOnce = true;
		FinishOnce.EntryEffects.Add(AddIntegerEffect(CounterKey, 1));
		FinishOnce.EntryEffects.Add(SetIntegerEffect(ExitGateKey, 1));
		FinishOnce.CompletionEffects.Add(AddIntegerEffect(CounterKey, 1));
		Episode->Nodes.Add(FinishOnce);
		FNarrativeEpisodeExitDefinition FirstExit = Exit(TEXT("FirstExit"), false);
		FNarrativeConditionSet FirstExitConditions;
		FNarrativeCondition FirstExitCondition;
		FirstExitCondition.Key = ExitGateKey;
		FirstExitCondition.Comparison = ENarrativeComparison::IntegerEquals;
		FirstExitCondition.ExpectedValue = FStoryFactValue::MakeInteger(1);
		FirstExitConditions.AllConditions.Add(FirstExitCondition);
		FirstExit.ConditionAlternatives.Add(FirstExitConditions);
		FirstExit.Priority = 10;
		FirstExit.Effects.Add(AddIntegerEffect(CounterKey, 1));
		FirstExit.NextEpisode = FirstNextEpisode;
		FirstExit.NextEntryID = TEXT("CampaignEntry");
		FNarrativeEpisodeExitDefinition CurrentExit = Exit(TEXT("CurrentExit"));
		CurrentExit.NextEpisode = CurrentNextEpisode;
		CurrentExit.NextEntryID = TEXT("CampaignEntry");
		Episode->Exits = { FirstExit, CurrentExit };

		UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
		Campaign->CampaignID = TEXT("RunOnceCompletionCampaign");
		Campaign->StartingEpisode = Episode;
		Campaign->Episodes = { Episode, FirstNextEpisode, CurrentNextEpisode };

		FText Error;
		TestTrue(TEXT("A run-once completion node completes the first traversal"), Runtime->StartCampaign(Campaign, Error));
		TestEqual(TEXT("The first run-once completion writes exactly one durable exit"), CountFactsOfType(*Runtime, EStoryFactType::EpisodeExit), 1);
		TestEqual(TEXT("The first completion selects its conditional exit"), Runtime->GetLastEpisodeResult().ExitID, FName(TEXT("FirstExit")));
		FStoryFactRecord ChangedGate = IntegerFact(ExitGateKey, 0);
		TestTrue(TEXT("A later ordinary fact can change current exit selection"), Runtime->RecordExternalFact(ChangedGate));
		const FNarrativeEpisodeExitDefinition* ExitSelectedNow = Episode->SelectExit(NAME_None, Runtime->GetFactLedger());
		TestNotNull(TEXT("The mutated facts still select an authored exit"), ExitSelectedNow);
		if (ExitSelectedNow != nullptr)
		{
			TestEqual(TEXT("Current facts would now select the other exit"), ExitSelectedNow->ExitID, FName(TEXT("CurrentExit")));
		}
		const int32 HistoryBeforeReentry = Runtime->GetFactLedger().GetHistory().Num();
		TestTrue(TEXT("A completed run-once completion node rebuilds its result"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("Run-once completion re-entry remains episode-completed"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
		TestEqual(TEXT("Run-once completion re-entry adds no fact history"), Runtime->GetFactLedger().GetHistory().Num(), HistoryBeforeReentry);
		TestEqual(TEXT("Run-once completion re-entry does not rewrite its durable exit"), CountFactsOfType(*Runtime, EStoryFactType::EpisodeExit), 1);
		FStoryFactValue Value;
		if (FindLatestValue(*this, *Runtime, CounterKey, Value))
		{
			TestEqual(TEXT("Run-once completion re-entry repeats no node or exit effects"), Value, FStoryFactValue::MakeInteger(3));
		}
		const FNarrativeEpisodeResult& Result = Runtime->GetLastEpisodeResult();
		TestTrue(TEXT("The rebuilt run-once completion result succeeds"), Result.bSucceeded);
		TestEqual(TEXT("The rebuilt result reports the completed episode"), Result.CompletedEpisodeID, FName(TEXT("RunOnceCompletionEpisode")));
		TestEqual(TEXT("The rebuilt result preserves the durable selected exit"), Result.ExitID, FName(TEXT("FirstExit")));
		TestEqual(TEXT("The rebuilt result preserves the durable next episode"), Result.NextEpisode.Get(), FirstNextEpisode);
		TestEqual(TEXT("The rebuilt result reports the next entry"), Result.NextEntryID, FName(TEXT("CampaignEntry")));

		const TArray<FStoryFactRecord> SavedHistory = Runtime->GetFactLedger().GetHistory();
		UNarrativeRuntimeSubsystem* FreshRuntime = NewRuntime();
		TestTrue(
			TEXT("A fresh runtime restores the same durable run-once outcome"),
			FreshRuntime->RestoreCompletedEpisodeFromHistory(Campaign, SavedHistory, Error));
		TestEqual(TEXT("Fresh restore preserves the original exit"), FreshRuntime->GetLastEpisodeResult().ExitID, FName(TEXT("FirstExit")));
		TestEqual(TEXT("Fresh restore preserves the original target"), FreshRuntime->GetLastEpisodeResult().NextEpisode.Get(), FirstNextEpisode);
		TestHistoryEquals(*this, FreshRuntime->GetFactLedger().GetHistory(), SavedHistory);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("InvalidEntryEpisode");
		Episode->DefaultEntryID = TEXT("StartNode");
		Episode->Nodes.Add(Node(TEXT("StartNode"), ENarrativeActionType::WaitForClue));
		FText Error;
		TestFalse(TEXT("A node ID is not accepted as a named-entry key"), Runtime->StartEpisode(Episode, TEXT("StartNode"), Error));
		TestEqual(TEXT("An invalid named entry fails the runtime"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestTrue(TEXT("An invalid named entry reports an error"), !Error.IsEmpty());
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("PreviouslyCompletedEpisode");
		Episode->DefaultEntryID = TEXT("Finish");
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes.Add(Finish);
		Episode->Exits.Add(Exit(TEXT("Done")));
		UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
		Campaign->CampaignID = TEXT("PreservedCampaign");
		Campaign->StartingEpisode = Episode;
		Campaign->Episodes.Add(Episode);

		FText Error;
		TestTrue(TEXT("The prior campaign episode completes"), Runtime->StartCampaign(Campaign, Error));
		TestTrue(TEXT("The prior episode produced a successful result"), Runtime->GetLastEpisodeResult().bSucceeded);
		const int32 PreservedHistoryCount = Runtime->GetFactLedger().GetHistory().Num();
		TestFalse(TEXT("A later invalid episode entry is rejected"), Runtime->StartEpisode(Episode, TEXT("MissingEntry"), Error));
		TestEqual(TEXT("A rejected episode start preserves the active campaign"), Runtime->GetActiveCampaign(), Campaign);
		TestNull(TEXT("A rejected episode start clears the active episode"), Runtime->GetActiveEpisode());
		TestEqual(TEXT("A rejected episode start clears the active node"), Runtime->GetActiveNodeID(), NAME_None);
		TestFalse(TEXT("A rejected episode start clears prior result success"), Runtime->GetLastEpisodeResult().bSucceeded);
		TestEqual(TEXT("A rejected episode start clears the prior result episode"), Runtime->GetLastEpisodeResult().CompletedEpisodeID, NAME_None);
		TestEqual(TEXT("A rejected episode start clears the prior result exit"), Runtime->GetLastEpisodeResult().ExitID, NAME_None);
		TestNull(TEXT("A rejected episode start clears the prior result next episode"), Runtime->GetLastEpisodeResult().NextEpisode.Get());
		TestEqual(TEXT("A rejected episode start clears the prior result next entry"), Runtime->GetLastEpisodeResult().NextEntryID, NAME_None);
		TestEqual(TEXT("A rejected episode start preserves fact history"), Runtime->GetFactLedger().GetHistory().Num(), PreservedHistoryCount);
		TestEqual(TEXT("A rejected episode start enters failed state"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestTrue(TEXT("A rejected episode start reports an error"), !Error.IsEmpty());
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("StepCapThenWaitEpisode");
		Episode->DefaultEntryID = TEXT("Node_001");
		for (int32 Index = 1; Index <= 128; ++Index)
		{
			const FName NodeID(*FString::Printf(TEXT("Node_%03d"), Index));
			FNarrativeNodeDefinition Step = Node(*NodeID.ToString(), ENarrativeActionType::None);
			Step.Transitions.Add(DefaultTransition(
				Index < 128 ? *FString::Printf(TEXT("Node_%03d"), Index + 1) : TEXT("ExternalWait")));
			Episode->Nodes.Add(Step);
		}
		FNarrativeNodeDefinition ExternalWait = Node(TEXT("ExternalWait"), ENarrativeActionType::WaitForClue);
		ExternalWait.Transitions.Add(DefaultTransition(TEXT("Continuation_001")));
		Episode->Nodes.Add(ExternalWait);
		for (int32 Index = 1; Index <= 127; ++Index)
		{
			const FName NodeID(*FString::Printf(TEXT("Continuation_%03d"), Index));
			FNarrativeNodeDefinition Step = Node(*NodeID.ToString(), ENarrativeActionType::None);
			Step.Transitions.Add(DefaultTransition(
				Index < 127 ? *FString::Printf(TEXT("Continuation_%03d"), Index + 1) : TEXT("Finish")));
			Episode->Nodes.Add(Step);
		}
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes.Add(Finish);
		Episode->Exits.Add(Exit(TEXT("Done")));

		FNarrativeActionRequest WaitRequest;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[&WaitRequest](const FNarrativeActionRequest& Request)
			{
				WaitRequest = Request;
			});
		FText Error;
		TestTrue(TEXT("An external action can follow exactly 128 synchronous nodes"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("The action after 128 synchronous nodes waits externally"), Runtime->GetRunState(), ENarrativeNodeRunState::WaitingForAction);
		TestEqual(TEXT("The external action after the cap becomes active"), Runtime->GetActiveNodeID(), FName(TEXT("ExternalWait")));
		TestEqual(TEXT("Exactly 128 synchronous nodes completed before waiting"), Runtime->GetFactLedger().GetHistory().Num(), 128);
		TestTrue(TEXT("Reaching a fresh external action at the cap reports no error"), Error.IsEmpty());
		FNarrativeActionResult YieldedResult;
		YieldedResult.RequestID = WaitRequest.RequestID;
		YieldedResult.bSucceeded = true;
		TestTrue(TEXT("A later callback after a genuine yield receives a fresh traversal budget"), Runtime->CompleteAction(YieldedResult, Error));
		TestEqual(TEXT("The fresh post-yield budget permits another 128 immediate entries"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("InvalidAuthoredEffectEpisode");
		Episode->DefaultEntryID = TEXT("Start");
		FNarrativeNodeDefinition Start = Node(TEXT("Start"), ENarrativeActionType::None);
		Start.EntryEffects.Add(FNarrativeEffect());
		Start.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { Start, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));

		FText Error;
		TestFalse(TEXT("Runtime rejects an unconfigured SetFact effect"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("An invalid authored effect fails the runtime"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestEqual(TEXT("An invalid authored effect mutates no fact history"), Runtime->GetFactLedger().GetHistory().Num(), 0);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("NoTransitionEpisode");
		Episode->DefaultEntryID = TEXT("DeadEnd");
		Episode->Nodes.Add(Node(TEXT("DeadEnd"), ENarrativeActionType::None));
		FText Error;
		TestFalse(TEXT("A synchronous dead end fails to start"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("A synchronous dead end puts the runtime in failed state"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestTrue(TEXT("A synchronous dead end reports an explicit error"), !Error.IsEmpty());
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("StepCapEpisode");
		Episode->DefaultEntryID = TEXT("Node_001");
		const FStoryFactKey RejectedEntryEffectKey = FactKey(TEXT("RejectedNode129EntryEffect"));
		for (int32 Index = 1; Index <= 129; ++Index)
		{
			const FName NodeID(*FString::Printf(TEXT("Node_%03d"), Index));
			FNarrativeNodeDefinition Step = Node(*NodeID.ToString(), ENarrativeActionType::None);
			if (Index < 129)
			{
				Step.Transitions.Add(DefaultTransition(*FString::Printf(TEXT("Node_%03d"), Index + 1)));
			}
			else
			{
				Step.EntryEffects.Add(SetIntegerEffect(RejectedEntryEffectKey, 129));
			}
			Episode->Nodes.Add(Step);
		}

		FText Error;
		TestFalse(TEXT("A synchronous chain longer than 128 steps is aborted"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("The synchronous step cap puts the runtime in failed state"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestTrue(TEXT("The synchronous step cap reports an explicit error"), !Error.IsEmpty());
		TestEqual(TEXT("Exactly 128 synchronous nodes complete before the cap"), Runtime->GetFactLedger().GetHistory().Num(), 128);
		TestEqual(TEXT("The 129th node does not complete"), CountCompletedFacts(*Runtime, TEXT("Node_129")), 0);
		TestFalse(TEXT("The rejected 129th node does not apply entry effects"), Runtime->GetFactLedger().HasFact(RejectedEntryEffectKey));
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("GuardFailureBudgetEpisode");
		Episode->DefaultEntryID = TEXT("Guard_001");
		const FStoryFactKey MissingGuardKey = FactKey(TEXT("MissingGuard"));
		for (int32 Index = 1; Index <= 129; ++Index)
		{
			const FName NodeID(*FString::Printf(TEXT("Guard_%03d"), Index));
			FNarrativeNodeDefinition GuardedAction = Node(*NodeID.ToString(), ENarrativeActionType::StartDialogue);
			FNarrativeCondition Guard;
			Guard.Key = MissingGuardKey;
			Guard.Comparison = ENarrativeComparison::Exists;
			FNarrativeConditionSet GuardSet;
			GuardSet.AllConditions.Add(Guard);
			GuardedAction.EntryConditionAlternatives.Add(GuardSet);
			if (Index < 129)
			{
				GuardedAction.FailureNodeID = FName(*FString::Printf(TEXT("Guard_%03d"), Index + 1));
			}
			Episode->Nodes.Add(GuardedAction);
		}

		FText Error;
		TestFalse(TEXT("False async guards cannot traverse beyond the immediate-entry budget"), Runtime->StartEpisode(Episode, NAME_None, Error));
		if (!TestTrue(
			TEXT("False async guard routing reports the traversal limit"),
			Error.ToString().Contains(TEXT("exceeded the 128-step"))))
		{
			return false;
		}
		TestEqual(TEXT("False async guard overrun fails safely"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);

		UNarrativeRuntimeSubsystem* LoopRuntime = NewRuntime();
		UStoryEpisodeDefinition* LoopEpisode = NewObject<UStoryEpisodeDefinition>();
		LoopEpisode->EpisodeID = TEXT("GuardFailureSelfLoopEpisode");
		LoopEpisode->DefaultEntryID = TEXT("GuardLoop");
		FNarrativeNodeDefinition GuardLoop = Node(TEXT("GuardLoop"), ENarrativeActionType::StartDialogue);
		FNarrativeCondition LoopGuard;
		LoopGuard.Key = MissingGuardKey;
		LoopGuard.Comparison = ENarrativeComparison::Exists;
		FNarrativeConditionSet LoopGuardSet;
		LoopGuardSet.AllConditions.Add(LoopGuard);
		GuardLoop.EntryConditionAlternatives.Add(LoopGuardSet);
		GuardLoop.FailureNodeID = GuardLoop.NodeID;
		LoopEpisode->Nodes.Add(GuardLoop);
		Error = FText::GetEmpty();
		TestFalse(TEXT("A false StartDialogue guard self-loop fails without unbounded recursion"), LoopRuntime->StartEpisode(LoopEpisode, NAME_None, Error));
		TestEqual(TEXT("The guarded self-loop enters failed state"), LoopRuntime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestTrue(TEXT("The guarded self-loop reports the traversal limit"), Error.ToString().Contains(TEXT("exceeded the 128-step")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeCompletedEpisodeRestoreTest,
	"Dispatch.Narrative.Runtime.RestoreCompletedEpisode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeCompletedEpisodeRestoreTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuntimeTests;

	UStoryEpisodeDefinition* NextEpisode = WaitingEpisode(TEXT("RestoredNextEpisode"));
	NextEpisode->DayNumber = 5;
	UStoryEpisodeDefinition* CompletedEpisode = NewObject<UStoryEpisodeDefinition>();
	CompletedEpisode->EpisodeID = TEXT("RestoredCompletedEpisode");
	CompletedEpisode->DayNumber = 4;
	CompletedEpisode->DefaultEntryID = TEXT("Finish");
	FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
	Finish.Action.ContextID = TEXT("Continue");
	Finish.bRunOnce = true;
	CompletedEpisode->Nodes.Add(Finish);
	FNarrativeEpisodeExitDefinition ContinueExit = Exit(TEXT("Continue"));
	ContinueExit.NextEpisode = NextEpisode;
	ContinueExit.NextEntryID = TEXT("CampaignEntry");
	CompletedEpisode->Exits.Add(ContinueExit);

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->CampaignID = TEXT("RestoredCampaign");
	Campaign->StartingEpisode = CompletedEpisode;
	Campaign->Episodes = { CompletedEpisode, NextEpisode };

	UNarrativeRuntimeSubsystem* SourceRuntime = NewRuntime();
	FText Error;
	TestTrue(TEXT("The source campaign completes before saving history"), SourceRuntime->StartCampaign(Campaign, Error));
	const TArray<FStoryFactRecord> SavedHistory = SourceRuntime->GetFactLedger().GetHistory();
	TestEqual(TEXT("Completion records the node and one durable exit"), SavedHistory.Num(), 2);
	if (SavedHistory.Num() == 2)
	{
		const FStoryFactRecord& ExitRecord = SavedHistory[1];
		TestEqual(TEXT("The durable outcome is an EpisodeExit fact"), ExitRecord.Key.Type, EStoryFactType::EpisodeExit);
		TestEqual(TEXT("The durable outcome source is the completed episode"), ExitRecord.Key.SourceAsset.Get(), static_cast<UObject*>(CompletedEpisode));
		TestEqual(TEXT("The durable outcome subject is the selected next episode"), ExitRecord.Key.SubjectAsset.Get(), static_cast<UObject*>(NextEpisode));
		TestEqual(TEXT("The durable outcome identifies the selected exit"), ExitRecord.Key.SubID, FName(TEXT("Continue")));
		TestEqual(TEXT("The durable outcome stores the selected next entry"), ExitRecord.Value, FStoryFactValue::MakeName(TEXT("CampaignEntry")));
		TestEqual(TEXT("The durable outcome records its day"), ExitRecord.DayNumber, 4);
		TestEqual(TEXT("The durable outcome records its episode ID"), ExitRecord.SourceEpisodeID, FName(TEXT("RestoredCompletedEpisode")));
		TestEqual(TEXT("The durable outcome records its completion node"), ExitRecord.SourceNodeID, FName(TEXT("Finish")));
		TestEqual(TEXT("The durable outcome follows exit effects and node completion"), ExitRecord.Sequence, static_cast<int64>(2));
	}

	UNarrativeRuntimeSubsystem* RestoredRuntime = NewRuntime();
	TestTrue(
		TEXT("A fresh runtime restores a completed episode from saved history"),
		RestoredRuntime->RestoreCompletedEpisodeFromHistory(Campaign, SavedHistory, Error));
	TestTrue(TEXT("A successful completed-episode restore clears its error"), Error.IsEmpty());
	TestEqual(TEXT("Restore activates the supplied campaign"), RestoredRuntime->GetActiveCampaign(), Campaign);
	TestEqual(TEXT("Restore activates the completed episode"), RestoredRuntime->GetActiveEpisode(), CompletedEpisode);
	TestEqual(TEXT("Restore activates the completion source node"), RestoredRuntime->GetActiveNodeID(), FName(TEXT("Finish")));
	TestEqual(TEXT("Restore enters episode-completed state"), RestoredRuntime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	const FNarrativeEpisodeResult& RestoredResult = RestoredRuntime->GetLastEpisodeResult();
	TestTrue(TEXT("The restored result succeeds"), RestoredResult.bSucceeded);
	TestEqual(TEXT("The restored result names the completed episode"), RestoredResult.CompletedEpisodeID, FName(TEXT("RestoredCompletedEpisode")));
	TestEqual(TEXT("The restored result names the selected exit"), RestoredResult.ExitID, FName(TEXT("Continue")));
	TestEqual(TEXT("The restored result resolves the direct next-episode reference"), RestoredResult.NextEpisode.Get(), NextEpisode);
	TestEqual(TEXT("The restored result names the selected next entry"), RestoredResult.NextEntryID, FName(TEXT("CampaignEntry")));
	TestHistoryEquals(*this, RestoredRuntime->GetFactLedger().GetHistory(), SavedHistory);

	TArray<FStoryFactRecord> MismatchedHistory = SavedHistory;
	if (!MismatchedHistory.IsEmpty())
	{
		MismatchedHistory.Last().Value = FStoryFactValue::MakeName(TEXT("MissingEntry"));
	}
	TestFalse(
		TEXT("Restore rejects a durable exit whose saved next entry no longer matches the campaign"),
		RestoredRuntime->RestoreCompletedEpisodeFromHistory(Campaign, MismatchedHistory, Error));
	TestTrue(TEXT("A mismatched durable exit reports the exit and target problem"), Error.ToString().Contains(TEXT("Continue")));
	TestEqual(TEXT("A rejected restore preserves the active campaign"), RestoredRuntime->GetActiveCampaign(), Campaign);
	TestEqual(TEXT("A rejected restore preserves the active episode"), RestoredRuntime->GetActiveEpisode(), CompletedEpisode);
	TestEqual(TEXT("A rejected restore preserves the active node"), RestoredRuntime->GetActiveNodeID(), FName(TEXT("Finish")));
	TestEqual(TEXT("A rejected restore preserves completed state"), RestoredRuntime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	TestEqual(TEXT("A rejected restore preserves the prior selected exit"), RestoredRuntime->GetLastEpisodeResult().ExitID, FName(TEXT("Continue")));
	TestHistoryEquals(*this, RestoredRuntime->GetFactLedger().GetHistory(), SavedHistory);

	UStoryEpisodeDefinition* Waiting = WaitingEpisode(TEXT("WaitingBeforeRestore"));
	Waiting->DayNumber = 6;
	UStoryCampaignDefinition* WaitingCampaign = NewObject<UStoryCampaignDefinition>();
	WaitingCampaign->CampaignID = TEXT("WaitingCampaign");
	WaitingCampaign->StartingEpisode = Waiting;
	WaitingCampaign->Episodes.Add(Waiting);
	UNarrativeRuntimeSubsystem* PreviouslyWaitingRuntime = NewRuntime();
	FNarrativeActionRequest StaleRequest;
	PreviouslyWaitingRuntime->OnNarrativeActionRequestedNative().AddLambda(
		[&StaleRequest](const FNarrativeActionRequest& Request)
		{
			StaleRequest = Request;
		});
	TestTrue(TEXT("A separate runtime waits on an action before restore"), PreviouslyWaitingRuntime->StartCampaign(WaitingCampaign, Error));
	TestTrue(TEXT("The pre-restore request is valid"), StaleRequest.RequestID.IsValid());
	TestTrue(
		TEXT("Restore replaces transient waiting state with the completed outcome"),
		PreviouslyWaitingRuntime->RestoreCompletedEpisodeFromHistory(Campaign, SavedHistory, Error));
	FNarrativeActionResult StaleResult;
	StaleResult.RequestID = StaleRequest.RequestID;
	StaleResult.bSucceeded = true;
	TestFalse(TEXT("Restore clears the pre-restore active request"), PreviouslyWaitingRuntime->CompleteAction(StaleResult, Error));
	TestEqual(TEXT("A stale pre-restore callback preserves completed state"), PreviouslyWaitingRuntime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	TestHistoryEquals(*this, PreviouslyWaitingRuntime->GetFactLedger().GetHistory(), SavedHistory);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeEpisodeExitChronologyTest,
	"Dispatch.Narrative.Runtime.EpisodeExitChronology",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeEpisodeExitChronologyTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuntimeTests;

	UStoryEpisodeDefinition* EpisodeA = NewObject<UStoryEpisodeDefinition>();
	EpisodeA->EpisodeID = TEXT("EpisodeA");
	EpisodeA->DayNumber = 1;
	EpisodeA->DefaultEntryID = TEXT("FinishA");
	EpisodeA->NamedEntries.Add(TEXT("AEntry"), TEXT("FinishA"));
	FNarrativeNodeDefinition FinishA = Node(TEXT("FinishA"), ENarrativeActionType::CompleteEpisode);
	FinishA.Action.ContextID = TEXT("ToB");
	EpisodeA->Nodes.Add(FinishA);

	UStoryEpisodeDefinition* EpisodeB = NewObject<UStoryEpisodeDefinition>();
	EpisodeB->EpisodeID = TEXT("EpisodeB");
	EpisodeB->DayNumber = 2;
	EpisodeB->DefaultEntryID = TEXT("FinishB");
	EpisodeB->NamedEntries.Add(TEXT("BEntry"), TEXT("FinishB"));
	FNarrativeNodeDefinition FinishB = Node(TEXT("FinishB"), ENarrativeActionType::CompleteEpisode);
	FinishB.Action.ContextID = TEXT("ToA");
	EpisodeB->Nodes.Add(FinishB);

	FNarrativeEpisodeExitDefinition ExitToB = Exit(TEXT("ToB"));
	ExitToB.NextEpisode = EpisodeB;
	ExitToB.NextEntryID = TEXT("BEntry");
	EpisodeA->Exits.Add(ExitToB);
	FNarrativeEpisodeExitDefinition ExitToA = Exit(TEXT("ToA"));
	ExitToA.NextEpisode = EpisodeA;
	ExitToA.NextEntryID = TEXT("AEntry");
	EpisodeB->Exits.Add(ExitToA);

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->CampaignID = TEXT("RevisitCampaign");
	Campaign->StartingEpisode = EpisodeA;
	Campaign->StartingEntryID = TEXT("AEntry");
	Campaign->Episodes = { EpisodeA, EpisodeB };

	UNarrativeRuntimeSubsystem* SourceRuntime = NewRuntime();
	FText Error;
	TestTrue(TEXT("Episode A completes first"), SourceRuntime->StartCampaign(Campaign, Error));
	TestTrue(TEXT("Episode B completes second"), SourceRuntime->StartEpisode(EpisodeB, TEXT("BEntry"), Error));
	TestTrue(TEXT("Episode A completes again after the revisit"), SourceRuntime->StartEpisode(EpisodeA, TEXT("AEntry"), Error));
	TestEqual(TEXT("The live revisit result names Episode A"), SourceRuntime->GetLastEpisodeResult().CompletedEpisodeID, FName(TEXT("EpisodeA")));

	TArray<FStoryFactRecord> ExitEvents;
	for (const FStoryFactRecord& Record : SourceRuntime->GetFactLedger().GetHistory())
	{
		if (Record.Key.Type == EStoryFactType::EpisodeExit)
		{
			ExitEvents.Add(Record);
		}
	}
	TestEqual(TEXT("A to B to A writes three chronological EpisodeExit events"), ExitEvents.Num(), 3);
	if (ExitEvents.Num() == 3)
	{
		TestEqual(TEXT("The first event records Episode A"), ExitEvents[0].Key.SourceAsset.Get(), static_cast<UObject*>(EpisodeA));
		TestEqual(TEXT("The second event records Episode B"), ExitEvents[1].Key.SourceAsset.Get(), static_cast<UObject*>(EpisodeB));
		TestEqual(TEXT("The third event records the Episode A revisit"), ExitEvents[2].Key.SourceAsset.Get(), static_cast<UObject*>(EpisodeA));
		TestEqual(TEXT("The first event records Episode A's exit"), ExitEvents[0].Key.SubID, FName(TEXT("ToB")));
		TestEqual(TEXT("The second event records Episode B's exit"), ExitEvents[1].Key.SubID, FName(TEXT("ToA")));
		TestEqual(TEXT("The third event records Episode A's exit again"), ExitEvents[2].Key.SubID, FName(TEXT("ToB")));
		TestEqual(TEXT("The first event follows Episode A node completion"), ExitEvents[0].Sequence, static_cast<int64>(2));
		TestEqual(TEXT("The second event follows Episode B node completion"), ExitEvents[1].Sequence, static_cast<int64>(4));
		TestEqual(TEXT("The revisited Episode A event receives a new sequence"), ExitEvents[2].Sequence, static_cast<int64>(5));
	}

	const TArray<FStoryFactRecord> SavedHistory = SourceRuntime->GetFactLedger().GetHistory();
	UNarrativeRuntimeSubsystem* RestoredRuntime = NewRuntime();
	TestTrue(
		TEXT("A fresh runtime restores the latest outcome after A to B to A"),
		RestoredRuntime->RestoreCompletedEpisodeFromHistory(Campaign, SavedHistory, Error));
	TestEqual(TEXT("Restore selects the revisited Episode A"), RestoredRuntime->GetActiveEpisode(), EpisodeA);
	TestEqual(TEXT("Restore selects the revisited Episode A completion node"), RestoredRuntime->GetActiveNodeID(), FName(TEXT("FinishA")));
	TestEqual(TEXT("Restore reports the revisited Episode A result"), RestoredRuntime->GetLastEpisodeResult().CompletedEpisodeID, FName(TEXT("EpisodeA")));
	TestEqual(TEXT("Restore reports Episode A's selected exit"), RestoredRuntime->GetLastEpisodeResult().ExitID, FName(TEXT("ToB")));
	TestEqual(TEXT("Restore reports Episode A's next episode"), RestoredRuntime->GetLastEpisodeResult().NextEpisode.Get(), EpisodeB);
	TestEqual(TEXT("Restore reports Episode A's next entry"), RestoredRuntime->GetLastEpisodeResult().NextEntryID, FName(TEXT("BEntry")));

	UNarrativeRuntimeSubsystem* ExternalRuntime = NewRuntime();
	FStoryFactRecord ForgedExit;
	ForgedExit.Key.Type = EStoryFactType::EpisodeExit;
	ForgedExit.Key.SourceAsset = TSoftObjectPtr<UObject>(EpisodeA);
	ForgedExit.Key.SubjectAsset = TSoftObjectPtr<UObject>(EpisodeB);
	ForgedExit.Key.SubID = TEXT("ForgedExit");
	ForgedExit.Value = FStoryFactValue::MakeName(TEXT("BEntry"));
	ForgedExit.DayNumber = 1;
	ForgedExit.SourceEpisodeID = TEXT("EpisodeA");
	ForgedExit.SourceNodeID = TEXT("FinishA");
	TestFalse(TEXT("External callers cannot write runtime-owned EpisodeExit records"), ExternalRuntime->RecordExternalFact(ForgedExit));
	TestEqual(TEXT("A rejected external EpisodeExit leaves history unchanged"), ExternalRuntime->GetFactLedger().GetHistory().Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeAsyncRuntimeTest,
	"Dispatch.Narrative.Runtime.Async",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeAsyncRuntimeTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuntimeTests;

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("AsyncSuccessEpisode");
		Episode->DayNumber = 6;
		Episode->DefaultEntryID = TEXT("Action");
		const FStoryFactKey ResultKey = FactKey(TEXT("AsyncResult"));

		FNarrativeNodeDefinition Action = Node(TEXT("Action"), ENarrativeActionType::StartDialogue);
		Action.Action.ContextID = TEXT("OpeningDialogue");
		Action.CompletionEffects.Add(AddIntegerEffect(ResultKey, 2));
		Action.Transitions.Add(IntegerTransition(TEXT("Finish"), ResultKey, 3));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { Action, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));

		int32 BroadcastCount = 0;
		bool bWasWaitingDuringBroadcast = false;
		FNarrativeActionRequest Request;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[Runtime, &BroadcastCount, &bWasWaitingDuringBroadcast, &Request](
				const FNarrativeActionRequest& PublishedRequest)
			{
				++BroadcastCount;
				bWasWaitingDuringBroadcast = Runtime->IsWaitingForAction();
				Request = PublishedRequest;
			});

		FText Error;
		TestTrue(TEXT("Starting an action node publishes a request"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestEqual(TEXT("One action-node entry publishes exactly one request"), BroadcastCount, 1);
		TestTrue(TEXT("The published request has a valid ID"), Request.RequestID.IsValid());
		TestEqual(TEXT("The request identifies the episode"), Request.EpisodeID, Episode->EpisodeID);
		TestEqual(TEXT("The request identifies the node"), Request.NodeID, FName(TEXT("Action")));
		TestEqual(TEXT("The request carries the action definition"), Request.Action.ContextID, FName(TEXT("OpeningDialogue")));
		TestTrue(TEXT("The runtime is waiting before observers receive the request"), bWasWaitingDuringBroadcast);

		const int32 HistoryBeforeWrongID = Runtime->GetFactLedger().GetHistory().Num();
		FNarrativeActionResult InvalidResult;
		InvalidResult.bSucceeded = true;
		InvalidResult.ProducedFacts.Add(IntegerFact(ResultKey, 98));
		TestFalse(TEXT("An invalid request ID cannot complete the action"), Runtime->CompleteAction(InvalidResult, Error));
		TestEqual(TEXT("Invalid-ID completion preserves the active node"), Runtime->GetActiveNodeID(), FName(TEXT("Action")));
		TestTrue(TEXT("Invalid-ID completion leaves the runtime waiting"), Runtime->IsWaitingForAction());
		TestEqual(TEXT("Invalid-ID completion preserves fact history"), Runtime->GetFactLedger().GetHistory().Num(), HistoryBeforeWrongID);

		FNarrativeActionResult WrongResult;
		WrongResult.RequestID = FGuid::NewGuid();
		WrongResult.bSucceeded = true;
		WrongResult.ProducedFacts.Add(IntegerFact(ResultKey, 99));
		TestFalse(TEXT("A wrong request ID cannot complete the action"), Runtime->CompleteAction(WrongResult, Error));
		TestEqual(TEXT("Wrong-ID completion preserves the active node"), Runtime->GetActiveNodeID(), FName(TEXT("Action")));
		TestTrue(TEXT("Wrong-ID completion leaves the runtime waiting"), Runtime->IsWaitingForAction());
		TestEqual(TEXT("Wrong-ID completion preserves fact history"), Runtime->GetFactLedger().GetHistory().Num(), HistoryBeforeWrongID);

		FNarrativeActionResult Result;
		Result.RequestID = Request.RequestID;
		Result.bSucceeded = true;
		Result.ProducedFacts.Add(IntegerFact(ResultKey, 1));
		TestTrue(TEXT("The exact active request ID completes successfully"), Runtime->CompleteAction(Result, Error));
		TestEqual(TEXT("Produced facts drive the success transition before advancement"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
		FStoryFactValue Value;
		if (FindLatestValue(*this, *Runtime, ResultKey, Value))
		{
			TestEqual(TEXT("Completion effects run after produced facts"), Value, FStoryFactValue::MakeInteger(3));
		}
		const TArray<FStoryFactRecord>& History = Runtime->GetFactLedger().GetHistory();
		TestTrue(TEXT("Success records result, completion effect, and node completion"), History.Num() >= 3);
		if (History.Num() >= 3)
		{
			TestEqual(TEXT("The produced fact is recorded first"), History[0].Key, ResultKey);
			TestEqual(TEXT("The completion effect follows the produced fact"), History[1].Key, ResultKey);
			TestEqual(TEXT("Node completion is recorded after completion effects"), History[2].Key.Type, EStoryFactType::NodeCompleted);
			TestEqual(TEXT("The completed action node is recorded"), History[2].Key.SubID, FName(TEXT("Action")));
		}
		const int32 HistoryAfterSuccess = History.Num();
		TestFalse(TEXT("A duplicate completion is rejected"), Runtime->CompleteAction(Result, Error));
		TestEqual(TEXT("A duplicate completion preserves fact history"), Runtime->GetFactLedger().GetHistory().Num(), HistoryAfterSuccess);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("AsyncFailureEpisode");
		Episode->DefaultEntryID = TEXT("Action");
		const FStoryFactKey ProducedKey = FactKey(TEXT("RejectedProducedFact"));
		const FStoryFactKey CompletionKey = FactKey(TEXT("RejectedCompletionEffect"));

		FNarrativeNodeDefinition Action = Node(TEXT("Action"), ENarrativeActionType::OpenCommission);
		Action.CompletionEffects.Add(SetIntegerEffect(CompletionKey, 1));
		Action.Transitions.Add(DefaultTransition(TEXT("Success")));
		Action.FailureNodeID = TEXT("Recovery");
		FNarrativeNodeDefinition Success = Node(TEXT("Success"), ENarrativeActionType::WaitForClue);
		FNarrativeNodeDefinition Recovery = Node(TEXT("Recovery"), ENarrativeActionType::RequestScene);
		Episode->Nodes = { Action, Success, Recovery };

		TArray<FNarrativeActionRequest> Requests;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[&Requests](const FNarrativeActionRequest& Request)
			{
				Requests.Add(Request);
			});
		FText Error;
		TestTrue(TEXT("The failure scenario starts at its action"), Runtime->StartEpisode(Episode, NAME_None, Error));
		if (!TestEqual(TEXT("The initial action publishes once"), Requests.Num(), 1))
		{
			return false;
		}

		FNarrativeActionResult Failure;
		Failure.RequestID = Requests[0].RequestID;
		Failure.bSucceeded = false;
		Failure.ErrorCode = TEXT("COMMISSION_CANCELLED");
		Failure.ProducedFacts.Add(IntegerFact(ProducedKey, 1));
		TestTrue(TEXT("A failed action routes to its failure node"), Runtime->CompleteAction(Failure, Error));
		TestEqual(TEXT("Failure routing enters the recovery action"), Runtime->GetActiveNodeID(), FName(TEXT("Recovery")));
		TestTrue(TEXT("Failure routing waits for the recovery action"), Runtime->IsWaitingForAction());
		TestEqual(TEXT("The recovery action publishes exactly once"), Requests.Num(), 2);
		TestFalse(TEXT("Failure does not record produced facts"), Runtime->GetFactLedger().HasFact(ProducedKey));
		TestFalse(TEXT("Failure does not apply completion effects"), Runtime->GetFactLedger().HasFact(CompletionKey));
		TestEqual(TEXT("Failure does not record successful node completion"), CountCompletedFacts(*Runtime, TEXT("Action")), 0);
	}

	{
		const TArray<FName> FailureTargets = { TEXT("MissingRecovery"), NAME_None };
		const TArray<FName> ErrorCodes = { TEXT("WRITING_ABORTED"), TEXT("WRITING_TIMEOUT") };
		for (int32 CaseIndex = 0; CaseIndex < FailureTargets.Num(); ++CaseIndex)
		{
			UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
			UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
			Episode->EpisodeID = TEXT("UnroutableFailureEpisode");
			Episode->DefaultEntryID = TEXT("Action");
			FNarrativeNodeDefinition Action = Node(TEXT("Action"), ENarrativeActionType::OpenWriting);
			Action.FailureNodeID = FailureTargets[CaseIndex];
			Episode->Nodes.Add(Action);

			FNarrativeActionRequest Request;
			Runtime->OnNarrativeActionRequestedNative().AddLambda(
				[&Request](const FNarrativeActionRequest& PublishedRequest)
				{
					Request = PublishedRequest;
				});
			FText Error;
			TestTrue(TEXT("The unroutable failure scenario starts"), Runtime->StartEpisode(Episode, NAME_None, Error));
			TestFalse(TEXT("FailAction reports a missing or invalid failure target"), Runtime->FailAction(Request.RequestID, ErrorCodes[CaseIndex], Error));
			TestEqual(TEXT("A missing or invalid failure target fails the runtime"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
			TestTrue(TEXT("The failure error includes its actionable code"), Error.ToString().Contains(ErrorCodes[CaseIndex].ToString()));
		}
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("ReentrantActionEpisode");
		Episode->DefaultEntryID = TEXT("First");
		FNarrativeNodeDefinition First = Node(TEXT("First"), ENarrativeActionType::PresentLetter);
		First.Transitions.Add(DefaultTransition(TEXT("Second")));
		FNarrativeNodeDefinition Second = Node(TEXT("Second"), ENarrativeActionType::StartDialogue);
		Episode->Nodes = { First, Second };

		TArray<FString> DeliveryOrder;
		FGuid FirstRequestID;
		FGuid SecondRequestID;
		bool bImmediateCompletionSucceeded = false;
		bool bDuplicateRejectedWhilePending = false;
		bool bStaleRejectedDuringAdvance = false;
		bool bFirstRemainedActiveForLaterObserver = false;
		bool bSecondWasUnpublishedForLaterObserver = false;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[Runtime,
				&DeliveryOrder,
				&SecondRequestID,
				&bFirstRemainedActiveForLaterObserver,
				&bSecondWasUnpublishedForLaterObserver](const FNarrativeActionRequest& Request)
			{
				DeliveryOrder.Add(FString::Printf(TEXT("Second:%s"), *Request.NodeID.ToString()));
				if (Request.NodeID == TEXT("First"))
				{
					bFirstRemainedActiveForLaterObserver = Runtime->GetActiveNodeID() == TEXT("First")
						&& Runtime->IsWaitingForAction();
					bSecondWasUnpublishedForLaterObserver = !SecondRequestID.IsValid();
				}
			});
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[Runtime,
				&DeliveryOrder,
				&FirstRequestID,
				&SecondRequestID,
				&bImmediateCompletionSucceeded,
				&bDuplicateRejectedWhilePending,
				&bStaleRejectedDuringAdvance](
				const FNarrativeActionRequest& Request)
			{
				DeliveryOrder.Add(FString::Printf(TEXT("First:%s"), *Request.NodeID.ToString()));
				if (Request.NodeID == TEXT("First"))
				{
					FirstRequestID = Request.RequestID;
					FNarrativeActionResult ImmediateResult;
					ImmediateResult.RequestID = Request.RequestID;
					ImmediateResult.bSucceeded = true;
					FText ImmediateError;
					bImmediateCompletionSucceeded = Runtime->CompleteAction(ImmediateResult, ImmediateError);
					FText DuplicateError;
					bDuplicateRejectedWhilePending = !Runtime->CompleteAction(ImmediateResult, DuplicateError);
				}
				else if (Request.NodeID == TEXT("Second"))
				{
					SecondRequestID = Request.RequestID;
					FNarrativeActionResult StaleResult;
					StaleResult.RequestID = FirstRequestID;
					StaleResult.bSucceeded = true;
					FText StaleError;
					bStaleRejectedDuringAdvance = !Runtime->CompleteAction(StaleResult, StaleError);
				}
			});
		FText Error;
		TestTrue(TEXT("A listener may synchronously complete during request broadcast"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestTrue(TEXT("The first exact callback is accepted during publication"), bImmediateCompletionSucceeded);
		TestTrue(TEXT("A later duplicate is rejected while the first result is pending"), bDuplicateRejectedWhilePending);
		TestTrue(TEXT("Request A remains active for later observers"), bFirstRemainedActiveForLaterObserver);
		TestTrue(TEXT("Request B is not published before all request A observers finish"), bSecondWasUnpublishedForLaterObserver);
		TestEqual(TEXT("Two observers receive each entered action exactly once"), DeliveryOrder.Num(), 4);
		if (DeliveryOrder.Num() == 4)
		{
			TestEqual(TEXT("The first observer receives request A first"), DeliveryOrder[0], FString(TEXT("First:First")));
			TestEqual(TEXT("The second observer receives request A before request B"), DeliveryOrder[1], FString(TEXT("Second:First")));
			TestEqual(TEXT("The first observer receives request B after all request A observers"), DeliveryOrder[2], FString(TEXT("First:Second")));
			TestEqual(TEXT("The second observer receives request B last"), DeliveryOrder[3], FString(TEXT("Second:Second")));
		}
		TestEqual(TEXT("Reentrant completion advances to the second action"), Runtime->GetActiveNodeID(), FName(TEXT("Second")));
		TestTrue(TEXT("The second action remains the active wait"), Runtime->IsWaitingForAction());
		TestTrue(TEXT("The first request is stale before nested action callbacks"), bStaleRejectedDuringAdvance);
		TestTrue(TEXT("The second action has a distinct request ID"), SecondRequestID.IsValid() && SecondRequestID != FirstRequestID);

		FNarrativeActionResult StaleResult;
		StaleResult.RequestID = FirstRequestID;
		StaleResult.bSucceeded = true;
		const int32 HistoryBeforeStale = Runtime->GetFactLedger().GetHistory().Num();
		TestFalse(TEXT("The synchronously completed request becomes stale immediately"), Runtime->CompleteAction(StaleResult, Error));
		TestEqual(TEXT("A stale reentrant callback preserves the second active node"), Runtime->GetActiveNodeID(), FName(TEXT("Second")));
		TestEqual(TEXT("A stale reentrant callback preserves history"), Runtime->GetFactLedger().GetHistory().Num(), HistoryBeforeStale);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("DeferredFailureEpisode");
		Episode->DefaultEntryID = TEXT("DeadEndAction");
		Episode->Nodes.Add(Node(TEXT("DeadEndAction"), ENarrativeActionType::RequestScene));

		bool bDeferredResultAccepted = false;
		int32 ObserverCount = 0;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[Runtime, &bDeferredResultAccepted, &ObserverCount](const FNarrativeActionRequest& Request)
			{
				++ObserverCount;
				FNarrativeActionResult Result;
				Result.RequestID = Request.RequestID;
				Result.bSucceeded = true;
				FText CompletionError;
				bDeferredResultAccepted = Runtime->CompleteAction(Result, CompletionError);
			});
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[&ObserverCount](const FNarrativeActionRequest& Request)
			{
				++ObserverCount;
			});

		FText Error;
		TestFalse(TEXT("Deferred completion failure propagates through episode start"), Runtime->StartEpisode(Episode, NAME_None, Error));
		TestTrue(TEXT("The exact result is accepted before deferred processing"), bDeferredResultAccepted);
		TestEqual(TEXT("All request observers run before deferred failure processing"), ObserverCount, 2);
		TestEqual(TEXT("Deferred completion failure leaves the runtime failed"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestTrue(TEXT("Deferred completion failure reports the transition error"), Error.ToString().Contains(TEXT("no matching transition")));
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("AtomicProducedFactsEpisode");
		Episode->DefaultEntryID = TEXT("Action");
		FNarrativeNodeDefinition Action = Node(TEXT("Action"), ENarrativeActionType::StartDialogue);
		Action.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { Action, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));

		FNarrativeActionRequest Request;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[&Request](const FNarrativeActionRequest& PublishedRequest)
			{
				Request = PublishedRequest;
			});
		FText Error;
		TestTrue(TEXT("The atomic produced-fact scenario starts"), Runtime->StartEpisode(Episode, NAME_None, Error));
		const FStoryFactKey EarlyValidKey = FactKey(TEXT("EarlyValidProducedFact"));
		FStoryFactRecord LaterInvalidFact = IntegerFact(FactKey(TEXT("LaterInvalidProducedFact")), 2);
		LaterInvalidFact.Key.SourceAsset.Reset();
		FNarrativeActionResult Result;
		Result.RequestID = Request.RequestID;
		Result.bSucceeded = true;
		Result.ProducedFacts = { IntegerFact(EarlyValidKey, 1), LaterInvalidFact };
		TestFalse(TEXT("A malformed later produced fact rejects the successful action result"), Runtime->CompleteAction(Result, Error));
		TestEqual(TEXT("A rejected produced-fact batch fails the runtime"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestFalse(TEXT("A rejected produced-fact batch commits no earlier valid fact"), Runtime->GetFactLedger().HasFact(EarlyValidKey));
		TestEqual(TEXT("A rejected produced-fact batch leaves ledger history unchanged"), Runtime->GetFactLedger().GetHistory().Num(), 0);
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("NoChangeProducedFactEpisode");
		Episode->DefaultEntryID = TEXT("Action");
		FNarrativeNodeDefinition Action = Node(TEXT("Action"), ENarrativeActionType::StartDialogue);
		Action.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { Action, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));
		const FStoryFactKey ExistingKey = FactKey(TEXT("NoChangeProducedFact"));
		const FStoryFactRecord ExistingFact = IntegerFact(ExistingKey, 5);
		TestTrue(TEXT("The no-change scenario seeds an ordinary fact"), Runtime->RecordExternalFact(ExistingFact));
		FNarrativeActionRequest Request;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[&Request](const FNarrativeActionRequest& PublishedRequest)
			{
				Request = PublishedRequest;
			});
		FText Error;
		TestTrue(TEXT("The no-change produced-fact scenario starts"), Runtime->StartEpisode(Episode, NAME_None, Error));
		FNarrativeActionResult Result;
		Result.RequestID = Request.RequestID;
		Result.bSucceeded = true;
		Result.ProducedFacts.Add(ExistingFact);
		TestTrue(TEXT("An identical ordinary produced fact is a successful no-op"), Runtime->CompleteAction(Result, Error));
		TestEqual(TEXT("The no-change action still completes its episode"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	}

	{
		UNarrativeRuntimeSubsystem* ExternalRuntime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("ExternalNodeOwnershipEpisode");
		Episode->DefaultEntryID = TEXT("FutureOnce");
		const FStoryFactKey CounterKey = FactKey(TEXT("ExternalOwnershipCounter"));
		FNarrativeNodeDefinition FutureOnce = Node(TEXT("FutureOnce"), ENarrativeActionType::None);
		FutureOnce.bRunOnce = true;
		FutureOnce.EntryEffects.Add(SetIntegerEffect(CounterKey, 1));
		FutureOnce.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { FutureOnce, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));
		FStoryFactRecord ForgedCompletion;
		ForgedCompletion.Key.Type = EStoryFactType::NodeCompleted;
		ForgedCompletion.Key.SourceAsset = TSoftObjectPtr<UObject>(Episode);
		ForgedCompletion.Key.SubID = TEXT("FutureOnce");
		ForgedCompletion.Value = FStoryFactValue::MakeBool(true);
		TestFalse(TEXT("External ingress rejects forged NodeCompleted facts"), ExternalRuntime->RecordExternalFact(ForgedCompletion));
		FText Error;
		TestTrue(TEXT("A rejected external forgery cannot skip the future run-once node"), ExternalRuntime->StartEpisode(Episode, NAME_None, Error));
		FStoryFactValue CounterValue;
		if (FindLatestValue(*this, *ExternalRuntime, CounterKey, CounterValue))
		{
			TestEqual(TEXT("The future run-once node still applies after external forgery"), CounterValue, FStoryFactValue::MakeInteger(1));
		}
	}

	{
		UNarrativeRuntimeSubsystem* Runtime = NewRuntime();
		UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("ActionNodeOwnershipEpisode");
		Episode->DefaultEntryID = TEXT("Action");
		Episode->NamedEntries.Add(TEXT("Future"), TEXT("FutureOnce"));
		const FStoryFactKey CounterKey = FactKey(TEXT("ActionOwnershipCounter"));
		FNarrativeNodeDefinition Action = Node(TEXT("Action"), ENarrativeActionType::StartDialogue);
		Action.Transitions.Add(DefaultTransition(TEXT("FutureOnce")));
		FNarrativeNodeDefinition FutureOnce = Node(TEXT("FutureOnce"), ENarrativeActionType::None);
		FutureOnce.bRunOnce = true;
		FutureOnce.EntryEffects.Add(SetIntegerEffect(CounterKey, 1));
		FutureOnce.Transitions.Add(DefaultTransition(TEXT("Finish")));
		FNarrativeNodeDefinition Finish = Node(TEXT("Finish"), ENarrativeActionType::CompleteEpisode);
		Finish.Action.ContextID = TEXT("Done");
		Episode->Nodes = { Action, FutureOnce, Finish };
		Episode->Exits.Add(Exit(TEXT("Done")));
		FNarrativeActionRequest Request;
		Runtime->OnNarrativeActionRequestedNative().AddLambda(
			[&Request](const FNarrativeActionRequest& PublishedRequest)
			{
				Request = PublishedRequest;
			});
		FText Error;
		TestTrue(TEXT("The action-forgery scenario starts"), Runtime->StartEpisode(Episode, NAME_None, Error));
		FStoryFactRecord ForgedCompletion;
		ForgedCompletion.Key.Type = EStoryFactType::NodeCompleted;
		ForgedCompletion.Key.SourceAsset = TSoftObjectPtr<UObject>(Episode);
		ForgedCompletion.Key.SubID = TEXT("FutureOnce");
		ForgedCompletion.Value = FStoryFactValue::MakeBool(true);
		FNarrativeActionResult ForgedResult;
		ForgedResult.RequestID = Request.RequestID;
		ForgedResult.bSucceeded = true;
		ForgedResult.ProducedFacts.Add(ForgedCompletion);
		TestFalse(TEXT("Action results reject forged NodeCompleted facts"), Runtime->CompleteAction(ForgedResult, Error));
		TestEqual(TEXT("A forged action result fails the runtime"), Runtime->GetRunState(), ENarrativeNodeRunState::Failed);
		TestFalse(TEXT("A rejected action forgery is not retained"), Runtime->GetFactLedger().HasFact(ForgedCompletion.Key));
		TestTrue(TEXT("A rejected action forgery cannot skip the future run-once node"), Runtime->StartEpisode(Episode, TEXT("Future"), Error));
		FStoryFactValue CounterValue;
		if (FindLatestValue(*this, *Runtime, CounterKey, CounterValue))
		{
			TestEqual(TEXT("The future run-once node still applies after action forgery"), CounterValue, FStoryFactValue::MakeInteger(1));
		}

		UNarrativeRuntimeSubsystem* ExitRuntime = NewRuntime();
		FNarrativeActionRequest ExitRequest;
		ExitRuntime->OnNarrativeActionRequestedNative().AddLambda(
			[&ExitRequest](const FNarrativeActionRequest& PublishedRequest)
			{
				ExitRequest = PublishedRequest;
			});
		TestTrue(TEXT("The EpisodeExit action-forgery scenario starts"), ExitRuntime->StartEpisode(Episode, NAME_None, Error));
		FStoryFactRecord ForgedExit;
		ForgedExit.Key.Type = EStoryFactType::EpisodeExit;
		ForgedExit.Key.SourceAsset = TSoftObjectPtr<UObject>(Episode);
		ForgedExit.Key.SubID = TEXT("Done");
		ForgedExit.Value = FStoryFactValue::MakeName(NAME_None);
		FNarrativeActionResult ForgedExitResult;
		ForgedExitResult.RequestID = ExitRequest.RequestID;
		ForgedExitResult.bSucceeded = true;
		ForgedExitResult.ProducedFacts.Add(ForgedExit);
		TestFalse(TEXT("Action results reject forged EpisodeExit facts"), ExitRuntime->CompleteAction(ForgedExitResult, Error));
		TestEqual(TEXT("A rejected forged EpisodeExit leaves action history empty"), ExitRuntime->GetFactLedger().GetHistory().Num(), 0);
	}

	return true;
}

#endif
