#if WITH_DEV_AUTOMATION_TESTS

#include "Quest/LetterDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Commission/CommissionDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"

namespace Dispatch::NarrativeDay01BranchTests
{
struct FDay01Fixture
{
	UGameInstance* GameInstance = nullptr;
	UNarrativeRuntimeSubsystem* Runtime = nullptr;
	UStoryCampaignDefinition* Campaign = nullptr;
	UStoryEpisodeDefinition* Day01 = nullptr;
	UStoryEpisodeDefinition* Day02 = nullptr;
	UObject* LetterContent = nullptr;
	UObject* DialogueContent = nullptr;
	UObject* ResponseContent = nullptr;
	UObject* CommissionContent = nullptr;
	UObject* WritingContent = nullptr;
	TSharedPtr<TArray<FNarrativeActionRequest>> Requests;
};

static FStoryFactKey FactKey(const EStoryFactType Type, UObject* SourceAsset, const TCHAR* SubID)
{
	FStoryFactKey Key;
	Key.Type = Type;
	Key.SourceAsset = TSoftObjectPtr<UObject>(SourceAsset);
	Key.SubID = SubID;
	return Key;
}

static FStoryFactRecord ProducedFact(
	const FStoryFactKey& Key,
	const FStoryFactValue& Value,
	const FName NodeID)
{
	FStoryFactRecord Fact;
	Fact.Key = Key;
	Fact.Value = Value;
	Fact.DayNumber = 1;
	Fact.SourceEpisodeID = TEXT("Day01");
	Fact.SourceNodeID = NodeID;
	return Fact;
}

static FNarrativeEffect SetIntegerEffect(const FStoryFactKey& Key, const int32 Value)
{
	FNarrativeEffect Effect;
	Effect.Key = Key;
	Effect.Value = FStoryFactValue::MakeInteger(Value);
	return Effect;
}

static FNarrativeTransitionDefinition DefaultTransition(const TCHAR* TransitionID, const TCHAR* NextNodeID)
{
	FNarrativeTransitionDefinition Transition;
	Transition.TransitionID = TransitionID;
	Transition.NextNodeID = NextNodeID;
	Transition.bDefault = true;
	return Transition;
}

static FNarrativeTransitionDefinition NameTransition(
	const TCHAR* TransitionID,
	const TCHAR* NextNodeID,
	const FStoryFactKey& Key,
	const TCHAR* ExpectedValue)
{
	FNarrativeTransitionDefinition Transition;
	Transition.TransitionID = TransitionID;
	Transition.NextNodeID = NextNodeID;
	FNarrativeCondition Condition;
	Condition.Key = Key;
	Condition.Comparison = ENarrativeComparison::NameEquals;
	Condition.ExpectedValue = FStoryFactValue::MakeName(ExpectedValue);
	FNarrativeConditionSet Conditions;
	Conditions.AllConditions.Add(Condition);
	Transition.ConditionAlternatives.Add(Conditions);
	return Transition;
}

static FNarrativeNodeDefinition Node(
	const TCHAR* NodeID,
	const ENarrativeActionType ActionType,
	UObject* ContentAsset = nullptr)
{
	FNarrativeNodeDefinition Definition;
	Definition.NodeID = NodeID;
	Definition.Action.Type = ActionType;
	Definition.Action.ContentAsset = ContentAsset;
	if (ActionType == ENarrativeActionType::WaitForClue && ContentAsset == nullptr)
		Definition.Action.ContentAsset = NewObject<UClueDefinition>();
	return Definition;
}

static FDay01Fixture BuildFixture()
{
	FDay01Fixture Fixture;
	Fixture.GameInstance = NewObject<UGameInstance>();
	Fixture.Runtime = NewObject<UNarrativeRuntimeSubsystem>(Fixture.GameInstance);
	Fixture.Campaign = NewObject<UStoryCampaignDefinition>();
	Fixture.Day01 = NewObject<UStoryEpisodeDefinition>(Fixture.Campaign, TEXT("Day01"));
	Fixture.Day02 = NewObject<UStoryEpisodeDefinition>(Fixture.Campaign, TEXT("Day02"));
	Fixture.LetterContent = NewObject<ULetterDefinition>(Fixture.Campaign, TEXT("LetterContent"));
	Fixture.DialogueContent = NewObject<UDialogueDefinition>(Fixture.Campaign, TEXT("DialogueContent"));
	Fixture.ResponseContent = NewObject<UDialogueDefinition>(Fixture.Campaign, TEXT("ResponseContent"));
	Fixture.CommissionContent = NewObject<UCommissionDefinition>(Fixture.Campaign, TEXT("CommissionContent"));
	Fixture.WritingContent = NewObject<UDayDefinition>(Fixture.Campaign, TEXT("WritingContent"));
	Fixture.Requests = MakeShared<TArray<FNarrativeActionRequest>>();

	const FStoryFactKey ChoiceKey = FactKey(EStoryFactType::DialogueChoice, Fixture.ResponseContent, TEXT("Response"));
	const FStoryFactKey TruthEndingKey = FactKey(EStoryFactType::StoryValue, Fixture.Day01, TEXT("Ending.Truthful"));
	const FStoryFactKey OfficialEndingKey = FactKey(EStoryFactType::StoryValue, Fixture.Day01, TEXT("Ending.Official"));

	Fixture.Day02->EpisodeID = TEXT("Day02");
	Fixture.Day02->DayNumber = 2;
	Fixture.Day02->DefaultEntryID = TEXT("Day02Default");
	Fixture.Day02->NamedEntries.Add(TEXT("InvestigateRecords"), TEXT("InvestigateRecordsNode"));
	Fixture.Day02->NamedEntries.Add(TEXT("RecordKeeperMissing"), TEXT("RecordKeeperMissingNode"));
	FNarrativeNodeDefinition Day02Default = Node(TEXT("Day02Default"), ENarrativeActionType::WaitForClue);
	Day02Default.Transitions.Add(DefaultTransition(TEXT("DefaultToComplete"), TEXT("CompleteDay02")));
	FNarrativeNodeDefinition InvestigateRecords = Node(TEXT("InvestigateRecordsNode"), ENarrativeActionType::WaitForClue);
	InvestigateRecords.Transitions.Add(DefaultTransition(TEXT("RecordsToComplete"), TEXT("CompleteDay02")));
	FNarrativeNodeDefinition RecordKeeperMissing = Node(TEXT("RecordKeeperMissingNode"), ENarrativeActionType::WaitForClue);
	RecordKeeperMissing.Transitions.Add(DefaultTransition(TEXT("MissingToComplete"), TEXT("CompleteDay02")));
	FNarrativeNodeDefinition CompleteDay02 = Node(TEXT("CompleteDay02"), ENarrativeActionType::CompleteEpisode);
	CompleteDay02.Action.ContextID = TEXT("Day02Done");
	Fixture.Day02->Nodes = { Day02Default, InvestigateRecords, RecordKeeperMissing, CompleteDay02 };
	FNarrativeEpisodeExitDefinition Day02Exit;
	Day02Exit.ExitID = TEXT("Day02Done");
	Fixture.Day02->Exits.Add(Day02Exit);

	Fixture.Day01->EpisodeID = TEXT("Day01");
	Fixture.Day01->DayNumber = 1;
	Fixture.Day01->DefaultEntryID = TEXT("Start");
	FNarrativeNodeDefinition Start = Node(TEXT("Start"), ENarrativeActionType::None);
	Start.Transitions.Add(DefaultTransition(TEXT("StartToPresentLetter"), TEXT("PresentLetter")));
	FNarrativeNodeDefinition PresentLetter = Node(TEXT("PresentLetter"), ENarrativeActionType::PresentLetter, Fixture.LetterContent);
	PresentLetter.Transitions.Add(DefaultTransition(TEXT("LetterToDialogue"), TEXT("StartDialogue")));
	FNarrativeNodeDefinition StartDialogue = Node(TEXT("StartDialogue"), ENarrativeActionType::StartDialogue, Fixture.DialogueContent);
	StartDialogue.Transitions.Add(DefaultTransition(TEXT("DialogueToResponse"), TEXT("ChooseResponse")));
	FNarrativeNodeDefinition ChooseResponse = Node(TEXT("ChooseResponse"), ENarrativeActionType::StartDialogue, Fixture.ResponseContent);
	ChooseResponse.Transitions.Add(NameTransition(TEXT("TellTruth"), TEXT("CommissionTruth"), ChoiceKey, TEXT("Truth")));
	ChooseResponse.Transitions.Add(NameTransition(TEXT("ConcealAbnormality"), TEXT("CommissionOfficial"), ChoiceKey, TEXT("Conceal")));
	FNarrativeNodeDefinition CommissionTruth = Node(TEXT("CommissionTruth"), ENarrativeActionType::OpenCommission, Fixture.CommissionContent);
	CommissionTruth.Transitions.Add(DefaultTransition(TEXT("TruthCommissionToWriting"), TEXT("OpenWriting")));
	FNarrativeNodeDefinition CommissionOfficial = Node(TEXT("CommissionOfficial"), ENarrativeActionType::OpenCommission, Fixture.CommissionContent);
	CommissionOfficial.Transitions.Add(DefaultTransition(TEXT("OfficialCommissionToWriting"), TEXT("OpenWriting")));
	FNarrativeNodeDefinition OpenWriting = Node(TEXT("OpenWriting"), ENarrativeActionType::OpenWriting, Fixture.WritingContent);
	OpenWriting.Transitions.Add(NameTransition(TEXT("WritingToTruth"), TEXT("WriteTruth"), ChoiceKey, TEXT("Truth")));
	OpenWriting.Transitions.Add(NameTransition(TEXT("WritingToOfficial"), TEXT("WriteOfficial"), ChoiceKey, TEXT("Conceal")));
	FNarrativeNodeDefinition WriteTruth = Node(TEXT("WriteTruth"), ENarrativeActionType::OpenWriting, Fixture.WritingContent);
	WriteTruth.Transitions.Add(DefaultTransition(TEXT("TruthToComplete"), TEXT("CompleteDayTruth")));
	FNarrativeNodeDefinition WriteOfficial = Node(TEXT("WriteOfficial"), ENarrativeActionType::OpenWriting, Fixture.WritingContent);
	WriteOfficial.Transitions.Add(DefaultTransition(TEXT("OfficialToComplete"), TEXT("CompleteDayOfficial")));
	FNarrativeNodeDefinition CompleteDayTruth = Node(TEXT("CompleteDayTruth"), ENarrativeActionType::CompleteEpisode);
	CompleteDayTruth.Action.ContextID = TEXT("TruthExit");
	FNarrativeNodeDefinition CompleteDayOfficial = Node(TEXT("CompleteDayOfficial"), ENarrativeActionType::CompleteEpisode);
	CompleteDayOfficial.Action.ContextID = TEXT("OfficialExit");
	Fixture.Day01->Nodes = {
		Start,
		PresentLetter,
		StartDialogue,
		ChooseResponse,
		CommissionTruth,
		CommissionOfficial,
		OpenWriting,
		WriteTruth,
		WriteOfficial,
		CompleteDayTruth,
		CompleteDayOfficial
	};
	FNarrativeEpisodeExitDefinition TruthExit;
	TruthExit.ExitID = TEXT("TruthExit");
	TruthExit.NextEpisode = Fixture.Day02;
	TruthExit.NextEntryID = TEXT("InvestigateRecords");
	TruthExit.Effects.Add(SetIntegerEffect(TruthEndingKey, 1));
	FNarrativeEpisodeExitDefinition OfficialExit;
	OfficialExit.ExitID = TEXT("OfficialExit");
	OfficialExit.NextEpisode = Fixture.Day02;
	OfficialExit.NextEntryID = TEXT("RecordKeeperMissing");
	OfficialExit.Effects.Add(SetIntegerEffect(OfficialEndingKey, 1));
	Fixture.Day01->Exits = { TruthExit, OfficialExit };

	Fixture.Campaign->CampaignID = TEXT("Day01Campaign");
	Fixture.Campaign->StartingEpisode = Fixture.Day01;
	Fixture.Campaign->Episodes = { Fixture.Day01, Fixture.Day02 };
	Fixture.Runtime->OnNarrativeActionRequestedNative().AddLambda(
		[Requests = Fixture.Requests](const FNarrativeActionRequest& Request)
		{
			Requests->Add(Request);
		});
	return Fixture;
}

static bool CompleteRequest(
	FAutomationTestBase& Test,
	FDay01Fixture& Fixture,
	const TCHAR* ExpectedNodeID,
	const ENarrativeActionType ExpectedAction,
	const TArray<FStoryFactRecord>& ProducedFacts,
	FNarrativeActionRequest* OutRequest = nullptr,
	FNarrativeActionResult* OutResult = nullptr)
{
	const int32 RequestIndex = Fixture.Requests.IsValid() ? Fixture.Requests->Num() - 1 : INDEX_NONE;
	if (!Test.TestTrue(
		*FString::Printf(TEXT("%s publishes an external action request"), ExpectedNodeID),
		RequestIndex >= 0))
	{
		return false;
	}

	const FNarrativeActionRequest& Request = (*Fixture.Requests)[RequestIndex];
	Test.TestEqual(*FString::Printf(TEXT("%s is the active request node"), ExpectedNodeID), Request.NodeID, FName(ExpectedNodeID));
	Test.TestEqual(*FString::Printf(TEXT("%s requests the expected action"), ExpectedNodeID), Request.Action.Type, ExpectedAction);
	FNarrativeActionResult Result;
	Result.RequestID = Request.RequestID;
	Result.bSucceeded = true;
	Result.ProducedFacts = ProducedFacts;
	FText Error;
	const bool bCompleted = Fixture.Runtime->CompleteAction(Result, Error);
	Test.TestTrue(*FString::Printf(TEXT("%s completes through the public request result"), ExpectedNodeID), bCompleted);
	if (!bCompleted)
	{
		Test.TestTrue(*FString::Printf(TEXT("%s completion returns an error"), ExpectedNodeID), !Error.IsEmpty());
		return false;
	}

	if (OutRequest != nullptr)
	{
		*OutRequest = Request;
	}
	if (OutResult != nullptr)
	{
		*OutResult = Result;
	}
	return true;
}

static void ExpectHistoryRecord(
	FAutomationTestBase& Test,
	const TArray<FStoryFactRecord>& History,
	const int32 Index,
	const EStoryFactType Type,
	UObject* SourceAsset,
	const TCHAR* SubID,
	const FStoryFactValue& Value,
	const FName SourceNodeID,
	UObject* SubjectAsset = nullptr)
{
	if (!Test.TestTrue(*FString::Printf(TEXT("History record %d exists"), Index), History.IsValidIndex(Index)))
	{
		return;
	}

	const FStoryFactRecord& Record = History[Index];
	Test.TestEqual(*FString::Printf(TEXT("History record %d has the expected fact type"), Index), Record.Key.Type, Type);
	Test.TestEqual(*FString::Printf(TEXT("History record %d has the expected source asset"), Index), Record.Key.SourceAsset.Get(), SourceAsset);
	Test.TestEqual(*FString::Printf(TEXT("History record %d has the expected subject asset"), Index), Record.Key.SubjectAsset.Get(), SubjectAsset);
	Test.TestEqual(*FString::Printf(TEXT("History record %d has the expected local ID"), Index), Record.Key.SubID, FName(SubID));
	Test.TestEqual(*FString::Printf(TEXT("History record %d has the expected value"), Index), Record.Value, Value);
	Test.TestEqual(*FString::Printf(TEXT("History record %d belongs to Day 1"), Index), Record.DayNumber, 1);
	Test.TestEqual(*FString::Printf(TEXT("History record %d names Day 1"), Index), Record.SourceEpisodeID, FName(TEXT("Day01")));
	Test.TestEqual(*FString::Printf(TEXT("History record %d names its producing node"), Index), Record.SourceNodeID, SourceNodeID);
	Test.TestEqual(*FString::Printf(TEXT("History record %d has a monotonic sequence"), Index), Record.Sequence, static_cast<int64>(Index + 1));
}

static void ExpectCompletedNode(
	FAutomationTestBase& Test,
	const TArray<FStoryFactRecord>& History,
	const int32 Index,
	FDay01Fixture& Fixture,
	const TCHAR* NodeID)
{
	ExpectHistoryRecord(
		Test,
		History,
		Index,
		EStoryFactType::NodeCompleted,
		Fixture.Day01,
		NodeID,
		FStoryFactValue::MakeBool(true),
		NodeID);
}

static void ExpectEpisodeExit(
	FAutomationTestBase& Test,
	const TArray<FStoryFactRecord>& History,
	const int32 Index,
	FDay01Fixture& Fixture,
	const TCHAR* ExitID,
	const TCHAR* NextEntryID,
	const FName SourceNodeID)
{
	ExpectHistoryRecord(
		Test,
		History,
		Index,
		EStoryFactType::EpisodeExit,
		Fixture.Day01,
		ExitID,
		FStoryFactValue::MakeName(NextEntryID),
		SourceNodeID,
		Fixture.Day02);
}

static bool HasFact(const UNarrativeRuntimeSubsystem& Runtime, const FStoryFactKey& Key, const FStoryFactValue& ExpectedValue)
{
	FStoryFactRecord Record;
	return Runtime.GetFactLedger().TryGetLatestFact(Key, Record) && Record.Value == ExpectedValue;
}

static void ExpectDuplicatePreservesCompletion(
	FAutomationTestBase& Test,
	FDay01Fixture& Fixture,
	const FNarrativeActionResult& FinalResult)
{
	const int32 HistoryCount = Fixture.Runtime->GetFactLedger().GetHistory().Num();
	const ENarrativeNodeRunState State = Fixture.Runtime->GetRunState();
	const FName ActiveNodeID = Fixture.Runtime->GetActiveNodeID();
	const FNarrativeEpisodeResult EpisodeResult = Fixture.Runtime->GetLastEpisodeResult();
	FText DuplicateError;
	Test.TestFalse(TEXT("A duplicate final callback is rejected"), Fixture.Runtime->CompleteAction(FinalResult, DuplicateError));
	Test.TestEqual(TEXT("A duplicate final callback preserves history size"), Fixture.Runtime->GetFactLedger().GetHistory().Num(), HistoryCount);
	Test.TestEqual(TEXT("A duplicate final callback preserves run state"), Fixture.Runtime->GetRunState(), State);
	Test.TestEqual(TEXT("A duplicate final callback preserves active node"), Fixture.Runtime->GetActiveNodeID(), ActiveNodeID);
	const FNarrativeEpisodeResult& AfterDuplicate = Fixture.Runtime->GetLastEpisodeResult();
	Test.TestEqual(TEXT("A duplicate final callback preserves result success"), AfterDuplicate.bSucceeded, EpisodeResult.bSucceeded);
	Test.TestEqual(TEXT("A duplicate final callback preserves result episode"), AfterDuplicate.CompletedEpisodeID, EpisodeResult.CompletedEpisodeID);
	Test.TestEqual(TEXT("A duplicate final callback preserves result exit"), AfterDuplicate.ExitID, EpisodeResult.ExitID);
	Test.TestEqual(TEXT("A duplicate final callback preserves result next episode"), AfterDuplicate.NextEpisode.Get(), EpisodeResult.NextEpisode.Get());
	Test.TestEqual(TEXT("A duplicate final callback preserves result next entry"), AfterDuplicate.NextEntryID, EpisodeResult.NextEntryID);
}

static void ExpectFreshRuntimeRestoresCompletion(
	FAutomationTestBase& Test,
	FDay01Fixture& Fixture,
	const TArray<FStoryFactRecord>& SavedHistory,
	const FName ExpectedNodeID,
	const FName ExpectedExitID,
	const FName ExpectedNextEntryID)
{
	UGameInstance* RestoredGameInstance = NewObject<UGameInstance>();
	UNarrativeRuntimeSubsystem* RestoredRuntime = NewObject<UNarrativeRuntimeSubsystem>(RestoredGameInstance);
	FText Error;
	Test.TestTrue(
		*FString::Printf(TEXT("A fresh runtime restores the %s outcome"), *ExpectedExitID.ToString()),
		RestoredRuntime->RestoreCompletedEpisodeFromHistory(Fixture.Campaign, SavedHistory, Error));
	Test.TestTrue(TEXT("A successful Day 1 restore has no error"), Error.IsEmpty());
	Test.TestEqual(TEXT("The restored Day 1 campaign is active"), RestoredRuntime->GetActiveCampaign(), Fixture.Campaign);
	Test.TestEqual(TEXT("The restored Day 1 episode is active"), RestoredRuntime->GetActiveEpisode(), Fixture.Day01);
	Test.TestEqual(TEXT("The restored Day 1 completion node is active"), RestoredRuntime->GetActiveNodeID(), ExpectedNodeID);
	Test.TestEqual(TEXT("The restored Day 1 state is completed"), RestoredRuntime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	const FNarrativeEpisodeResult& RestoredResult = RestoredRuntime->GetLastEpisodeResult();
	Test.TestTrue(TEXT("The restored Day 1 result succeeds"), RestoredResult.bSucceeded);
	Test.TestEqual(TEXT("The restored Day 1 result names Day01"), RestoredResult.CompletedEpisodeID, FName(TEXT("Day01")));
	Test.TestEqual(TEXT("The restored Day 1 result preserves its route exit"), RestoredResult.ExitID, ExpectedExitID);
	Test.TestEqual(TEXT("The restored Day 1 result resolves Day02 directly"), RestoredResult.NextEpisode.Get(), Fixture.Day02);
	Test.TestEqual(TEXT("The restored Day 1 result preserves its next entry"), RestoredResult.NextEntryID, ExpectedNextEntryID);

	const TArray<FStoryFactRecord>& RestoredHistory = RestoredRuntime->GetFactLedger().GetHistory();
	Test.TestEqual(TEXT("The fresh runtime restores the exact Day 1 history size"), RestoredHistory.Num(), SavedHistory.Num());
	for (int32 Index = 0; Index < RestoredHistory.Num() && Index < SavedHistory.Num(); ++Index)
	{
		const FString Prefix = FString::Printf(TEXT("Fresh runtime history record %d"), Index);
		Test.TestEqual(*(Prefix + TEXT(" key")), RestoredHistory[Index].Key, SavedHistory[Index].Key);
		Test.TestEqual(*(Prefix + TEXT(" value")), RestoredHistory[Index].Value, SavedHistory[Index].Value);
		Test.TestEqual(*(Prefix + TEXT(" day")), RestoredHistory[Index].DayNumber, SavedHistory[Index].DayNumber);
		Test.TestEqual(*(Prefix + TEXT(" episode")), RestoredHistory[Index].SourceEpisodeID, SavedHistory[Index].SourceEpisodeID);
		Test.TestEqual(*(Prefix + TEXT(" node")), RestoredHistory[Index].SourceNodeID, SavedHistory[Index].SourceNodeID);
		Test.TestEqual(*(Prefix + TEXT(" sequence")), RestoredHistory[Index].Sequence, SavedHistory[Index].Sequence);
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeDay01BranchTest,
	"Dispatch.Narrative.Day01",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeDay01BranchTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeDay01BranchTests;

	FDay01Fixture TruthBeforeMove = BuildFixture();
	FDay01Fixture Truth = MoveTemp(TruthBeforeMove);
	const FStoryFactKey TruthChoiceKey = FactKey(EStoryFactType::DialogueChoice, Truth.ResponseContent, TEXT("Response"));
	const FStoryFactKey TruthCommissionKey = FactKey(EStoryFactType::CommissionOutcome, Truth.CommissionContent, TEXT("Case"));
	const FStoryFactKey TruthLeadKey = FactKey(EStoryFactType::LeadUnlocked, Truth.CommissionContent, TEXT("Lead"));
	const FStoryFactKey TruthWritingKey = FactKey(EStoryFactType::WritingOption, Truth.WritingContent, TEXT("Report"));
	const FStoryFactKey TruthEndingKey = FactKey(EStoryFactType::StoryValue, Truth.Day01, TEXT("Ending.Truthful"));
	FText Error;
	TestTrue(TEXT("The truthful Day 1 campaign starts"), Truth.Runtime->StartCampaign(Truth.Campaign, Error));
	CompleteRequest(*this, Truth, TEXT("PresentLetter"), ENarrativeActionType::PresentLetter, {});
	CompleteRequest(*this, Truth, TEXT("StartDialogue"), ENarrativeActionType::StartDialogue, {});
	CompleteRequest(
		*this,
		Truth,
		TEXT("ChooseResponse"),
		ENarrativeActionType::StartDialogue,
		{ ProducedFact(TruthChoiceKey, FStoryFactValue::MakeName(TEXT("Truth")), TEXT("ChooseResponse")) });
	CompleteRequest(
		*this,
		Truth,
		TEXT("CommissionTruth"),
		ENarrativeActionType::OpenCommission,
		{
			ProducedFact(TruthCommissionKey, FStoryFactValue::MakeName(TEXT("PartialSuccess")), TEXT("CommissionTruth")),
			ProducedFact(TruthLeadKey, FStoryFactValue::MakeName(TEXT("DocumentTampered")), TEXT("CommissionTruth"))
		});
	CompleteRequest(*this, Truth, TEXT("OpenWriting"), ENarrativeActionType::OpenWriting, {});
	FNarrativeActionRequest TruthFinalRequest;
	FNarrativeActionResult TruthFinalResult;
	CompleteRequest(
		*this,
		Truth,
		TEXT("WriteTruth"),
		ENarrativeActionType::OpenWriting,
		{ ProducedFact(TruthWritingKey, FStoryFactValue::MakeName(TEXT("Truthful")), TEXT("WriteTruth")) },
		&TruthFinalRequest,
		&TruthFinalResult);
	TestTrue(TEXT("The truthful route saved a valid final request"), TruthFinalRequest.RequestID.IsValid());
	TestEqual(TEXT("The truthful route completes Day 1"), Truth.Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	TestEqual(TEXT("The truthful route finishes at its completion node"), Truth.Runtime->GetActiveNodeID(), FName(TEXT("CompleteDayTruth")));
	TestTrue(TEXT("The truthful route records the dialogue choice"), HasFact(*Truth.Runtime, TruthChoiceKey, FStoryFactValue::MakeName(TEXT("Truth"))));
	TestTrue(TEXT("The truthful route records the partial commission outcome"), HasFact(*Truth.Runtime, TruthCommissionKey, FStoryFactValue::MakeName(TEXT("PartialSuccess"))));
	TestTrue(TEXT("The truthful route unlocks the tampered-document lead"), HasFact(*Truth.Runtime, TruthLeadKey, FStoryFactValue::MakeName(TEXT("DocumentTampered"))));
	TestTrue(TEXT("The truthful route records the truthful writing option"), HasFact(*Truth.Runtime, TruthWritingKey, FStoryFactValue::MakeName(TEXT("Truthful"))));
	TestTrue(TEXT("The truthful route records its ending value"), HasFact(*Truth.Runtime, TruthEndingKey, FStoryFactValue::MakeInteger(1)));
	const FNarrativeEpisodeResult& TruthResult = Truth.Runtime->GetLastEpisodeResult();
	TestTrue(TEXT("The truthful route reports a successful episode result"), TruthResult.bSucceeded);
	TestEqual(TEXT("The truthful route reports the Day 1 episode"), TruthResult.CompletedEpisodeID, FName(TEXT("Day01")));
	TestEqual(TEXT("The truthful route reports the truth exit"), TruthResult.ExitID, FName(TEXT("TruthExit")));
	TestEqual(TEXT("The truthful route points to the transient Day 2 episode"), TruthResult.NextEpisode.Get(), Truth.Day02);
	TestEqual(TEXT("The truthful route points to InvestigateRecords"), TruthResult.NextEntryID, FName(TEXT("InvestigateRecords")));
	const TArray<FStoryFactRecord> TruthHistory = Truth.Runtime->GetFactLedger().GetHistory();
	TestEqual(TEXT("The truthful route writes its complete fact history"), TruthHistory.Num(), 14);
	ExpectCompletedNode(*this, TruthHistory, 0, Truth, TEXT("Start"));
	ExpectCompletedNode(*this, TruthHistory, 1, Truth, TEXT("PresentLetter"));
	ExpectCompletedNode(*this, TruthHistory, 2, Truth, TEXT("StartDialogue"));
	ExpectHistoryRecord(*this, TruthHistory, 3, EStoryFactType::DialogueChoice, Truth.ResponseContent, TEXT("Response"), FStoryFactValue::MakeName(TEXT("Truth")), TEXT("ChooseResponse"));
	ExpectCompletedNode(*this, TruthHistory, 4, Truth, TEXT("ChooseResponse"));
	ExpectHistoryRecord(*this, TruthHistory, 5, EStoryFactType::CommissionOutcome, Truth.CommissionContent, TEXT("Case"), FStoryFactValue::MakeName(TEXT("PartialSuccess")), TEXT("CommissionTruth"));
	ExpectHistoryRecord(*this, TruthHistory, 6, EStoryFactType::LeadUnlocked, Truth.CommissionContent, TEXT("Lead"), FStoryFactValue::MakeName(TEXT("DocumentTampered")), TEXT("CommissionTruth"));
	ExpectCompletedNode(*this, TruthHistory, 7, Truth, TEXT("CommissionTruth"));
	ExpectCompletedNode(*this, TruthHistory, 8, Truth, TEXT("OpenWriting"));
	ExpectHistoryRecord(*this, TruthHistory, 9, EStoryFactType::WritingOption, Truth.WritingContent, TEXT("Report"), FStoryFactValue::MakeName(TEXT("Truthful")), TEXT("WriteTruth"));
	ExpectCompletedNode(*this, TruthHistory, 10, Truth, TEXT("WriteTruth"));
	ExpectCompletedNode(*this, TruthHistory, 11, Truth, TEXT("CompleteDayTruth"));
	ExpectHistoryRecord(*this, TruthHistory, 12, EStoryFactType::StoryValue, Truth.Day01, TEXT("Ending.Truthful"), FStoryFactValue::MakeInteger(1), TEXT("CompleteDayTruth"));
	ExpectEpisodeExit(*this, TruthHistory, 13, Truth, TEXT("TruthExit"), TEXT("InvestigateRecords"), TEXT("CompleteDayTruth"));
	ExpectFreshRuntimeRestoresCompletion(
		*this,
		Truth,
		TruthHistory,
		TEXT("CompleteDayTruth"),
		TEXT("TruthExit"),
		TEXT("InvestigateRecords"));
	ExpectDuplicatePreservesCompletion(*this, Truth, TruthFinalResult);

	FDay01Fixture Official = BuildFixture();
	const FStoryFactKey OfficialChoiceKey = FactKey(EStoryFactType::DialogueChoice, Official.ResponseContent, TEXT("Response"));
	const FStoryFactKey OfficialCommissionKey = FactKey(EStoryFactType::CommissionOutcome, Official.CommissionContent, TEXT("Case"));
	const FStoryFactKey OfficialLeadKey = FactKey(EStoryFactType::LeadUnlocked, Official.CommissionContent, TEXT("Lead"));
	const FStoryFactKey OfficialWritingKey = FactKey(EStoryFactType::WritingOption, Official.WritingContent, TEXT("Report"));
	const FStoryFactKey OfficialEndingKey = FactKey(EStoryFactType::StoryValue, Official.Day01, TEXT("Ending.Official"));
	TestTrue(TEXT("The official Day 1 campaign starts in an independent fixture"), Official.Runtime->StartCampaign(Official.Campaign, Error));
	CompleteRequest(*this, Official, TEXT("PresentLetter"), ENarrativeActionType::PresentLetter, {});
	CompleteRequest(*this, Official, TEXT("StartDialogue"), ENarrativeActionType::StartDialogue, {});
	CompleteRequest(
		*this,
		Official,
		TEXT("ChooseResponse"),
		ENarrativeActionType::StartDialogue,
		{ ProducedFact(OfficialChoiceKey, FStoryFactValue::MakeName(TEXT("Conceal")), TEXT("ChooseResponse")) });
	CompleteRequest(
		*this,
		Official,
		TEXT("CommissionOfficial"),
		ENarrativeActionType::OpenCommission,
		{ ProducedFact(OfficialCommissionKey, FStoryFactValue::MakeName(TEXT("Failure")), TEXT("CommissionOfficial")) });
	CompleteRequest(*this, Official, TEXT("OpenWriting"), ENarrativeActionType::OpenWriting, {});
	FNarrativeActionRequest OfficialFinalRequest;
	FNarrativeActionResult OfficialFinalResult;
	CompleteRequest(
		*this,
		Official,
		TEXT("WriteOfficial"),
		ENarrativeActionType::OpenWriting,
		{ ProducedFact(OfficialWritingKey, FStoryFactValue::MakeName(TEXT("Official")), TEXT("WriteOfficial")) },
		&OfficialFinalRequest,
		&OfficialFinalResult);
	TestTrue(TEXT("The official route saved a valid final request"), OfficialFinalRequest.RequestID.IsValid());
	TestEqual(TEXT("The official route completes Day 1"), Official.Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	TestEqual(TEXT("The official route finishes at its completion node"), Official.Runtime->GetActiveNodeID(), FName(TEXT("CompleteDayOfficial")));
	TestTrue(TEXT("The official route records the concealment choice"), HasFact(*Official.Runtime, OfficialChoiceKey, FStoryFactValue::MakeName(TEXT("Conceal"))));
	TestTrue(TEXT("The official route records the failed commission outcome"), HasFact(*Official.Runtime, OfficialCommissionKey, FStoryFactValue::MakeName(TEXT("Failure"))));
	TestFalse(TEXT("The official route never unlocks the tampered-document lead"), Official.Runtime->GetFactLedger().HasFact(OfficialLeadKey));
	TestTrue(TEXT("The official route records the official writing option"), HasFact(*Official.Runtime, OfficialWritingKey, FStoryFactValue::MakeName(TEXT("Official"))));
	TestTrue(TEXT("The official route records its ending value"), HasFact(*Official.Runtime, OfficialEndingKey, FStoryFactValue::MakeInteger(1)));
	const FNarrativeEpisodeResult& OfficialResult = Official.Runtime->GetLastEpisodeResult();
	TestTrue(TEXT("The official route reports a successful episode result"), OfficialResult.bSucceeded);
	TestEqual(TEXT("The official route reports the Day 1 episode"), OfficialResult.CompletedEpisodeID, FName(TEXT("Day01")));
	TestEqual(TEXT("The official route reports the official exit"), OfficialResult.ExitID, FName(TEXT("OfficialExit")));
	TestEqual(TEXT("The official route points to the transient Day 2 episode"), OfficialResult.NextEpisode.Get(), Official.Day02);
	TestEqual(TEXT("The official route points to RecordKeeperMissing"), OfficialResult.NextEntryID, FName(TEXT("RecordKeeperMissing")));
	const TArray<FStoryFactRecord> OfficialHistory = Official.Runtime->GetFactLedger().GetHistory();
	TestEqual(TEXT("The official route writes its complete fact history"), OfficialHistory.Num(), 13);
	ExpectCompletedNode(*this, OfficialHistory, 0, Official, TEXT("Start"));
	ExpectCompletedNode(*this, OfficialHistory, 1, Official, TEXT("PresentLetter"));
	ExpectCompletedNode(*this, OfficialHistory, 2, Official, TEXT("StartDialogue"));
	ExpectHistoryRecord(*this, OfficialHistory, 3, EStoryFactType::DialogueChoice, Official.ResponseContent, TEXT("Response"), FStoryFactValue::MakeName(TEXT("Conceal")), TEXT("ChooseResponse"));
	ExpectCompletedNode(*this, OfficialHistory, 4, Official, TEXT("ChooseResponse"));
	ExpectHistoryRecord(*this, OfficialHistory, 5, EStoryFactType::CommissionOutcome, Official.CommissionContent, TEXT("Case"), FStoryFactValue::MakeName(TEXT("Failure")), TEXT("CommissionOfficial"));
	ExpectCompletedNode(*this, OfficialHistory, 6, Official, TEXT("CommissionOfficial"));
	ExpectCompletedNode(*this, OfficialHistory, 7, Official, TEXT("OpenWriting"));
	ExpectHistoryRecord(*this, OfficialHistory, 8, EStoryFactType::WritingOption, Official.WritingContent, TEXT("Report"), FStoryFactValue::MakeName(TEXT("Official")), TEXT("WriteOfficial"));
	ExpectCompletedNode(*this, OfficialHistory, 9, Official, TEXT("WriteOfficial"));
	ExpectCompletedNode(*this, OfficialHistory, 10, Official, TEXT("CompleteDayOfficial"));
	ExpectHistoryRecord(*this, OfficialHistory, 11, EStoryFactType::StoryValue, Official.Day01, TEXT("Ending.Official"), FStoryFactValue::MakeInteger(1), TEXT("CompleteDayOfficial"));
	ExpectEpisodeExit(*this, OfficialHistory, 12, Official, TEXT("OfficialExit"), TEXT("RecordKeeperMissing"), TEXT("CompleteDayOfficial"));
	TestNotEqual(TEXT("The two route histories differ"), TruthHistory.Num(), OfficialHistory.Num());
	ExpectFreshRuntimeRestoresCompletion(
		*this,
		Official,
		OfficialHistory,
		TEXT("CompleteDayOfficial"),
		TEXT("OfficialExit"),
		TEXT("RecordKeeperMissing"));
	ExpectDuplicatePreservesCompletion(*this, Official, OfficialFinalResult);

	return true;
}

#endif
