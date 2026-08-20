#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionRuleEvaluator.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"

namespace Dispatch::ClueLeadTests
{
UDataTable* MakeClueTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow A;
	A.Title = FText::FromString(TEXT("A"));
	Table->AddRow(TEXT("Clue.A"), A);
	FClueDefinitionRow B;
	B.Title = FText::FromString(TEXT("B"));
	Table->AddRow(TEXT("Clue.B"), B);
	return Table;
}

UCommissionDefinition* MakeDefinition()
{
	UCommissionDefinition* Definition = NewObject<UCommissionDefinition>();
	Definition->CommissionID = TEXT("Commission.A");
	Definition->MaxPreparationSlots = 3;
	Definition->AllowedPreparationTypes = {ECommissionPreparationType::Clue};
	Definition->DefaultOutcomeID = TEXT("Outcome.Default");
	FCommissionBranchRule Default;
	Default.OutcomeID = Definition->DefaultOutcomeID;
	Default.Outcome.OutcomeID = Definition->DefaultOutcomeID;
	Definition->Branches.Add(Default);
	FCommissionLeadDefinition Lead;
	Lead.LeadID = TEXT("Lead.AB");
	Lead.FirstClueID = TEXT("Clue.A");
	Lead.SecondClueID = TEXT("Clue.B");
	Definition->Leads.Add(Lead);
	return Definition;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueLeadProvenanceTest,
	"Dispatch.Clue.Lead.ProvenanceAndPair",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueLeadProvenanceTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::ClueLeadTests;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	Clues->SetClueTableForTesting(MakeClueTable());

	TestTrue(TEXT("First clue records source context"),
		Clues->CollectClueWithContext(TEXT("Clue.A"), 3, TEXT("Letter.A"), TEXT("Commission.A")));
	TestTrue(TEXT("Second clue records source context"),
		Clues->CollectClueWithContext(TEXT("Clue.B"), 3, TEXT("Dialogue.A"), TEXT("Commission.A")));
	TestTrue(TEXT("Recollecting an existing clue remains idempotent"),
		Clues->CollectClueWithContext(TEXT("Clue.A"), 4, TEXT("Other"), NAME_None));

	const TArray<FCollectedClueRecord> Records = Clues->GetCollectedClueRecords();
	const FCollectedClueRecord* ARecord = Records.FindByPredicate([](const FCollectedClueRecord& Record)
	{
		return Record.ClueID == TEXT("Clue.A");
	});
	TestNotNull(TEXT("Collected clue exposes a record"), ARecord);
	if (ARecord)
	{
		TestEqual(TEXT("First acquisition day is retained"), ARecord->AcquiredDay, 3);
		TestEqual(TEXT("First source is retained"), ARecord->SourceID, FName(TEXT("Letter.A")));
	}

	FName LeadID;
	TestTrue(TEXT("Configured pair unlocks in reverse selection order"),
		Clues->TryUnlockLeadFromPair(MakeDefinition(), TEXT("Clue.B"), TEXT("Clue.A"), 3, LeadID));
	TestEqual(TEXT("The configured lead is returned"), LeadID, FName(TEXT("Lead.AB")));
	TestTrue(TEXT("Unlocked lead is queryable"), Clues->HasLead(TEXT("Lead.AB")));
	TestTrue(TEXT("Re-unlocking the same commission lead is idempotent"),
		Clues->UnlockLead(TEXT("Lead.AB"), 4, TEXT("Commission.A")));
	TestTrue(TEXT("The same local lead ID can be isolated under another commission"),
		Clues->UnlockLead(TEXT("Lead.AB"), 4, TEXT("Commission.B")));
	TestTrue(TEXT("Commission A keeps its exact lead"),
		Clues->HasLeadForCommission(TEXT("Commission.A"), TEXT("Lead.AB")));
	TestTrue(TEXT("Commission B keeps its exact lead"),
		Clues->HasLeadForCommission(TEXT("Commission.B"), TEXT("Lead.AB")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueLeadDialogueEffectTest,
	"Dispatch.Clue.Lead.DialogueEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueLeadDialogueEffectTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::ClueLeadTests;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	Clues->SetClueTableForTesting(MakeClueTable());
	UDialogueSubsystem* DialogueSystem = NewObject<UDialogueSubsystem>(GameInstance);
	DialogueSystem->SetClueSubsystemForTesting(Clues);

	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.UnlockLead");
	Dialogue->StartNodeID = TEXT("Start");
	FDialogueNodeDefinition Start;
	Start.NodeID = TEXT("Start");
	Start.Node.NodeType = EDialogueNodeType::LineNode;
	Start.Node.NextNodeID = TEXT("Exit");
	FDialogueEffect Effect;
	Effect.Type = EDialogueEffectType::UnlockLead;
	Effect.TargetID = TEXT("Lead.FromDialogue");
	Effect.CommissionID = TEXT("Commission.Dialogue");
	Start.Effects.Add(Effect);
	FDialogueNodeDefinition Exit;
	Exit.NodeID = TEXT("Exit");
	Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Dialogue->Nodes = {Start, Exit};

	TestTrue(TEXT("Dialogue with lead effect starts"), DialogueSystem->StartDialogueDefinition(Dialogue));
	TestTrue(TEXT("Dialogue effect unlocks the lead in the clue runtime owner"),
		Clues->HasLead(TEXT("Lead.FromDialogue")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueLeadCommissionConditionTest,
	"Dispatch.Clue.Lead.CommissionCondition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueLeadCommissionConditionTest::RunTest(const FString& Parameters)
{
	FCommissionBranchConditions Conditions;
	Conditions.RequiredLeadIDs = {TEXT("Lead.Required")};
	FCommissionEvaluationContext Context;
	TestFalse(TEXT("Missing lead blocks a commission branch"),
		FCommissionRuleEvaluator::Matches(Conditions, Context));
	Context.LeadIDs.Add(TEXT("Lead.Required"));
	TestTrue(TEXT("Unlocked lead satisfies a commission branch"),
		FCommissionRuleEvaluator::Matches(Conditions, Context));
	return true;
}

#endif
