#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "Story/State/StoryWorldStateSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueDefinitionEffectTest,
	"Dispatch.Dialogue.Effects.NamedResult",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueDefinitionEffectTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* DialogueSystem = NewObject<UDialogueSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	DialogueSystem->SetWorldStateForTesting(WorldState);

	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.Effect");
	Dialogue->StartNodeID = TEXT("Start");

	FDialogueNodeDefinition Start;
	Start.NodeID = TEXT("Start");
	Start.Node.NodeType = EDialogueNodeType::LineNode;
	Start.Node.LineText = FText::FromString(TEXT("Remember this."));
	Start.Node.NextNodeID = TEXT("Exit");
	FDialogueEffect Effect;
	Effect.Type = EDialogueEffectType::SetNamedResult;
	Effect.TargetID = TEXT("Dialogue.Result");
	Effect.ValueID = TEXT("Accepted");
	Start.Effects.Add(Effect);

	FDialogueNodeDefinition Exit;
	Exit.NodeID = TEXT("Exit");
	Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Dialogue->Nodes = {Start, Exit};

	TestTrue(TEXT("Subsystem starts a direct dialogue asset"),
		DialogueSystem->StartDialogueDefinition(Dialogue));
	TestEqual(TEXT("Entering a node applies its named result"),
		WorldState->GetNamedResult(TEXT("Dialogue.Result")), FName(TEXT("Accepted")));
	TestEqual(TEXT("Active dialogue uses the asset's stable ID"),
		DialogueSystem->GetActiveDialogueID(), Dialogue->DialogueID);
	TestTrue(TEXT("Dialogue advances to its asset-local exit"), DialogueSystem->ContinueDialogue());
	TestFalse(TEXT("Exit closes the dialogue"), DialogueSystem->IsDialogueActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueDefinitionEffectFailureTest,
	"Dispatch.Dialogue.Effects.FailureDoesNotBroadcastCompletion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueDefinitionEffectFailureTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* DialogueSystem = NewObject<UDialogueSubsystem>(GameInstance);
	int32 EndedCount = 0;
	const FDelegateHandle EndedHandle = DialogueSystem->OnDialogueEndedNative.AddLambda(
		[&EndedCount]() { ++EndedCount; });

	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.EffectFailure");
	Dialogue->StartNodeID = TEXT("Start");
	FDialogueNodeDefinition Start;
	Start.NodeID = TEXT("Start");
	Start.Node.NodeType = EDialogueNodeType::LineNode;
	Start.Node.NextNodeID = TEXT("Exit");
	FDialogueEffect Effect;
	Effect.Type = EDialogueEffectType::SetNamedResult;
	Effect.TargetID = TEXT("Dialogue.Result");
	Effect.ValueID = TEXT("Accepted");
	Start.Effects.Add(Effect);
	FDialogueNodeDefinition Exit;
	Exit.NodeID = TEXT("Exit");
	Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Dialogue->Nodes = {Start, Exit};

	TestFalse(TEXT("A valid effect fails when its runtime owner is unavailable"),
		DialogueSystem->StartDialogueDefinition(Dialogue));
	TestEqual(TEXT("Effect failure does not broadcast successful dialogue completion"), EndedCount, 0);
	TestFalse(TEXT("Failed dialogue session is cleaned up"), DialogueSystem->IsDialogueSessionActive());
	DialogueSystem->OnDialogueEndedNative.Remove(EndedHandle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueChoiceDirectEffectTest,
	"Dispatch.Dialogue.Effects.ChoiceDirectEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueChoiceDirectEffectTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDialogueSubsystem* DialogueSystem = NewObject<UDialogueSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	DialogueSystem->SetWorldStateForTesting(WorldState);

	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.ChoiceEffect");
	Dialogue->StartNodeID = TEXT("Question");

	FDialogueNodeDefinition Question;
	Question.NodeID = TEXT("Question");
	Question.Node.NodeType = EDialogueNodeType::ChoiceNode;
	FDialogueChoiceOption Accept;
	Accept.ChoiceID = TEXT("Accept");
	Accept.ChoiceText = FText::FromString(TEXT("Accept"));
	Accept.NextNodeID = TEXT("Reply");
	FDialogueEffect ChoiceEffect;
	ChoiceEffect.Type = EDialogueEffectType::SetNamedResult;
	ChoiceEffect.TargetID = TEXT("Dialogue.ChoiceResult");
	ChoiceEffect.ValueID = TEXT("Accepted");
	Accept.Effects.Add(ChoiceEffect);
	Question.Node.Choices.Add(Accept);

	FDialogueNodeDefinition Reply;
	Reply.NodeID = TEXT("Reply");
	Reply.Node.NodeType = EDialogueNodeType::LineNode;
	Reply.Node.LineText = FText::FromString(TEXT("Understood."));
	Reply.Node.NextNodeID = TEXT("Exit");
	FDialogueEffect ReplyEffect;
	ReplyEffect.Type = EDialogueEffectType::SetNamedResult;
	ReplyEffect.TargetID = TEXT("Dialogue.ReplyEntered");
	ReplyEffect.ValueID = TEXT("Yes");
	Reply.Effects.Add(ReplyEffect);

	FDialogueNodeDefinition Exit;
	Exit.NodeID = TEXT("Exit");
	Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Dialogue->Nodes = {Question, Reply, Exit};

	FString ValidationError;
	TestTrue(TEXT("Dialogue with a direct choice effect validates"), Dialogue->ValidateDefinition(ValidationError));
	TestTrue(TEXT("Dialogue starts on the choice node"), DialogueSystem->StartDialogueDefinition(Dialogue));
	TestTrue(TEXT("Authored choice is accepted"), DialogueSystem->SelectDialogueChoice(TEXT("Accept")));
	TestEqual(TEXT("Choice applies its own effect without an intermediary node"),
		WorldState->GetNamedResult(TEXT("Dialogue.ChoiceResult")), FName(TEXT("Accepted")));
	TestEqual(TEXT("Destination node effects still run in the committed choice transaction"),
		WorldState->GetNamedResult(TEXT("Dialogue.ReplyEntered")), FName(TEXT("Yes")));
	TestEqual(TEXT("Committed choice publishes one shared narrative event"),
		DialogueSystem->GetNarrativeEventHistory().Num(), 1);
	if (DialogueSystem->GetNarrativeEventHistory().Num() == 1)
	{
		const FStoryFactRecord& ChoiceFact = DialogueSystem->GetNarrativeEventHistory()[0].Fact;
		TestEqual(TEXT("Shared narrative event identifies a dialogue choice"),
			ChoiceFact.Key.Type, EStoryFactType::DialogueChoice);
		TestEqual(TEXT("Shared narrative event retains the authored choice ID"),
			ChoiceFact.Value.NameValue, FName(TEXT("Accept")));
	}

	WorldState->SetNamedResult(TEXT("Dialogue.ChoiceResult"), TEXT("Reset"));
	TestFalse(TEXT("The same choice cannot be committed again after leaving its node"),
		DialogueSystem->SelectDialogueChoice(TEXT("Accept")));
	TestEqual(TEXT("Rejected duplicate selection does not apply the choice effect again"),
		WorldState->GetNamedResult(TEXT("Dialogue.ChoiceResult")), FName(TEXT("Reset")));
	TestEqual(TEXT("Rejected duplicate selection does not publish a second choice event"),
		DialogueSystem->GetNarrativeEventHistory().Num(), 1);
	return true;
}

#endif
