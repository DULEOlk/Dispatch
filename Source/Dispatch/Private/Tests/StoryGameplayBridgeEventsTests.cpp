#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/InferenceDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/StoryDirector.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Narrative/StoryGameplayBridgeComponent.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::StoryGameplayBridgeEventsTests
{
FStoryFactKey Key(EStoryFactType Type, UObject* Source, FName SubID = NAME_None)
{
	FStoryFactKey Result;
	Result.Type = Type; Result.SourceAsset = Source; Result.SubID = SubID;
	return Result;
}

struct FFixture
{
	UGameInstance* GI = nullptr;
	UWorld* World = nullptr;
	AActor* Owner = nullptr;
	AStoryDirector* Director = nullptr;
	ADayFlowManager* DayFlow = nullptr;
	UStoryGameplayBridgeComponent* Bridge = nullptr;
	UStoryCampaignDefinition* Campaign = nullptr;
	UStoryEpisodeDefinition* Episode = nullptr;
	UNarrativeRuntimeSubsystem* Runtime = nullptr;
	TArray<FStoryFactKey> RewardKeys;

	bool Initialize()
	{
		GI = NewObject<UGameInstance>(GEngine);
		GI->InitializeStandalone();
		World = GI->GetWorld();
		if (!World) return false;
		DayFlow = World->SpawnActor<ADayFlowManager>();
		DayFlow->CurrentDay = 1;
		Director = World->SpawnActor<AStoryDirector>();
		Owner = World->SpawnActor<AActor>();
		Bridge = NewObject<UStoryGameplayBridgeComponent>(Owner);
		Owner->AddInstanceComponent(Bridge);
		Bridge->RegisterComponent();
		Runtime = GI->GetSubsystem<UNarrativeRuntimeSubsystem>();
		Campaign = NewObject<UStoryCampaignDefinition>();
		Campaign->CampaignID = TEXT("BridgeEvents");
		Campaign->ContentCatalog = NewObject<UStoryContentCatalog>();
		UClueDefinition* Uncollected = NewObject<UClueDefinition>();
		Uncollected->ClueID = TEXT("NeverCollected");
		Uncollected->Title = FText::FromString(TEXT("Keep the episode open"));
		Campaign->ContentCatalog->Clues.Add(Uncollected);
		Episode = NewObject<UStoryEpisodeDefinition>();
		Episode->EpisodeID = TEXT("Events"); Episode->DayNumber = 1; Episode->DefaultEntryID = TEXT("Wait");
		FNarrativeNodeDefinition Wait;
		Wait.NodeID = TEXT("Wait"); Wait.Action.Type = ENarrativeActionType::WaitForClue; Wait.Action.ContentAsset = Uncollected;
		FNarrativeTransitionDefinition Next;
		Next.TransitionID = TEXT("Finish"); Next.NextNodeID = TEXT("End"); Next.bDefault = true;
		Wait.Transitions.Add(Next);
		FNarrativeNodeDefinition End;
		End.NodeID = TEXT("End"); End.Action.Type = ENarrativeActionType::CompleteEpisode;
		Episode->Nodes = {Wait, End};
		FNarrativeEpisodeExitDefinition Exit; Exit.ExitID = TEXT("Done"); Exit.bDefault = true;
		Episode->Exits.Add(Exit);
		Campaign->StartingEpisode = Episode; Campaign->Episodes.Add(Episode);
		return Runtime != nullptr;
	}

	void RewardFor(const FStoryFactKey& EventKey, FName RuleID)
	{
		FNarrativeTriggerDefinition Trigger;
		Trigger.RuleID = RuleID; Trigger.EventKey = EventKey;
		FNarrativeEffect Effect;
		Effect.Key = Key(EStoryFactType::StoryTag, Episode, RuleID);
		Effect.Value = FStoryFactValue::MakeBool(true);
		Trigger.Effects.Add(Effect); Episode->Triggers.Add(Trigger); RewardKeys.Add(Effect.Key);
	}

	~FFixture()
	{
		if (Bridge) Bridge->StopCampaign();
		if (Owner) Owner->Destroy();
		if (Director) Director->Destroy();
		if (DayFlow) DayFlow->Destroy();
		if (GI) GI->Shutdown();
		if (World) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryGameplayBridgeEventsTest,
	"Dispatch.Narrative.GameplayBridge.WritingInferenceDialogue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryGameplayBridgeEventsTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryGameplayBridgeEventsTests;
	FFixture Fixture;
	if (!TestTrue(TEXT("Standalone bridge fixture initializes"), Fixture.Initialize())) return false;
	UStoryContentCatalog* Catalog = Fixture.Campaign->ContentCatalog;
	UDailyWritingSubsystem* Writing = Fixture.GI->GetSubsystem<UDailyWritingSubsystem>();
	UClueSubsystem* Clues = Fixture.GI->GetSubsystem<UClueSubsystem>();
	UDialogueSubsystem* Dialogue = Fixture.GI->GetSubsystem<UDialogueSubsystem>();
	UStoryWorldStateSubsystem* State = Fixture.GI->GetSubsystem<UStoryWorldStateSubsystem>();
	if (!TestNotNull(TEXT("Writing subsystem"), Writing) || !TestNotNull(TEXT("Clue subsystem"), Clues)
		|| !TestNotNull(TEXT("Dialogue subsystem"), Dialogue) || !TestNotNull(TEXT("State subsystem"), State)) return false;

	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = 1;
	for (FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		FDailyWritingSection Section; Section.SectionID = SectionID;
		FDailyWritingOption Option;
		Option.OptionID = FName(*(SectionID.ToString() + TEXT(".Default")));
		Option.bDefaultOption = true; Option.CredibilityGrade = EWritingCredibilityGrade::Strong;
		Option.HiddenStance = EWritingStance::Truthful;
		Section.Options.Add(Option); Day->DailyWriting.Sections.Add(Section);
	}
	Catalog->Days.Add(Day);
	UClueDefinition* A = NewObject<UClueDefinition>(); A->ClueID = TEXT("ClueA"); A->Title = FText::FromString(TEXT("A"));
	UClueDefinition* B = NewObject<UClueDefinition>(); B->ClueID = TEXT("ClueB"); B->Title = FText::FromString(TEXT("B"));
	Catalog->Clues.Add(A); Catalog->Clues.Add(B);
	UInferenceDefinition* Inference = NewObject<UInferenceDefinition>();
	Inference->InferenceID = TEXT("InferenceAB"); Inference->Title = FText::FromString(TEXT("A and B"));
	Inference->RequiredClues = {A, B}; Catalog->Inferences.Add(Inference);
	UDialogueDefinition* Definition = NewObject<UDialogueDefinition>();
	Definition->DialogueID = TEXT("BridgeConversation"); Definition->StartNodeID = TEXT("Ask");
	FDialogueNodeDefinition Ask; Ask.NodeID = TEXT("Ask"); Ask.Node.NodeType = EDialogueNodeType::ChoiceNode;
	for (FName ChoiceID : {FName(TEXT("First")), FName(TEXT("Second"))})
	{
		FDialogueChoiceOption Choice; Choice.ChoiceID = ChoiceID; Choice.ChoiceText = FText::FromName(ChoiceID);
		Choice.NextNodeID = TEXT("Reply"); Ask.Node.Choices.Add(Choice);
	}
	FDialogueNodeDefinition Reply; Reply.NodeID = TEXT("Reply"); Reply.Node.LineText = FText::FromString(TEXT("Reply")); Reply.Node.NextNodeID = TEXT("Exit");
	FDialogueNodeDefinition Exit; Exit.NodeID = TEXT("Exit"); Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Definition->Nodes = {Ask, Reply, Exit}; Catalog->Dialogues.Add(Definition);

	const FStoryFactKey WritingKey = Key(EStoryFactType::WritingOption, Day, TEXT("Event"));
	const FStoryFactKey GradeKey = Key(EStoryFactType::WritingCredibility, Day);
	const FStoryFactKey InferenceKey = Inference->MakeProducedFactRecord(1).Key;
	const FStoryFactKey ChoiceKey = Key(EStoryFactType::DialogueChoice, Definition, TEXT("Ask"));
	const FStoryFactKey ResultKey = Key(EStoryFactType::DialogueResult, Definition);
	Fixture.RewardFor(WritingKey, TEXT("WritingReward"));
	Fixture.RewardFor(InferenceKey, TEXT("InferenceReward"));
	Fixture.RewardFor(ChoiceKey, TEXT("ChoiceReward"));
	Fixture.RewardFor(ResultKey, TEXT("ResultReward"));
	FText Error;
	if (!TestTrue(TEXT("Campaign starts before gameplay operations"), Fixture.Bridge->StartCampaign(Fixture.Campaign, Error)))
	{
		AddError(Error.ToString()); return false;
	}
	TestTrue(TEXT("Formal day activates"), Writing->BeginDay(Day));
	for (const FDailyWritingSection& Section : Day->DailyWriting.Sections)
		TestTrue(TEXT("Real writing selection succeeds"), Writing->SelectOption(Section.SectionID, Section.Options[0].OptionID));
	FSubmittedDailyRecord Submitted;
	TestTrue(TEXT("Real writing submission commits"), Writing->SubmitCurrentDay(Submitted));
	TestTrue(TEXT("First clue is collected"), Clues->CollectClueWithContext(A->ClueID, 1, NAME_None, NAME_None));
	TestTrue(TEXT("Second clue is collected"), Clues->CollectClueWithContext(B->ClueID, 1, NAME_None, NAME_None));
	UInferenceDefinition* Unlocked = nullptr;
	TestTrue(TEXT("Real inference unlock succeeds"), Clues->TryUnlockInferenceFromPair(A->ClueID, B->ClueID, 1, Unlocked));
	TestEqual(TEXT("Inference resolves formal asset"), Unlocked, Inference);
	TestTrue(TEXT("Real dialogue starts"), Dialogue->StartDialogueDefinition(Definition));
	const FGuid FirstSession = Dialogue->GetNarrativeSessionID();
	TestTrue(TEXT("First authored choice accepted"), Dialogue->SelectDialogueChoice(TEXT("First")));
	Dialogue->CloseDialogueSession();
	TestTrue(TEXT("Second real dialogue session starts"), Dialogue->StartDialogueDefinition(Definition));
	TestTrue(TEXT("Repeated dialogue has a new session identity"), Dialogue->GetNarrativeSessionID() != FirstSession);
	TestTrue(TEXT("Later authored choice accepted"), Dialogue->SelectDialogueChoice(TEXT("Second")));
	Dialogue->CloseDialogueSession();
	TestFalse(TEXT("Writing transaction does not publish facts synchronously"), Fixture.Runtime->GetFactLedger().HasFact(WritingKey));
	TestFalse(TEXT("Inference transaction does not publish facts synchronously"), Fixture.Runtime->GetFactLedger().HasFact(InferenceKey));
	TestFalse(TEXT("Dialogue transaction does not publish facts synchronously"), Fixture.Runtime->GetFactLedger().HasFact(ChoiceKey));
	TestTrue(TEXT("Bridge flush imports actual committed events"), Fixture.Bridge->FlushGameplayEvents());
	for (const FStoryFactKey& Reward : Fixture.RewardKeys)
		TestTrue(TEXT("Live occurrence executes its configured reward"), Fixture.Runtime->GetFactLedger().HasFact(Reward));
	FStoryFactRecord Fact;
	TestTrue(TEXT("Writing option fact exists"), Fixture.Runtime->GetFactLedger().TryGetLatestFact(WritingKey, Fact));
	TestEqual(TEXT("Writing option uses authored option name"), Fact.Value.NameValue, FName(TEXT("Event.Default")));
	TestTrue(TEXT("Credibility fact exists"), Fixture.Runtime->GetFactLedger().TryGetLatestFact(GradeKey, Fact));
	TestEqual(TEXT("Credibility uses enum name"), Fact.Value.NameValue, FName(TEXT("Strong")));
	TestTrue(TEXT("Inference produced fact exists"), Fixture.Runtime->GetFactLedger().TryGetLatestFact(InferenceKey, Fact));
	TestTrue(TEXT("Inference retains original produced value"), Fact.Value == Inference->MakeProducedFactRecord(1).Value);
	TestTrue(TEXT("Latest choice exists"), Fixture.Runtime->GetFactLedger().TryGetLatestFact(ChoiceKey, Fact));
	TestEqual(TEXT("Latest same-key choice wins"), Fact.Value.NameValue, FName(TEXT("Second")));
	TestTrue(TEXT("Cancellation result exists"), Fixture.Runtime->GetFactLedger().TryGetLatestFact(ResultKey, Fact));
	TestEqual(TEXT("Closing is cancellation, not success"), Fact.Value.NameValue, FName(TEXT("Cancelled")));
	const int32 AppliedTruthful = State->GetValue(TEXT("Journal.Truthful"));
	TestEqual(TEXT("Writing effects applied once"), AppliedTruthful, 3);
	const int32 BeforeDuplicate = Fixture.Runtime->GetFactLedger().GetHistory().Num();
	if (!Dialogue->GetNarrativeEventHistory().IsEmpty())
		Dialogue->OnStoryEventNative.Broadcast(Dialogue->GetNarrativeEventHistory().Last());
	TestTrue(TEXT("Duplicate identity flush succeeds idempotently"), Fixture.Bridge->FlushGameplayEvents());
	TestEqual(TEXT("Dialogue event identity survives bridge forwarding"), Fixture.Runtime->GetFactLedger().GetHistory().Num(), BeforeDuplicate);

	Fixture.Bridge->StopCampaign();
	TestTrue(TEXT("Restart imports committed gameplay snapshot"), Fixture.Bridge->StartCampaign(Fixture.Campaign, Error));
	for (const FStoryFactKey& SnapshotKey : {WritingKey, GradeKey, InferenceKey, ChoiceKey, ResultKey})
		TestTrue(TEXT("Startup snapshot contains committed fact"), Fixture.Runtime->GetFactLedger().HasFact(SnapshotKey));
	Fixture.Runtime->GetFactLedger().TryGetLatestFact(ChoiceKey, Fact);
	TestEqual(TEXT("Startup dialogue history folds to latest choice"), Fact.Value.NameValue, FName(TEXT("Second")));
	for (const FStoryFactKey& Reward : Fixture.RewardKeys)
		TestFalse(TEXT("Snapshots never replay occurrence rewards"), Fixture.Runtime->GetFactLedger().HasFact(Reward));
	TestEqual(TEXT("Snapshot does not reapply writing contributions"), State->GetValue(TEXT("Journal.Truthful")), AppliedTruthful);
	TestTrue(TEXT("Idle flush after restart is safe"), Fixture.Bridge->FlushGameplayEvents());
	for (const FStoryFactKey& Reward : Fixture.RewardKeys)
		TestFalse(TEXT("No prior event remains queued after restart"), Fixture.Runtime->GetFactLedger().HasFact(Reward));
	return true;
}

#endif
