#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Story/Narrative/NarrativeFactLedger.h"
#include "Story/Narrative/NarrativeRuleEvaluator.h"

namespace Dispatch::NarrativeRuleEvaluatorTests
{
static FStoryFactKey MakeKey(const TCHAR* SubID)
{
	FStoryFactKey Key;
	Key.Type = EStoryFactType::StoryValue;
	Key.SourceAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Test/DA_Narrative.DA_Narrative")));
	Key.SubjectAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Test/DA_Subject.DA_Subject")));
	Key.SubID = SubID;
	return Key;
}

static void RecordFact(FNarrativeFactLedger& Ledger, const FStoryFactKey& Key, const FStoryFactValue& Value)
{
	FStoryFactRecord Record;
	Record.Key = Key;
	Record.Value = Value;
	Ledger.RecordFact(Record);
}

static FNarrativeCondition Condition(
	const FStoryFactKey& Key,
	const ENarrativeComparison Comparison,
	const FStoryFactValue& ExpectedValue = FStoryFactValue())
{
	FNarrativeCondition Result;
	Result.Key = Key;
	Result.Comparison = Comparison;
	Result.ExpectedValue = ExpectedValue;
	return Result;
}

static FNarrativeTransitionDefinition Transition(
	const TCHAR* ID,
	const int32 Priority,
	const bool bDefault = false)
{
	FNarrativeTransitionDefinition Result;
	Result.TransitionID = ID;
	Result.NextNodeID = ID;
	Result.Priority = Priority;
	Result.bDefault = bDefault;
	return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeRuleEvaluatorConditionTest,
	"Dispatch.Narrative.Rules.Conditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeRuleEvaluatorConditionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuleEvaluatorTests;

	FNarrativeFactLedger Ledger;
	const FStoryFactKey BoolKey = MakeKey(TEXT("Bool"));
	const FStoryFactKey NameKey = MakeKey(TEXT("Name"));
	const FStoryFactKey IntegerKey = MakeKey(TEXT("Integer"));
	const FStoryFactKey MissingKey = MakeKey(TEXT("Missing"));
	RecordFact(Ledger, BoolKey, FStoryFactValue::MakeBool(true));
	RecordFact(Ledger, NameKey, FStoryFactValue::MakeName(TEXT("Accepted")));
	RecordFact(Ledger, IntegerKey, FStoryFactValue::MakeInteger(5));

	TestTrue(TEXT("Exists matches a recorded fact"), FNarrativeRuleEvaluator::Matches(Condition(BoolKey, ENarrativeComparison::Exists), Ledger));
	TestTrue(TEXT("NotExists matches an absent fact"), FNarrativeRuleEvaluator::Matches(Condition(MissingKey, ENarrativeComparison::NotExists), Ledger));
	TestTrue(TEXT("Boolean equality matches the same value"), FNarrativeRuleEvaluator::Matches(Condition(BoolKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeBool(true)), Ledger));
	TestTrue(TEXT("Name equality matches the same name"), FNarrativeRuleEvaluator::Matches(Condition(NameKey, ENarrativeComparison::NameEquals, FStoryFactValue::MakeName(TEXT("Accepted"))), Ledger));
	TestTrue(TEXT("Integer equality matches the same value"), FNarrativeRuleEvaluator::Matches(Condition(IntegerKey, ENarrativeComparison::IntegerEquals, FStoryFactValue::MakeInteger(5)), Ledger));
	TestTrue(TEXT("Integer greater matches a lower expected value"), FNarrativeRuleEvaluator::Matches(Condition(IntegerKey, ENarrativeComparison::IntegerGreater, FStoryFactValue::MakeInteger(4)), Ledger));
	TestTrue(TEXT("Integer greater-or-equal matches an equal value"), FNarrativeRuleEvaluator::Matches(Condition(IntegerKey, ENarrativeComparison::IntegerGreaterOrEqual, FStoryFactValue::MakeInteger(5)), Ledger));
	TestTrue(TEXT("Integer less matches a higher expected value"), FNarrativeRuleEvaluator::Matches(Condition(IntegerKey, ENarrativeComparison::IntegerLess, FStoryFactValue::MakeInteger(6)), Ledger));
	TestTrue(TEXT("Integer less-or-equal matches an equal value"), FNarrativeRuleEvaluator::Matches(Condition(IntegerKey, ENarrativeComparison::IntegerLessOrEqual, FStoryFactValue::MakeInteger(5)), Ledger));

	TestFalse(TEXT("Boolean equality rejects a differently typed expected value"), FNarrativeRuleEvaluator::Matches(Condition(BoolKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeInteger(1)), Ledger));
	TestFalse(TEXT("Name equality rejects a differently typed expected value"), FNarrativeRuleEvaluator::Matches(Condition(NameKey, ENarrativeComparison::NameEquals, FStoryFactValue::MakeBool(true)), Ledger));
	TestFalse(TEXT("Integer comparisons reject differently typed expected values"), FNarrativeRuleEvaluator::Matches(Condition(IntegerKey, ENarrativeComparison::IntegerGreater, FStoryFactValue::MakeBool(true)), Ledger));
	TestFalse(TEXT("Exists rejects an absent fact"), FNarrativeRuleEvaluator::Matches(Condition(MissingKey, ENarrativeComparison::Exists), Ledger));
	TestFalse(TEXT("NotExists rejects a recorded fact"), FNarrativeRuleEvaluator::Matches(Condition(BoolKey, ENarrativeComparison::NotExists), Ledger));

	FNarrativeCondition InvertedCondition = Condition(BoolKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeBool(true));
	InvertedCondition.bInvert = true;
	TestFalse(TEXT("Invert reverses a satisfied condition"), FNarrativeRuleEvaluator::Matches(InvertedCondition, Ledger));
	InvertedCondition = Condition(BoolKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeBool(false));
	InvertedCondition.bInvert = true;
	TestTrue(TEXT("Invert reverses an unsatisfied condition"), FNarrativeRuleEvaluator::Matches(InvertedCondition, Ledger));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeRuleEvaluatorAlternativeTest,
	"Dispatch.Narrative.Rules.Alternatives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeRuleEvaluatorAlternativeTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuleEvaluatorTests;

	FNarrativeFactLedger Ledger;
	const FStoryFactKey BoolKey = MakeKey(TEXT("Bool"));
	const FStoryFactKey IntegerKey = MakeKey(TEXT("Integer"));
	RecordFact(Ledger, BoolKey, FStoryFactValue::MakeBool(true));
	RecordFact(Ledger, IntegerKey, FStoryFactValue::MakeInteger(3));

	FNarrativeConditionSet AllMustMatch;
	AllMustMatch.AllConditions = {
		Condition(BoolKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeBool(true)),
		Condition(IntegerKey, ENarrativeComparison::IntegerGreater, FStoryFactValue::MakeInteger(5))
	};
	TestFalse(TEXT("A condition set rejects when one condition fails"), FNarrativeRuleEvaluator::MatchesAnySet({ AllMustMatch }, Ledger));

	FNarrativeConditionSet SatisfiedAlternative;
	SatisfiedAlternative.AllConditions.Add(Condition(IntegerKey, ENarrativeComparison::IntegerLessOrEqual, FStoryFactValue::MakeInteger(3)));
	TestTrue(TEXT("Alternatives match when any complete condition set matches"), FNarrativeRuleEvaluator::MatchesAnySet({ AllMustMatch, SatisfiedAlternative }, Ledger));

	FNarrativeConditionSet EmptySet;
	TestTrue(TEXT("An empty condition set matches"), FNarrativeRuleEvaluator::MatchesAnySet({ EmptySet }, Ledger));
	TestFalse(TEXT("No condition alternatives do not themselves match"), FNarrativeRuleEvaluator::MatchesAnySet({}, Ledger));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeRuleEvaluatorTransitionTest,
	"Dispatch.Narrative.Rules.Transitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeRuleEvaluatorTransitionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuleEvaluatorTests;

	FNarrativeFactLedger Ledger;
	const FStoryFactKey GateKey = MakeKey(TEXT("Gate"));
	RecordFact(Ledger, GateKey, FStoryFactValue::MakeBool(true));
	FNarrativeConditionSet GateOpen;
	GateOpen.AllConditions.Add(Condition(GateKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeBool(true)));

	FNarrativeTransitionDefinition Low = Transition(TEXT("Low"), 10);
	Low.ConditionAlternatives.Add(GateOpen);
	FNarrativeTransitionDefinition High = Transition(TEXT("High"), 20);
	High.ConditionAlternatives.Add(GateOpen);
	FNarrativeTransitionDefinition Default = Transition(TEXT("Default"), 100, true);
	TArray<FNarrativeTransitionDefinition> Transitions = { Low, High, Default };
	const FNarrativeTransitionDefinition* Selected = FNarrativeRuleEvaluator::SelectTransition(Transitions, Ledger);
	TestNotNull(TEXT("A transition is selected when a non-default transition matches"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("The highest-priority non-default transition wins"), Selected->TransitionID, FName(TEXT("High")));
	}

	FNarrativeTransitionDefinition FirstTie = Transition(TEXT("FirstTie"), 20);
	FirstTie.ConditionAlternatives.Add(GateOpen);
	FNarrativeTransitionDefinition SecondTie = Transition(TEXT("SecondTie"), 20);
	SecondTie.ConditionAlternatives.Add(GateOpen);
	Transitions = { FirstTie, SecondTie };
	Selected = FNarrativeRuleEvaluator::SelectTransition(Transitions, Ledger);
	TestNotNull(TEXT("A tied transition is selected"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("Equal priority preserves original transition order"), Selected->TransitionID, FName(TEXT("FirstTie")));
	}

	FNarrativeTransitionDefinition Unmatched = Transition(TEXT("Unmatched"), 50);
	FNarrativeConditionSet GateClosed;
	GateClosed.AllConditions.Add(Condition(GateKey, ENarrativeComparison::BoolEquals, FStoryFactValue::MakeBool(false)));
	Unmatched.ConditionAlternatives.Add(GateClosed);
	Transitions = { Unmatched, Default };
	Selected = FNarrativeRuleEvaluator::SelectTransition(Transitions, Ledger);
	TestNotNull(TEXT("The default transition is selected when no non-default transition matches"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("The selected fallback is the default transition"), Selected->TransitionID, FName(TEXT("Default")));
	}

	FNarrativeTransitionDefinition OtherDefault = Transition(TEXT("OtherDefault"), 200, true);
	Transitions = { High, Default, OtherDefault };
	Selected = FNarrativeRuleEvaluator::SelectTransition(Transitions, Ledger);
	TestNotNull(TEXT("A matching normal transition wins despite duplicate defaults"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("Duplicate defaults do not override a matching normal transition"), Selected->TransitionID, FName(TEXT("High")));
	}

	Transitions = { Unmatched, Default, OtherDefault };
	Selected = FNarrativeRuleEvaluator::SelectTransition(Transitions, Ledger);
	TestNull(TEXT("Duplicate defaults invalidate fallback when no normal transition matches"), Selected);

	Transitions = { Unmatched };
	Selected = FNarrativeRuleEvaluator::SelectTransition(Transitions, Ledger);
	TestNull(TEXT("No selected transition reports failure when nothing matches and no default exists"), Selected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeRuleEvaluatorEffectTest,
	"Dispatch.Narrative.Rules.Effects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeRuleEvaluatorEffectTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeRuleEvaluatorTests;

	FNarrativeFactLedger Ledger;
	const FStoryFactKey SetKey = MakeKey(TEXT("Set"));
	const FStoryFactKey CounterKey = MakeKey(TEXT("Counter"));
	RecordFact(Ledger, CounterKey, FStoryFactValue::MakeInteger(2));

	FNarrativeEffect SetEffect;
	SetEffect.EffectType = ENarrativeEffectType::SetFact;
	SetEffect.Key = SetKey;
	SetEffect.Value = FStoryFactValue::MakeName(TEXT("Completed"));
	FNarrativeEffect AddEffect;
	AddEffect.EffectType = ENarrativeEffectType::AddIntegerFact;
	AddEffect.Key = CounterKey;
	AddEffect.Value = FStoryFactValue::MakeInteger(3);

	TestTrue(TEXT("Applying valid effects succeeds"), FNarrativeRuleEvaluator::ApplyEffects({ SetEffect, AddEffect }, 7, TEXT("Episode_07"), TEXT("Node_Result"), Ledger));
	FStoryFactRecord LatestRecord;
	TestTrue(TEXT("Set effect records a fact in the ledger"), Ledger.TryGetLatestFact(SetKey, LatestRecord));
	TestEqual(TEXT("Set effect preserves its value"), LatestRecord.Value, FStoryFactValue::MakeName(TEXT("Completed")));
	TestEqual(TEXT("Set effect records the supplied day"), LatestRecord.DayNumber, 7);
	TestEqual(TEXT("Set effect records the supplied episode"), LatestRecord.SourceEpisodeID, FName(TEXT("Episode_07")));
	TestEqual(TEXT("Set effect records the supplied node"), LatestRecord.SourceNodeID, FName(TEXT("Node_Result")));
	TestTrue(TEXT("Add-integer effect records a fact in the ledger"), Ledger.TryGetLatestFact(CounterKey, LatestRecord));
	TestEqual(TEXT("Add-integer effect adds to the latest integer value"), LatestRecord.Value, FStoryFactValue::MakeInteger(5));

	const int32 HistoryBeforeNoChange = Ledger.GetHistory().Num();
	TestTrue(
		TEXT("An identical SetFact effect is a successful no-op"),
		FNarrativeRuleEvaluator::ApplyEffects({ SetEffect }, 7, TEXT("Episode_07"), TEXT("Node_Result"), Ledger));
	TestEqual(TEXT("A successful no-op effect adds no history"), Ledger.GetHistory().Num(), HistoryBeforeNoChange);

	FNarrativeEffect LaterInvalidEffect;
	LaterInvalidEffect.EffectType = ENarrativeEffectType::SetFact;
	LaterInvalidEffect.Value = FStoryFactValue::MakeBool(true);
	const FStoryFactKey TransactionKey = MakeKey(TEXT("Transaction"));
	FNarrativeEffect EarlierValidEffect;
	EarlierValidEffect.Key = TransactionKey;
	EarlierValidEffect.Value = FStoryFactValue::MakeInteger(9);
	const int32 HistoryBeforeRejectedBatch = Ledger.GetHistory().Num();
	TestFalse(
		TEXT("A later malformed authored effect rejects the whole batch"),
		FNarrativeRuleEvaluator::ApplyEffects(
			{ EarlierValidEffect, LaterInvalidEffect },
			7,
			TEXT("Episode_07"),
			TEXT("Node_Result"),
			Ledger));
	TestFalse(TEXT("A rejected authored-effect batch commits no earlier fact"), Ledger.HasFact(TransactionKey));
	TestEqual(TEXT("A rejected authored-effect batch preserves history"), Ledger.GetHistory().Num(), HistoryBeforeRejectedBatch);

	FNarrativeEffect RuntimeOwnedEffect = EarlierValidEffect;
	RuntimeOwnedEffect.Key.Type = EStoryFactType::NodeCompleted;
	TestFalse(
		TEXT("Authored effects cannot write runtime-owned NodeCompleted facts"),
		FNarrativeRuleEvaluator::ApplyEffects({ RuntimeOwnedEffect }, 7, TEXT("Episode_07"), TEXT("Node_Result"), Ledger));
	RuntimeOwnedEffect.Key.Type = EStoryFactType::EpisodeExit;
	TestFalse(
		TEXT("Authored effects cannot write runtime-owned EpisodeExit facts"),
		FNarrativeRuleEvaluator::ApplyEffects({ RuntimeOwnedEffect }, 7, TEXT("Episode_07"), TEXT("Node_Result"), Ledger));
	return true;
}

#endif
