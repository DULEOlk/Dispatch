#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Commission/CommissionDefinition.h"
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

	Dialogue->Nodes = {MakeLine(TEXT("Start"), TEXT("Choice")), MakeExit(TEXT("Exit"))};
	FDialogueNodeDefinition ChoiceNode;
	ChoiceNode.NodeID = TEXT("Choice");
	ChoiceNode.Node.NodeType = EDialogueNodeType::ChoiceNode;
	FDialogueChoiceOption InvalidChoice;
	InvalidChoice.ChoiceID = TEXT("InvalidEffect");
	InvalidChoice.ChoiceText = FText::FromString(TEXT("Invalid"));
	InvalidChoice.NextNodeID = TEXT("Exit");
	FDialogueEffect InvalidChoiceEffect;
	InvalidChoiceEffect.Type = EDialogueEffectType::SetNamedResult;
	InvalidChoiceEffect.TargetID = TEXT("Dialogue.Result");
	InvalidChoice.Effects.Add(InvalidChoiceEffect);
	ChoiceNode.Node.Choices.Add(InvalidChoice);
	Dialogue->Nodes.Insert(ChoiceNode, 1);
	TestFalse(TEXT("Choice effects use the same completeness validation as node effects"),
		Dialogue->ValidateDefinition(Error));

	Dialogue->Nodes[1].Node.Choices[0].Effects.Reset();
	const FDialogueChoiceOption DuplicateChoice = Dialogue->Nodes[1].Node.Choices[0];
	Dialogue->Nodes[1].Node.Choices.Add(DuplicateChoice);
	TestFalse(TEXT("Duplicate choice IDs remain invalid when choices own effects"),
		Dialogue->ValidateDefinition(Error));

	UCommissionDefinition* ReferencedCommission = NewObject<UCommissionDefinition>();
	Dialogue->Nodes[1].Node.Choices.SetNum(1);
	Dialogue->Nodes[1].Node.Choices[0].ChoiceID = TEXT("OpenCommission");
	FDialogueEffect OpenCommissionEffect;
	OpenCommissionEffect.Type = EDialogueEffectType::OpenCommission;
	OpenCommissionEffect.Commission = ReferencedCommission;
	Dialogue->Nodes[1].Node.Choices[0].Effects.Add(OpenCommissionEffect);
	TArray<TSoftObjectPtr<UObject>> DirectReferences;
	Dialogue->GetDirectStoryContentReferences(DirectReferences);
	TestTrue(TEXT("Catalog discovery includes commissions referenced directly by a choice effect"),
		DirectReferences.ContainsByPredicate([ReferencedCommission](const TSoftObjectPtr<UObject>& Reference)
		{
			return Reference.Get() == ReferencedCommission;
		}));
	return true;
}

#endif
