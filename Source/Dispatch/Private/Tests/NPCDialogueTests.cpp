#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueTypesStructureTest,
	"Dispatch.Dialogue.Types.Structure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueTypesStructureTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("FDialogueNodeRow is a table row base"), FDialogueNodeRow::StaticStruct()->IsChildOf(FTableRowBase::StaticStruct()));

	TestNotNull(TEXT("NodeType property exists"), FindFProperty<FEnumProperty>(FDialogueNodeRow::StaticStruct(), TEXT("NodeType")));
	TestNotNull(TEXT("SpeakerName property exists"), FindFProperty<FTextProperty>(FDialogueNodeRow::StaticStruct(), TEXT("SpeakerName")));
	TestNotNull(TEXT("LineText property exists"), FindFProperty<FTextProperty>(FDialogueNodeRow::StaticStruct(), TEXT("LineText")));
	TestNotNull(TEXT("NextNodeID property exists"), FindFProperty<FNameProperty>(FDialogueNodeRow::StaticStruct(), TEXT("NextNodeID")));
	TestNotNull(TEXT("ClueIDs property exists"), FindFProperty<FArrayProperty>(FDialogueNodeRow::StaticStruct(), TEXT("ClueIDs")));
	TestNotNull(TEXT("Choices property exists"), FindFProperty<FArrayProperty>(FDialogueNodeRow::StaticStruct(), TEXT("Choices")));
	TestNotNull(TEXT("EntryConditions property exists"), FindFProperty<FArrayProperty>(FDialogueNodeRow::StaticStruct(), TEXT("EntryConditions")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueTreeTraversalTest,
	"Dispatch.Dialogue.Sub.Traversal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueTreeTraversalTest::RunTest(const FString& Parameters)
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FDialogueNodeRow::StaticStruct();

	FDialogueNodeRow Root;
	Root.NodeType = EDialogueNodeType::LineNode;
	Root.SpeakerName = FText::FromString(TEXT("TestNPC"));
	Root.LineText = FText::FromString(TEXT("Hello"));
	Root.NextNodeID = TEXT("Node.Second");
	Table->AddRow(TEXT("Tree.Root"), Root);

	FDialogueNodeRow Second;
	Second.NodeType = EDialogueNodeType::ChoiceNode;
	Second.SpeakerName = FText::FromString(TEXT("TestNPC"));
	FDialogueChoiceOption LeaveChoice;
	LeaveChoice.ChoiceID = TEXT("Leave");
	LeaveChoice.ChoiceText = FText::FromString(TEXT("Leave"));
	LeaveChoice.NextNodeID = TEXT("Tree.Exit");
	FDialogueChoiceOption StayChoice;
	StayChoice.ChoiceID = TEXT("Stay");
	StayChoice.ChoiceText = FText::FromString(TEXT("Stay"));
	StayChoice.NextNodeID = TEXT("Tree.Stay");
	Second.Choices = {LeaveChoice, StayChoice};
	Table->AddRow(TEXT("Node.Second"), Second);

	FDialogueNodeRow ExitNode;
	ExitNode.NodeType = EDialogueNodeType::ExitNode;
	Table->AddRow(TEXT("Tree.Exit"), ExitNode);

	FDialogueNodeRow StayNode;
	StayNode.NodeType = EDialogueNodeType::LineNode;
	StayNode.SpeakerName = FText::FromString(TEXT("TestNPC"));
	StayNode.LineText = FText::FromString(TEXT("Good"));
	StayNode.NextNodeID = TEXT("Tree.Exit");
	Table->AddRow(TEXT("Tree.Stay"), StayNode);

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* System = NewObject<UDialogueSubsystem>(GameInstance);
	System->SetDialogueTableForTesting(Table);

	TestTrue(TEXT("StartDialogue succeeds"), System->StartDialogue(TEXT("Tree.Root")));
	TestTrue(TEXT("Dialogue is active"), System->IsDialogueActive());
	TestTrue(TEXT("Continue advances the root line"), System->ContinueDialogue());

	const FDialogueNodeRow* Current = System->GetCurrentNode();
	TestNotNull(TEXT("Current node is valid"), Current);
	if (Current)
	{
		TestEqual(TEXT("Current node is choice"), Current->NodeType, EDialogueNodeType::ChoiceNode);
	}

	TArray<FDialogueChoiceOption> Choices = System->GetAvailableChoices();
	TestEqual(TEXT("Two choices available"), Choices.Num(), 2);

	TestTrue(TEXT("Choose first option advances"), System->AdvanceDialogue(0));
	TestFalse(TEXT("Dialogue ended after exit"), System->IsDialogueActive());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueConditionTest,
	"Dispatch.Dialogue.Sub.Conditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueConditionTest::RunTest(const FString& Parameters)
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FDialogueNodeRow::StaticStruct();

	FDialogueNodeRow Node;
	Node.NodeType = EDialogueNodeType::LineNode;
	Node.SpeakerName = FText::FromString(TEXT("NPC"));
	Node.LineText = FText::FromString(TEXT("Test"));
	Node.NextNodeID = NAME_None;
	Table->AddRow(TEXT("Test.Node"), Node);

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* System = NewObject<UDialogueSubsystem>(GameInstance);

	UDataTable* ClueTable = NewObject<UDataTable>();
	ClueTable->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow Def;
	Def.Title = FText::FromString(TEXT("Test"));
	ClueTable->AddRow(TEXT("Clue.Test"), Def);

	UClueSubsystem* ClueSubsystem = NewObject<UClueSubsystem>(GameInstance);
	ClueSubsystem->SetClueTableForTesting(ClueTable);
	System->SetClueSubsystemForTesting(ClueSubsystem);

	// No conditions should pass
	TArray<FDialogueCondition> NoConditions;
	TestTrue(TEXT("No conditions always pass"), System->EvaluateConditions(NoConditions));

	// HasClue condition
	TArray<FDialogueCondition> HasClueCond;
	FDialogueCondition Cond;
	Cond.Type = EConditionType::HasClue;
	Cond.TargetID = TEXT("Clue.Test");
	HasClueCond.Add(Cond);
	TestFalse(TEXT("HasClue fails when clue not collected"), System->EvaluateConditions(HasClueCond));

	ClueSubsystem->CollectClue(TEXT("Clue.Test"));
	TestTrue(TEXT("HasClue passes after clue collected"), System->EvaluateConditions(HasClueCond));

	// Inverted condition — after collecting clue, inverted HasClue should fail
	// (bInvert=true + HasClue=true → bMet=true→!bMet=false)
	FDialogueCondition InvertedCond = Cond;
	InvertedCond.bInvert = true;
	TArray<FDialogueCondition> InvertedConds;
	InvertedConds.Add(InvertedCond);
	TestFalse(TEXT("Inverted HasClue fails after clue collected"), System->EvaluateConditions(InvertedConds));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueSubsystemApiTest,
	"Dispatch.Dialogue.Sub.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueSubsystemApiTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("StartDialogue function exists"), UDialogueSubsystem::StaticClass()->FindFunctionByName(TEXT("StartDialogue")));
	TestNotNull(TEXT("AdvanceDialogue function exists"), UDialogueSubsystem::StaticClass()->FindFunctionByName(TEXT("AdvanceDialogue")));
	TestNotNull(TEXT("EndDialogue function exists"), UDialogueSubsystem::StaticClass()->FindFunctionByName(TEXT("EndDialogue")));
	TestNotNull(TEXT("GetAvailableChoices function exists"), UDialogueSubsystem::StaticClass()->FindFunctionByName(TEXT("GetAvailableChoices")));
	TestNotNull(TEXT("IsDialogueActive function exists"), UDialogueSubsystem::StaticClass()->FindFunctionByName(TEXT("IsDialogueActive")));
	return true;
}

#endif
