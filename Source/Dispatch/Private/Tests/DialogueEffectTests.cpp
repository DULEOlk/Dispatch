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

#endif
