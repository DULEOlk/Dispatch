#if WITH_DEV_AUTOMATION_TESTS

#include "Commission/CommissionRuleEvaluator.h"
#include "Commission/CommissionTypes.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/QuestContentSubsystem.h"

namespace Dispatch::CommissionDefinitionTests
{
FCommissionBranchRule MakeDefaultBranch(const FName OutcomeID)
{
	FCommissionBranchRule Branch;
	Branch.OutcomeID = OutcomeID;
	Branch.Priority = 0;
	Branch.Outcome.OutcomeID = OutcomeID;
	Branch.Outcome.ResultGrade = ECommissionResultGrade::Failure;
	return Branch;
}

FCommissionRuleSetRow MakeValidRuleSet()
{
	FCommissionRuleSetRow RuleSet;
	RuleSet.QuestID = TEXT("Quest.Demo");
	RuleSet.MaxPreparationSlots = 3;
	RuleSet.AllowedPreparationTypes = {
		ECommissionPreparationType::Item,
		ECommissionPreparationType::Clue,
		ECommissionPreparationType::Evidence
	};
	RuleSet.DefaultOutcomeID = TEXT("Outcome.Demo.Default");
	RuleSet.Branches.Add(MakeDefaultBranch(RuleSet.DefaultOutcomeID));
	return RuleSet;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDefinitionQuestLinkTest,
	"Dispatch.Commission.Definition.QuestLink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDefinitionQuestLinkTest::RunTest(const FString& Parameters)
{
	UDataTable* QuestTable = NewObject<UDataTable>();
	QuestTable->RowStruct = FQuestContentRow::StaticStruct();

	FQuestContentRow Quest;
	Quest.DispatchRuleID = TEXT("Rule.Demo");
	QuestTable->AddRow(TEXT("Quest.Demo"), Quest);

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestContentSubsystem* Content = NewObject<UQuestContentSubsystem>(GameInstance);
	Content->SetTablesForTesting(QuestTable, nullptr, nullptr);

	FName RuleSetID = NAME_None;
	TestTrue(TEXT("Quest row resolves its dispatch-rule link"), Content->ResolveQuestDispatchRuleID(TEXT("Quest.Demo"), RuleSetID));
	TestEqual(TEXT("Resolved rule ID is authoritative"), RuleSetID, FName(TEXT("Rule.Demo")));
	TestFalse(TEXT("Unknown quest fails safely"), Content->ResolveQuestDispatchRuleID(TEXT("Quest.Missing"), RuleSetID));

	FQuestContentRow NonDispatchable;
	QuestTable->AddRow(TEXT("Quest.ReportOnly"), NonDispatchable);
	TestFalse(TEXT("Quest without DispatchRuleID is not dispatchable"), Content->ResolveQuestDispatchRuleID(TEXT("Quest.ReportOnly"), RuleSetID));
	TestTrue(TEXT("Failed resolution clears output"), RuleSetID.IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDefinitionValidationTest,
	"Dispatch.Commission.Definition.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDefinitionValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionDefinitionTests;

	TestNotNull(
		TEXT("Project settings expose CommissionRulesTable"),
		FindFProperty<FObjectPropertyBase>(UDispatchContentSettings::StaticClass(), TEXT("CommissionRulesTable")));
	TestNotNull(
		TEXT("Project settings expose CommissionWidgetClass"),
		FindFProperty<FSoftClassProperty>(UDispatchContentSettings::StaticClass(), TEXT("CommissionWidgetClass")));

	FString Error;
	FCommissionRuleSetRow RuleSet = MakeValidRuleSet();
	TestTrue(TEXT("Complete rule set validates"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));
	TestTrue(TEXT("Successful validation leaves no error"), Error.IsEmpty());

	RuleSet = MakeValidRuleSet();
	RuleSet.QuestID = TEXT("Quest.Other");
	TestFalse(TEXT("Rule set quest mismatch fails"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	RuleSet.ExecutionDays = 0;
	TestFalse(TEXT("Commission must execute for at least one day"),
		FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	RuleSet.MaxPreparationSlots = 2;
	TestFalse(TEXT("First increment requires exactly three slots"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	RuleSet.DefaultOutcomeID = NAME_None;
	TestFalse(TEXT("Missing default outcome fails"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	RuleSet.Branches[0].Conditions.AllowedNPCIDs.Add(TEXT("NPC.Guard"));
	TestFalse(TEXT("Conditional default outcome fails"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	RuleSet.Branches.Add(MakeDefaultBranch(RuleSet.DefaultOutcomeID));
	TestFalse(TEXT("Duplicate OutcomeID fails"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	RuleSet.Branches[0].Outcome.OutcomeID = TEXT("Outcome.Demo.Mismatch");
	TestFalse(TEXT("Branch and outcome IDs must match"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	FCommissionPreparationRef InvalidPreparation;
	InvalidPreparation.Type = ECommissionPreparationType::Item;
	RuleSet.Branches[0].Conditions.RequiredPreparations.Add(InvalidPreparation);
	TestFalse(TEXT("Empty preparation reference fails"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));

	RuleSet = MakeValidRuleSet();
	FCommissionItemAmount InvalidAmount;
	InvalidAmount.ItemID = TEXT("Item.Bad");
	InvalidAmount.Count = 0;
	RuleSet.Branches[0].Outcome.GrantedItems.Add(InvalidAmount);
	TestFalse(TEXT("Non-positive item amount fails"), FCommissionRuleEvaluator::ValidateRuleSet(TEXT("Quest.Demo"), TEXT("Rule.Demo"), RuleSet, Error));
	TestFalse(TEXT("Validation failures include diagnostic text"), Error.IsEmpty());
	return true;
}

#endif
