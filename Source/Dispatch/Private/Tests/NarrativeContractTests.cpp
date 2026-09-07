#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/NarrativeRuleEvaluator.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"

namespace Dispatch::NarrativeContractTests
{
static UStoryEpisodeDefinition* Episode()
{
	UStoryEpisodeDefinition* Result = NewObject<UStoryEpisodeDefinition>();
	Result->EpisodeID = TEXT("Contract");
	Result->DefaultEntryID = TEXT("Start");
	FNarrativeNodeDefinition Start;
	Start.NodeID = TEXT("Start");
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Continue");
	Next.NextNodeID = TEXT("End");
	Next.bDefault = true;
	Start.Transitions.Add(Next);
	FNarrativeNodeDefinition End;
	End.NodeID = TEXT("End");
	End.Action.Type = ENarrativeActionType::CompleteEpisode;
	Result->Nodes = { Start, End };
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Result->Exits.Add(Exit);
	return Result;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNarrativeContractAuthoringTest,
	"Dispatch.Narrative.Contract.Authoring", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeContractAuthoringTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeContractTests;
	TArray<FText> Errors;
	UStoryEpisodeDefinition* Definition = Episode();
	TestTrue(TEXT("Baseline validates"), Definition->ValidateDefinition(Errors));
	Definition->Nodes[0].Action.Type = ENarrativeActionType::PresentLetter;
	TestFalse(TEXT("A letter action requires its DA"), Definition->ValidateDefinition(Errors));
	Definition->Nodes[0].Action.ContentAsset = NewObject<UClueDefinition>();
	TestFalse(TEXT("A clue cannot be used as a letter"), Definition->ValidateDefinition(Errors));
	Definition->Nodes[0].Action.ContentAsset = NewObject<ULetterDefinition>();
	TestTrue(TEXT("A correctly typed letter reference validates structurally"), Definition->ValidateDefinition(Errors));
	Definition = Episode();
	Definition->Nodes[0].Transitions[0].TransitionID = NAME_None;
	TestFalse(TEXT("Transition ID is required"), Definition->ValidateDefinition(Errors));
	Definition = Episode();
	FNarrativeTransitionDefinition Duplicate = Definition->Nodes[0].Transitions[0];
	Duplicate.bDefault = false;
	Definition->Nodes[0].Transitions.Add(Duplicate);
	TestFalse(TEXT("Transition IDs must be unique within a node"), Definition->ValidateDefinition(Errors));
	Definition = Episode();
	Definition->Nodes[0].Transitions[0].ConditionAlternatives.AddDefaulted();
	TestFalse(TEXT("Default branches cannot carry ignored conditions"), Definition->ValidateDefinition(Errors));
	Definition = Episode();
	Definition->DayNumber = -1;
	TestFalse(TEXT("Negative episode days are rejected"), Definition->ValidateDefinition(Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNarrativeContractCatalogTest,
	"Dispatch.Narrative.Contract.Catalog", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeContractCatalogTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeContractTests;
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->CampaignID = TEXT("ContractCampaign");
	Campaign->StartingEpisode = Episode();
	Campaign->Episodes.Add(Campaign->StartingEpisode);
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>();
	UClueDefinition* Clue = NewObject<UClueDefinition>();
	Clue->ClueID = TEXT("Evidence");
	Clue->Title = FText::FromString(TEXT("Evidence"));
	Campaign->StartingEpisode->Nodes[0].Action.Type = ENarrativeActionType::WaitForClue;
	Campaign->StartingEpisode->Nodes[0].Action.ContentAsset = Clue;
	TArray<FText> Errors;
	TestFalse(TEXT("Action references must be registered in the campaign catalog"), Campaign->ValidateDefinition(Errors));
	TestTrue(TEXT("Error identifies node and field"), Errors.ContainsByPredicate([](const FText& Error)
	{ return Error.ToString().Contains(TEXT("Start")) && Error.ToString().Contains(TEXT("ContentAsset")); }));
	Campaign->ContentCatalog->Clues.Add(Clue);
	TestTrue(TEXT("Registering the same DA repairs the reference"), Campaign->ValidateDefinition(Errors));
	Campaign->StartingEpisode->DayNumber = 8;
	TestFalse(TEXT("Default seven-day campaign rejects day eight"), Campaign->ValidateDefinition(Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNarrativeContractValueTest,
	"Dispatch.Narrative.Contract.Values", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeContractValueTest::RunTest(const FString& Parameters)
{
	FNarrativeFactLedger Ledger;
	FNarrativeCondition Condition;
	Condition.Key.SourceAsset = NewObject<UStoryEpisodeDefinition>();
	Condition.Key.Type = EStoryFactType::StoryValue;
	Condition.Key.SubID = TEXT("Counter");
	Condition.Comparison = ENarrativeComparison::IntegerEquals;
	Condition.ExpectedValue = FStoryFactValue::MakeInteger(1);
	Condition.bInvert = true;
	TestFalse(TEXT("Missing values are unknown, not a successful inverted comparison"), FNarrativeRuleEvaluator::Matches(Condition, Ledger));
	FStoryFactRecord Record;
	Record.Key = Condition.Key;
	Record.Value = FStoryFactValue::MakeBool(true);
	Ledger.RecordFact(Record);
	TestFalse(TEXT("Wrong actual value type cannot pass inversion"), FNarrativeRuleEvaluator::Matches(Condition, Ledger));
	Record.Value = FStoryFactValue::MakeInteger(MAX_int32);
	Ledger.RecordFact(Record);
	const int32 Before = Ledger.GetHistory().Num();
	FNarrativeEffect Effect;
	Effect.Key = Record.Key;
	Effect.EffectType = ENarrativeEffectType::AddIntegerFact;
	Effect.Value = FStoryFactValue::MakeInteger(1);
	TestFalse(TEXT("Integer overflow rejects settlement"), FNarrativeRuleEvaluator::ApplyEffects({ Effect }, 1, TEXT("Episode"), TEXT("Node"), Ledger));
	TestEqual(TEXT("Rejected settlement leaves history intact"), Ledger.GetHistory().Num(), Before);
	return true;
}

#endif
