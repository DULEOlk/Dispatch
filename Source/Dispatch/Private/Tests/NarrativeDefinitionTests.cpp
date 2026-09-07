#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"

namespace Dispatch::NarrativeDefinitionTests
{
static FNarrativeTransitionDefinition Transition(
	const TCHAR* TransitionID,
	const TCHAR* NextNodeID,
	const bool bDefault = true)
{
	FNarrativeTransitionDefinition Result;
	Result.TransitionID = TransitionID;
	Result.NextNodeID = NextNodeID;
	Result.bDefault = bDefault;
	return Result;
}

static FNarrativeNodeDefinition Node(const TCHAR* NodeID, const ENarrativeActionType ActionType)
{
	FNarrativeNodeDefinition Result;
	Result.NodeID = NodeID;
	Result.Action.Type = ActionType;
	return Result;
}

static UStoryEpisodeDefinition* ValidEpisode(const TCHAR* EpisodeID = TEXT("Episode_One"))
{
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
	Episode->EpisodeID = EpisodeID;
	Episode->DayNumber = 1;
	Episode->DefaultEntryID = TEXT("Start");
	Episode->NamedEntries.Add(TEXT("Resume"), TEXT("End"));

	FNarrativeNodeDefinition Start = Node(TEXT("Start"), ENarrativeActionType::None);
	Start.Transitions.Add(Transition(TEXT("ToEnd"), TEXT("End")));
	FNarrativeNodeDefinition End = Node(TEXT("End"), ENarrativeActionType::CompleteEpisode);
	End.Action.ContextID = TEXT("Continue");
	Episode->Nodes = { Start, End };

	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Continue");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	return Episode;
}

static UStoryCampaignDefinition* ValidCampaign()
{
	UStoryEpisodeDefinition* FirstEpisode = ValidEpisode(TEXT("Episode_One"));
	UStoryEpisodeDefinition* SecondEpisode = ValidEpisode(TEXT("Episode_Two"));
	SecondEpisode->DayNumber = 2;
	FirstEpisode->Exits[0].NextEpisode = SecondEpisode;

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->CampaignID = TEXT("Campaign_One");
	Campaign->StartingEpisode = FirstEpisode;
	Campaign->StartingEntryID = TEXT("Resume");
	Campaign->Episodes = { FirstEpisode, SecondEpisode };
	return Campaign;
}

static FStoryFactKey GateKey()
{
	FStoryFactKey Key;
	Key.Type = EStoryFactType::StoryValue;
	Key.SourceAsset = TSoftObjectPtr<UObject>(
		FSoftObjectPath(TEXT("/Game/Test/DA_EpisodeGate.DA_EpisodeGate")));
	Key.SubID = TEXT("GateOpen");
	return Key;
}

static FNarrativeConditionSet GateCondition()
{
	FNarrativeCondition Condition;
	Condition.Key = GateKey();
	Condition.Comparison = ENarrativeComparison::BoolEquals;
	Condition.ExpectedValue = FStoryFactValue::MakeBool(true);
	FNarrativeConditionSet Set;
	Set.AllConditions.Add(Condition);
	return Set;
}

static FString ErrorsToString(const TArray<FText>& Errors)
{
	FString Result;
	for (const FText& Error : Errors)
	{
		if (!Result.IsEmpty())
		{
			Result += TEXT(" | ");
		}
		Result += Error.ToString();
	}
	return Result;
}

static void ExpectInvalid(
	FAutomationTestBase& Test,
	UStoryEpisodeDefinition* Episode,
	const TCHAR* CaseLabel,
	const TCHAR* RequiredIdentifier)
{
	TArray<FText> Errors;
	Test.TestFalse(CaseLabel, Episode->ValidateDefinition(Errors));
	const FString CombinedErrors = ErrorsToString(Errors);
	Test.TestTrue(
		*FString::Printf(TEXT("%s identifies '%s' in: %s"), CaseLabel, RequiredIdentifier, *CombinedErrors),
		CombinedErrors.Contains(RequiredIdentifier));
}

static void ExpectCampaignInvalid(
	FAutomationTestBase& Test,
	UStoryCampaignDefinition* Campaign,
	const TCHAR* CaseLabel,
	const TCHAR* RequiredIdentifier)
{
	TArray<FText> Errors;
	Test.TestFalse(CaseLabel, Campaign->ValidateDefinition(Errors));
	const FString CombinedErrors = ErrorsToString(Errors);
	Test.TestTrue(
		*FString::Printf(TEXT("%s identifies '%s' in: %s"), CaseLabel, RequiredIdentifier, *CombinedErrors),
		CombinedErrors.Contains(RequiredIdentifier));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeEpisodeQueryTest,
	"Dispatch.Narrative.Definitions.Queries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeEpisodeQueryTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeDefinitionTests;

	UStoryEpisodeDefinition* Episode = ValidEpisode();
	TestNotNull(TEXT("FindNode returns a defined node"), Episode->FindNode(TEXT("Start")));
	TestNull(TEXT("FindNode rejects an undefined node"), Episode->FindNode(TEXT("Missing")));
	TestEqual(TEXT("NAME_None resolves the default entry"), Episode->ResolveEntryNodeID(NAME_None), FName(TEXT("Start")));
	TestEqual(TEXT("A named-entry key resolves its node"), Episode->ResolveEntryNodeID(TEXT("Resume")), FName(TEXT("End")));
	TestTrue(TEXT("An arbitrary node ID cannot be used as an external entry"), Episode->ResolveEntryNodeID(TEXT("End")).IsNone());

	FNarrativeEpisodeExitDefinition Low;
	Low.ExitID = TEXT("Low");
	Low.Priority = 10;
	Low.ConditionAlternatives.Add(GateCondition());
	FNarrativeEpisodeExitDefinition High = Low;
	High.ExitID = TEXT("High");
	High.Priority = 20;
	Episode->Exits.Insert(Low, 0);
	Episode->Exits.Insert(High, 1);

	FNarrativeFactLedger EmptyLedger;
	const FNarrativeEpisodeExitDefinition* Selected = Episode->SelectExit(TEXT("High"), EmptyLedger);
	TestNotNull(TEXT("An explicit exit is selected without evaluating its condition"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("Explicit selection returns the requested exit"), Selected->ExitID, FName(TEXT("High")));
	}
	TestNull(TEXT("An undefined explicit exit is rejected"), Episode->SelectExit(TEXT("MissingExit"), EmptyLedger));

	Selected = Episode->SelectExit(NAME_None, EmptyLedger);
	TestNotNull(TEXT("The default exit is selected when no conditional exit matches"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("Conditional selection falls back to the default"), Selected->ExitID, FName(TEXT("Continue")));
	}

	FNarrativeFactLedger OpenLedger;
	FStoryFactRecord GateRecord;
	GateRecord.Key = GateKey();
	GateRecord.Value = FStoryFactValue::MakeBool(true);
	OpenLedger.RecordFact(GateRecord);
	Selected = Episode->SelectExit(NAME_None, OpenLedger);
	TestNotNull(TEXT("A satisfied conditional exit is selected"), Selected);
	if (Selected != nullptr)
	{
		TestEqual(TEXT("The highest-priority satisfied exit wins"), Selected->ExitID, FName(TEXT("High")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeEpisodeReferenceValidationTest,
	"Dispatch.Narrative.Definitions.ReferenceValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeEpisodeReferenceValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeDefinitionTests;

	UStoryEpisodeDefinition* Episode = ValidEpisode();
	TArray<FText> Errors;
	TestTrue(TEXT("A complete reachable episode definition validates"), Episode->ValidateDefinition(Errors));
	TestEqual(TEXT("A valid episode emits no validation errors"), Errors.Num(), 0);

	Episode = ValidEpisode(TEXT("Episode_UnconfiguredSetFact"));
	Episode->Nodes[0].EntryEffects.Add(FNarrativeEffect());
	ExpectInvalid(*this, Episode, TEXT("An unconfigured SetFact entry effect is rejected"), TEXT("Start"));

	Episode = ValidEpisode(TEXT("Episode_InvalidEntryCondition"));
	FNarrativeConditionSet InvalidEntryConditions;
	FNarrativeCondition InvalidEntryCondition;
	InvalidEntryCondition.Comparison = ENarrativeComparison::BoolEquals;
	InvalidEntryCondition.ExpectedValue = FStoryFactValue::MakeBool(true);
	InvalidEntryConditions.AllConditions.Add(InvalidEntryCondition);
	Episode->Nodes[0].EntryConditionAlternatives.Add(InvalidEntryConditions);
	ExpectInvalid(*this, Episode, TEXT("A node-entry condition with an invalid key is rejected"), TEXT("Start"));

	Episode = ValidEpisode(TEXT("Episode_InvalidTransitionCondition"));
	FNarrativeConditionSet InvalidTransitionConditions;
	FNarrativeCondition InvalidTransitionCondition;
	InvalidTransitionCondition.Key = GateKey();
	InvalidTransitionCondition.Comparison = ENarrativeComparison::IntegerEquals;
	InvalidTransitionCondition.ExpectedValue = FStoryFactValue::MakeBool(true);
	InvalidTransitionConditions.AllConditions.Add(InvalidTransitionCondition);
	Episode->Nodes[0].Transitions[0].ConditionAlternatives.Add(InvalidTransitionConditions);
	ExpectInvalid(*this, Episode, TEXT("A transition condition with the wrong expected type is rejected"), TEXT("ToEnd"));

	Episode = ValidEpisode(TEXT("Episode_InvalidExitCondition"));
	FNarrativeConditionSet InvalidExitConditions;
	FNarrativeCondition InvalidExitCondition;
	InvalidExitCondition.Key = GateKey();
	InvalidExitCondition.Comparison = ENarrativeComparison::NameEquals;
	InvalidExitCondition.ExpectedValue = FStoryFactValue::MakeInteger(1);
	InvalidExitConditions.AllConditions.Add(InvalidExitCondition);
	Episode->Exits[0].ConditionAlternatives.Add(InvalidExitConditions);
	ExpectInvalid(*this, Episode, TEXT("An episode-exit condition with the wrong expected type is rejected"), TEXT("Continue"));

	Episode = ValidEpisode(TEXT("Episode_RuntimeOwnedNodeEffect"));
	FNarrativeEffect RuntimeOwnedEffect;
	RuntimeOwnedEffect.Key = GateKey();
	RuntimeOwnedEffect.Key.Type = EStoryFactType::NodeCompleted;
	RuntimeOwnedEffect.Value = FStoryFactValue::MakeBool(true);
	Episode->Nodes[0].CompletionEffects.Add(RuntimeOwnedEffect);
	ExpectInvalid(*this, Episode, TEXT("A node effect cannot author NodeCompleted"), TEXT("Start"));

	Episode = ValidEpisode(TEXT("Episode_RuntimeOwnedExitEffect"));
	RuntimeOwnedEffect.Key.Type = EStoryFactType::EpisodeExit;
	Episode->Exits[0].Effects.Add(RuntimeOwnedEffect);
	ExpectInvalid(*this, Episode, TEXT("An exit effect cannot author EpisodeExit"), TEXT("Continue"));

	Episode = ValidEpisode(TEXT("Episode_DuplicateNode"));
	const FNarrativeNodeDefinition DuplicateNode = Episode->Nodes[0];
	Episode->Nodes.Add(DuplicateNode);
	ExpectInvalid(*this, Episode, TEXT("Duplicate node IDs are rejected"), TEXT("Start"));

	Episode = ValidEpisode(TEXT("Episode_MissingDefault"));
	Episode->DefaultEntryID = TEXT("MissingDefault");
	ExpectInvalid(*this, Episode, TEXT("A missing default entry target is rejected"), TEXT("MissingDefault"));

	Episode = ValidEpisode(TEXT("Episode_BrokenNamedEntry"));
	Episode->NamedEntries.Add(TEXT("BrokenResume"), TEXT("MissingNamedTarget"));
	ExpectInvalid(*this, Episode, TEXT("A named entry with a missing target is rejected"), TEXT("BrokenResume"));

	Episode = ValidEpisode(TEXT("Episode_BrokenTransition"));
	Episode->Nodes[0].Transitions[0].TransitionID = TEXT("BrokenTransition");
	Episode->Nodes[0].Transitions[0].NextNodeID = TEXT("MissingTransitionTarget");
	ExpectInvalid(*this, Episode, TEXT("A transition with a missing target is rejected"), TEXT("BrokenTransition"));

	Episode = ValidEpisode(TEXT("Episode_BrokenFailure"));
	Episode->Nodes[0].FailureNodeID = TEXT("MissingFailureTarget");
	ExpectInvalid(*this, Episode, TEXT("A failure edge with a missing target is rejected"), TEXT("MissingFailureTarget"));

	Episode = ValidEpisode(TEXT("Episode_TwoDefaults"));
	Episode->Nodes[0].Transitions.Add(Transition(TEXT("OtherDefault"), TEXT("End")));
	ExpectInvalid(*this, Episode, TEXT("Multiple default transitions on one node are rejected"), TEXT("OtherDefault"));

	Episode = ValidEpisode(TEXT("Episode_NoNodeExit"));
	Episode->Nodes[0].Transitions.Reset();
	ExpectInvalid(*this, Episode, TEXT("A non-completion node without an outgoing edge is rejected"), TEXT("Start"));

	Episode = ValidEpisode(TEXT("Episode_MissingExit"));
	Episode->Exits.Reset();
	ExpectInvalid(*this, Episode, TEXT("A completion node without its explicit episode exit is rejected"), TEXT("Continue"));

	Episode = ValidEpisode(TEXT("Episode_DuplicateExit"));
	const FNarrativeEpisodeExitDefinition DuplicateExit = Episode->Exits[0];
	Episode->Exits.Add(DuplicateExit);
	ExpectInvalid(*this, Episode, TEXT("Duplicate episode exit IDs are rejected"), TEXT("Continue"));

	Episode = ValidEpisode(TEXT("Episode_TwoDefaultExits"));
	FNarrativeEpisodeExitDefinition OtherDefaultExit;
	OtherDefaultExit.ExitID = TEXT("OtherDefaultExit");
	OtherDefaultExit.bDefault = true;
	Episode->Exits.Add(OtherDefaultExit);
	ExpectInvalid(*this, Episode, TEXT("Multiple default episode exits are rejected"), TEXT("OtherDefaultExit"));

	UStoryEpisodeDefinition* NextEpisode = ValidEpisode(TEXT("Episode_Two"));
	Episode = ValidEpisode(TEXT("Episode_BrokenNextEntry"));
	Episode->Exits[0].NextEpisode = NextEpisode;
	Episode->Exits[0].NextEntryID = TEXT("MissingNamedEntry");
	ExpectInvalid(*this, Episode, TEXT("A cross-episode exit with an invalid named entry is rejected"), TEXT("MissingNamedEntry"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeEpisodeGraphValidationTest,
	"Dispatch.Narrative.Definitions.GraphValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeEpisodeGraphValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeDefinitionTests;

	UStoryEpisodeDefinition* Episode = ValidEpisode(TEXT("Episode_Unreachable"));
	FNarrativeNodeDefinition Orphan = Node(TEXT("Orphan"), ENarrativeActionType::CompleteEpisode);
	Orphan.Action.ContextID = TEXT("Continue");
	Episode->Nodes.Add(Orphan);
	ExpectInvalid(*this, Episode, TEXT("A node unreachable from every entry is rejected"), TEXT("Orphan"));

	Episode = ValidEpisode(TEXT("Episode_ImmediateLoop"));
	Episode->Nodes[0].Transitions[0] = Transition(TEXT("LoopNow"), TEXT("Start"));
	ExpectInvalid(*this, Episode, TEXT("A synchronous None-action cycle is rejected"), TEXT("LoopNow"));

	Episode = ValidEpisode(TEXT("Episode_ExternalWaitCycle"));
	Episode->Nodes[0].Action.Type = ENarrativeActionType::WaitForClue;
	Episode->Nodes[0].Action.ContentAsset = NewObject<UClueDefinition>();
	Episode->Nodes[0].Transitions[0] = Transition(TEXT("WaitAgain"), TEXT("Start"));
	TArray<FText> Errors;
	TestTrue(TEXT("A cycle that waits for an external action validates"), Episode->ValidateDefinition(Errors));
	TestEqual(TEXT("An externally waiting cycle emits no validation errors"), Errors.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeCampaignQueryTest,
	"Dispatch.Narrative.Definitions.CampaignQueries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeCampaignQueryTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeDefinitionTests;

	UStoryCampaignDefinition* Campaign = ValidCampaign();
	TestEqual(
		TEXT("An episode ID resolves to its listed episode"),
		Campaign->FindEpisode(TEXT("Episode_One")),
		Campaign->Episodes[0].Get());
	TestNull(TEXT("An unknown episode ID returns null"), Campaign->FindEpisode(TEXT("MissingEpisode")));
	TestNull(TEXT("An empty episode ID returns null"), Campaign->FindEpisode(NAME_None));
	TestEqual(
		TEXT("A non-zero day resolves to its listed episode"),
		Campaign->FindEpisodeForDay(2),
		Campaign->Episodes[1].Get());
	TestNull(TEXT("An unknown day returns null"), Campaign->FindEpisodeForDay(3));
	TestNull(TEXT("Day zero does not resolve an episode"), Campaign->FindEpisodeForDay(0));

	TArray<FText> Errors;
	TestTrue(TEXT("A complete campaign validates"), Campaign->ValidateDefinition(Errors));
	TestEqual(TEXT("A valid campaign emits no validation errors"), Errors.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeCampaignReferenceValidationTest,
	"Dispatch.Narrative.Definitions.CampaignReferenceValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeCampaignReferenceValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeDefinitionTests;

	UStoryCampaignDefinition* MissingCatalog = ValidCampaign();
	TArray<FText> Errors;
	TestTrue(TEXT("Legacy campaign without a catalog remains runtime-compatible"), MissingCatalog->ValidateDefinition(Errors));

	UStoryContentCatalog* EmptyCatalog = NewObject<UStoryContentCatalog>();
	UStoryCampaignDefinition* ValidCampaignWithCatalog = ValidCampaign();
	ValidCampaignWithCatalog->ContentCatalog = EmptyCatalog;
	TestTrue(TEXT("A campaign with a valid empty catalog validates"), ValidCampaignWithCatalog->ValidateDefinition(Errors));

	UStoryContentCatalog* InvalidCatalog = NewObject<UStoryContentCatalog>();
	InvalidCatalog->Letters.Add(nullptr);
	UStoryCampaignDefinition* InvalidCatalogCampaign = ValidCampaign();
	InvalidCatalogCampaign->ContentCatalog = InvalidCatalog;
	TestFalse(TEXT("Campaign with an invalid catalog is invalid"), InvalidCatalogCampaign->ValidateDefinition(Errors));

	UStoryCampaignDefinition* ValidCampaignWithOptionalRoot = ValidCampaignWithCatalog;
	ValidCampaignWithOptionalRoot->RootStateTree = nullptr;
	TestTrue(TEXT("Root StateTree is optional during the editor-foundation phase"), ValidCampaignWithOptionalRoot->ValidateDefinition(Errors));

	UStoryCampaignDefinition* Campaign = ValidCampaign();
	Campaign->StartingEpisode = nullptr;
	ExpectCampaignInvalid(*this, Campaign, TEXT("A missing starting episode is rejected"), TEXT("StartingEpisode"));

	Campaign = ValidCampaign();
	Campaign->StartingEntryID = TEXT("MissingEntry");
	ExpectCampaignInvalid(*this, Campaign, TEXT("A missing starting entry is rejected"), TEXT("MissingEntry"));

	Campaign = ValidCampaign();
	Campaign->Episodes.Add(nullptr);
	ExpectCampaignInvalid(*this, Campaign, TEXT("A null episode reference is rejected"), TEXT("index 2"));

	Campaign = ValidCampaign();
	Campaign->Episodes[1]->EpisodeID = TEXT("Episode_One");
	ExpectCampaignInvalid(*this, Campaign, TEXT("Duplicate episode IDs are rejected"), TEXT("Episode_One"));

	Campaign = ValidCampaign();
	Campaign->Episodes[1]->DayNumber = 1;
	ExpectCampaignInvalid(*this, Campaign, TEXT("Duplicate non-zero day numbers are rejected"), TEXT("DayNumber 1"));

	Campaign = ValidCampaign();
	Campaign->Episodes[1]->DefaultEntryID = TEXT("MissingChildEntry");
	ExpectCampaignInvalid(*this, Campaign, TEXT("An invalid child episode is rejected"), TEXT("MissingChildEntry"));

	Campaign = ValidCampaign();
	UStoryEpisodeDefinition* ExternalEpisode = ValidEpisode(TEXT("ExternalEpisode"));
	Campaign->Episodes[0]->Exits[0].NextEpisode = ExternalEpisode;
	ExpectCampaignInvalid(*this, Campaign, TEXT("An exit target outside the campaign is rejected"), TEXT("ExternalEpisode"));
	return true;
}

#endif
