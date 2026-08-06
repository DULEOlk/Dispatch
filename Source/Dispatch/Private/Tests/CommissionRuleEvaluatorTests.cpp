#if WITH_DEV_AUTOMATION_TESTS

#include "Commission/CommissionRuleEvaluator.h"
#include "GameplayTagContainer.h"
#include "Misc/AutomationTest.h"

namespace Dispatch::CommissionEvaluatorTests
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

FCommissionRuleSetRow BaseRuleSet()
{
	FCommissionRuleSetRow RuleSet;
	RuleSet.QuestID = TEXT("Quest.Evaluator");
	RuleSet.MaxPreparationSlots = 3;
	RuleSet.AllowedPreparationTypes = {
		ECommissionPreparationType::Item,
		ECommissionPreparationType::Clue,
		ECommissionPreparationType::Evidence
	};
	RuleSet.DefaultOutcomeID = TEXT("Outcome.Default");
	RuleSet.Branches.Add(Branch(TEXT("Outcome.Default"), 0));
	return RuleSet;
}

FCommissionEvaluationContext BaseContext()
{
	FCommissionEvaluationContext Context;
	Context.CommissionID = TEXT("Quest.Evaluator");
	Context.NPCID = TEXT("NPC.Mara");
	Context.TrustLevel = ENPCTrustLevel::Friendly;
	Context.BodyState = ENPCBodyState::Healthy;
	return Context;
}

FName EvaluateOutcome(
	FAutomationTestBase& Test,
	const FCommissionRuleSetRow& RuleSet,
	const FCommissionEvaluationContext& Context,
	const TCHAR* Label)
{
	FCommissionEvaluation Evaluation;
	FString Error;
	Test.TestTrue(Label, FCommissionRuleEvaluator::Evaluate(RuleSet, Context, Evaluation, Error));
	Test.TestTrue(FString::Printf(TEXT("%s leaves no error"), Label), Error.IsEmpty());
	return Evaluation.OutcomeID;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionEvaluatorPreparationTest,
	"Dispatch.Commission.Evaluator.Preparations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionEvaluatorPreparationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionEvaluatorTests;
	FCommissionRuleSetRow RuleSet = BaseRuleSet();
	RuleSet.Branches[0].Priority = 1000;
	FCommissionBranchRule Prepared = Branch(TEXT("Outcome.Prepared"), 100);
	Prepared.Conditions.RequiredPreparations.Add(Prep(ECommissionPreparationType::Item, TEXT("Item.Rope")));
	Prepared.Conditions.AnyPreparations = {
		Prep(ECommissionPreparationType::Clue, TEXT("Clue.Map")),
		Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal"))
	};
	Prepared.Conditions.ForbiddenPreparations.Add(Prep(ECommissionPreparationType::Item, TEXT("Item.NoiseMaker")));
	RuleSet.Branches.Add(Prepared);

	FCommissionEvaluationContext Context = BaseContext();
	TestEqual(TEXT("No preparation uses default"), EvaluateOutcome(*this, RuleSet, Context, TEXT("Default evaluation")), FName(TEXT("Outcome.Default")));

	Context.Preparations.Add(Prep(ECommissionPreparationType::Item, TEXT("Item.Rope")));
	TestEqual(TEXT("Required without Any still uses default"), EvaluateOutcome(*this, RuleSet, Context, TEXT("Required-only evaluation")), FName(TEXT("Outcome.Default")));

	Context.Preparations.Add(Prep(ECommissionPreparationType::Evidence, TEXT("Evidence.Seal")));
	TestEqual(TEXT("Required plus any-one selects branch"), EvaluateOutcome(*this, RuleSet, Context, TEXT("Prepared evaluation")), FName(TEXT("Outcome.Prepared")));

	Context.Preparations.Add(Prep(ECommissionPreparationType::Item, TEXT("Item.NoiseMaker")));
	TestEqual(TEXT("Forbidden preparation rejects branch"), EvaluateOutcome(*this, RuleSet, Context, TEXT("Forbidden evaluation")), FName(TEXT("Outcome.Default")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionEvaluatorNPCWorldTest,
	"Dispatch.Commission.Evaluator.NPCAndWorld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionEvaluatorNPCWorldTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionEvaluatorTests;
	const FGameplayTag RequiredTag = FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.DayStarted"), false);
	const FGameplayTag ForbiddenTag = FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.DayEnding"), false);

	FCommissionRuleSetRow RuleSet = BaseRuleSet();
	FCommissionBranchRule Specialized = Branch(TEXT("Outcome.Specialized"), 100);
	Specialized.Conditions.AllowedNPCIDs.Add(TEXT("NPC.Mara"));
	Specialized.Conditions.ForbiddenNPCIDs.Add(TEXT("NPC.Holt"));
	Specialized.Conditions.RequiredNPCTags.AddTag(RequiredTag);
	Specialized.Conditions.ForbiddenNPCTags.AddTag(ForbiddenTag);
	Specialized.Conditions.RequiredClueIDs.Add(TEXT("Clue.Route"));
	Specialized.Conditions.RequiredWorldTags.AddTag(RequiredTag);
	Specialized.Conditions.ForbiddenWorldTags.AddTag(ForbiddenTag);
	Specialized.Conditions.bUseMinimumTrustLevel = true;
	Specialized.Conditions.MinimumTrustLevel = ENPCTrustLevel::Friendly;
	Specialized.Conditions.bUseRequiredBodyState = true;
	Specialized.Conditions.RequiredBodyState = ENPCBodyState::Healthy;
	RuleSet.Branches.Add(Specialized);

	FCommissionEvaluationContext Context = BaseContext();
	Context.NPCTags.AddTag(RequiredTag);
	Context.ClueIDs.Add(TEXT("Clue.Route"));
	Context.WorldTags.AddTag(RequiredTag);
	TestEqual(TEXT("All NPC/world conditions select branch"), EvaluateOutcome(*this, RuleSet, Context, TEXT("Full context evaluation")), FName(TEXT("Outcome.Specialized")));

	FCommissionEvaluationContext WrongNPC = Context;
	WrongNPC.NPCID = TEXT("NPC.Holt");
	TestEqual(TEXT("Forbidden exact NPC rejects branch"), EvaluateOutcome(*this, RuleSet, WrongNPC, TEXT("Wrong NPC evaluation")), FName(TEXT("Outcome.Default")));

	FCommissionEvaluationContext LowTrust = Context;
	LowTrust.TrustLevel = ENPCTrustLevel::Neutral;
	TestEqual(TEXT("Trust below minimum rejects branch"), EvaluateOutcome(*this, RuleSet, LowTrust, TEXT("Low trust evaluation")), FName(TEXT("Outcome.Default")));

	FCommissionEvaluationContext Injured = Context;
	Injured.BodyState = ENPCBodyState::Injured;
	TestEqual(TEXT("Wrong body state rejects branch"), EvaluateOutcome(*this, RuleSet, Injured, TEXT("Body-state evaluation")), FName(TEXT("Outcome.Default")));

	FCommissionEvaluationContext MissingClue = Context;
	MissingClue.ClueIDs.Reset();
	TestEqual(TEXT("Missing clue rejects branch"), EvaluateOutcome(*this, RuleSet, MissingClue, TEXT("Missing clue evaluation")), FName(TEXT("Outcome.Default")));

	FCommissionEvaluationContext ForbiddenWorld = Context;
	ForbiddenWorld.WorldTags.AddTag(ForbiddenTag);
	TestEqual(TEXT("Forbidden world tag rejects branch"), EvaluateOutcome(*this, RuleSet, ForbiddenWorld, TEXT("Forbidden world evaluation")), FName(TEXT("Outcome.Default")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionEvaluatorPriorityTest,
	"Dispatch.Commission.Evaluator.PriorityAndAmbiguity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionEvaluatorPriorityTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionEvaluatorTests;
	FCommissionRuleSetRow RuleSet = BaseRuleSet();
	RuleSet.Branches[0].Priority = 1000;
	FCommissionBranchRule Low = Branch(TEXT("Outcome.Low"), 100);
	Low.Conditions.AllowedNPCIDs.Add(TEXT("NPC.Mara"));
	FCommissionBranchRule High = Branch(TEXT("Outcome.High"), 200);
	High.Conditions.AllowedNPCIDs.Add(TEXT("NPC.Mara"));
	High.PreviewReactionText = FText::FromString(TEXT("I know the safe route."));
	RuleSet.Branches.Add(Low);
	RuleSet.Branches.Add(High);

	const FCommissionEvaluationContext Context = BaseContext();
	FCommissionEvaluation Evaluation;
	FString Error;
	TestTrue(TEXT("Unique highest priority evaluates"), FCommissionRuleEvaluator::Evaluate(RuleSet, Context, Evaluation, Error));
	TestEqual(TEXT("Matching non-default branch wins even when default priority is higher"), Evaluation.OutcomeID, FName(TEXT("Outcome.High")));
	TestEqual(TEXT("Preview comes from the locked branch"), Evaluation.PreviewReactionText.ToString(), FString(TEXT("I know the safe route.")));
	TestEqual(TEXT("Outcome payload matches locked branch"), Evaluation.Outcome.OutcomeID, Evaluation.OutcomeID);

	Swap(RuleSet.Branches[1], RuleSet.Branches[2]);
	TestEqual(TEXT("Reversing branches does not change result"), EvaluateOutcome(*this, RuleSet, Context, TEXT("Reordered evaluation")), FName(TEXT("Outcome.High")));

	RuleSet.Branches[2].Priority = 200;
	Evaluation = FCommissionEvaluation();
	Error.Reset();
	TestFalse(TEXT("Two matching highest-priority branches fail safely"), FCommissionRuleEvaluator::Evaluate(RuleSet, Context, Evaluation, Error));
	TestFalse(TEXT("Ambiguity produces diagnostic text"), Error.IsEmpty());
	TestTrue(TEXT("Failed evaluation does not expose an outcome"), Evaluation.OutcomeID.IsNone());
	return true;
}

#endif
