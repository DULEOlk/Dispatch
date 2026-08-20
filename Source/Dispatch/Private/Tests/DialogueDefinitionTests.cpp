#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Quest/DialogueDefinition.h"

namespace Dispatch::DialogueDefinitionTests
{
FDialogueNodeDefinition MakeLine(const FName NodeID, const FName NextNodeID)
{
	FDialogueNodeDefinition Result;
	Result.NodeID = NodeID;
	Result.Node.NodeType = EDialogueNodeType::LineNode;
	Result.Node.LineText = FText::FromString(TEXT("Line"));
	Result.Node.NextNodeID = NextNodeID;
	return Result;
}

FDialogueNodeDefinition MakeExit(const FName NodeID)
{
	FDialogueNodeDefinition Result;
	Result.NodeID = NodeID;
	Result.Node.NodeType = EDialogueNodeType::ExitNode;
	return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueDefinitionValidationTest,
	"Dispatch.Dialogue.Definition.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueDefinitionValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DialogueDefinitionTests;
	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.Test");
	Dialogue->StartNodeID = TEXT("Start");
	Dialogue->Nodes = {MakeLine(TEXT("Start"), TEXT("Exit")), MakeExit(TEXT("Exit"))};

	FString Error;
	TestTrue(TEXT("Complete reachable dialogue validates"), Dialogue->ValidateDefinition(Error));
	TestTrue(TEXT("Valid dialogue has no diagnostic"), Error.IsEmpty());
	TestNotNull(TEXT("Node lookup finds the start node"), Dialogue->FindNode(TEXT("Start")));

	Dialogue->Nodes[0].Node.NextNodeID = TEXT("Missing");
	TestFalse(TEXT("Broken next-node reference is rejected"), Dialogue->ValidateDefinition(Error));

	Dialogue->Nodes[0].Node.NextNodeID = TEXT("Exit");
	Dialogue->Nodes[1].NodeID = TEXT("Start");
	TestFalse(TEXT("Duplicate node IDs are rejected"), Dialogue->ValidateDefinition(Error));

	Dialogue->Nodes = {MakeLine(TEXT("Start"), TEXT("Exit")), MakeExit(TEXT("Exit"))};
	FDialogueEffect IncompleteLeadEffect;
	IncompleteLeadEffect.Type = EDialogueEffectType::UnlockLead;
	IncompleteLeadEffect.TargetID = TEXT("Lead.MissingCommission");
	Dialogue->Nodes[0].Effects.Add(IncompleteLeadEffect);
	TestFalse(TEXT("Lead effects require an owning commission"), Dialogue->ValidateDefinition(Error));
	return true;
}

#endif
