#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Commission/CommissionDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"

namespace Dispatch::StoryContentCatalogTests
{
UClueDefinition* MakeClue(const FName ID)
{
	UClueDefinition* Clue = NewObject<UClueDefinition>();
	Clue->ClueID = ID;
	Clue->Title = FText::FromName(ID);
	return Clue;
}

UInferenceDefinition* MakeInference(const FName ID, UClueDefinition* FirstClue, UClueDefinition* SecondClue)
{
	UInferenceDefinition* Inference = NewObject<UInferenceDefinition>();
	Inference->InferenceID = ID;
	Inference->Title = FText::FromName(ID);
	Inference->RequiredClues = {FirstClue, SecondClue};
	return Inference;
}

UCommissionDefinition* MakeCommission(const FName ID)
{
	UCommissionDefinition* Commission = NewObject<UCommissionDefinition>();
	Commission->CommissionID = ID;
	Commission->MaxPreparationSlots = 3;
	Commission->AllowedPreparationTypes = {ECommissionPreparationType::Clue};
	Commission->DefaultOutcomeID = TEXT("Outcome.Default");
	FCommissionBranchRule DefaultBranch;
	DefaultBranch.OutcomeID = Commission->DefaultOutcomeID;
	DefaultBranch.Outcome.OutcomeID = Commission->DefaultOutcomeID;
	Commission->Branches = {DefaultBranch};
	return Commission;
}

UDialogueDefinition* MakeOpenCommissionDialogue(UCommissionDefinition* Commission)
{
	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.OpenCommission");
	Dialogue->StartNodeID = TEXT("Start");

	FDialogueNodeDefinition Start;
	Start.NodeID = TEXT("Start");
	Start.Node.NodeType = EDialogueNodeType::LineNode;
	Start.Node.LineText = FText::FromString(TEXT("Open the commission."));
	Start.Node.NextNodeID = TEXT("Exit");
	FDialogueEffect OpenCommission;
	OpenCommission.Type = EDialogueEffectType::OpenCommission;
	OpenCommission.Commission = Commission;
	Start.Effects.Add(OpenCommission);

	FDialogueNodeDefinition Exit;
	Exit.NodeID = TEXT("Exit");
	Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Dialogue->Nodes = {Start, Exit};
	return Dialogue;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentCatalogTest,
	"Dispatch.Story.Content.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentCatalogTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryContentCatalogTests;

	UClueDefinition* ClueA = MakeClue(TEXT("Clue.A"));
	UClueDefinition* ClueB = MakeClue(TEXT("Clue.B"));
	UInferenceDefinition* InferenceAB = MakeInference(TEXT("Inference.AB"), ClueA, ClueB);

	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Clues = {ClueA, ClueB};
	Catalog->Inferences = {InferenceAB};
	TestTrue(TEXT("Registered clue is contained"), Catalog->ContainsContent(ClueA));
	TestEqual(TEXT("ID lookup returns clue"), Catalog->FindContentByID(TEXT("Clue.A")), static_cast<UObject*>(ClueA));
	TestEqual(TEXT("Catalog owns the runtime inference pair resolution"),
		Catalog->FindInferenceForPair(TEXT("Clue.B"), TEXT("Clue.A")), InferenceAB);
	TestNull(TEXT("Catalog rejects an empty clue ID when resolving an inference"),
		Catalog->FindInferenceForPair(NAME_None, TEXT("Clue.A")));
	TestEqual(TEXT("Catalog inference resolution follows FName case-insensitive identity"),
		Catalog->FindInferenceForPair(TEXT("clue.a"), TEXT("CLUE.B")), InferenceAB);

	TArray<TSoftObjectPtr<UObject>> AllContent;
	Catalog->GetAllContent(AllContent);
	TestEqual(TEXT("Typed arrays enumerate all registered content"), AllContent.Num(), 3);

	ULetterDefinition* DuplicateLetter = NewObject<ULetterDefinition>();
	DuplicateLetter->LetterID = TEXT("Clue.A");
	DuplicateLetter->Title = FText::FromString(TEXT("Duplicate"));
	UStoryContentCatalog* DuplicateCatalog = NewObject<UStoryContentCatalog>();
	DuplicateCatalog->Clues = {ClueA};
	DuplicateCatalog->Letters = {DuplicateLetter};
	TArray<FText> Errors;
	TestFalse(TEXT("Duplicate IDs across categories fail"), DuplicateCatalog->ValidateDefinition(Errors));

	UStoryContentCatalog* NullCatalog = NewObject<UStoryContentCatalog>();
	NullCatalog->Clues = {nullptr};
	TestFalse(TEXT("Null catalog entries fail"), NullCatalog->ValidateDefinition(Errors));

	UStoryContentCatalog* UnregisteredReferenceCatalog = NewObject<UStoryContentCatalog>();
	UnregisteredReferenceCatalog->Clues = {ClueA};
	UnregisteredReferenceCatalog->Inferences = {InferenceAB};
	TestFalse(TEXT("Inference requiring an unregistered clue fails"), UnregisteredReferenceCatalog->ValidateDefinition(Errors));

	UInferenceDefinition* DuplicatePairInference =
		MakeInference(TEXT("Inference.AB.Second"), ClueB, ClueA);
	UStoryContentCatalog* AmbiguousInferenceCatalog = NewObject<UStoryContentCatalog>();
	AmbiguousInferenceCatalog->Clues = {ClueA, ClueB};
	AmbiguousInferenceCatalog->Inferences = {InferenceAB, DuplicatePairInference};
	TestFalse(TEXT("Two inferences for the same unordered clue pair are rejected"),
		AmbiguousInferenceCatalog->ValidateDefinition(Errors));
	TestTrue(TEXT("Ambiguous pair validation explains that only the first can resolve"),
		Errors.ContainsByPredicate([](const FText& Error)
		{
			return Error.ToString().Contains(TEXT("same clue pair"));
		}));
	TestEqual(TEXT("Ambiguous runtime data deterministically keeps the first Catalog inference"),
		AmbiguousInferenceCatalog->FindInferenceForPair(TEXT("Clue.A"), TEXT("Clue.B")),
		InferenceAB);

	UClueDefinition* DelimitedA = MakeClue(TEXT("A"));
	UClueDefinition* DelimitedBC = MakeClue(TEXT("B|C"));
	UClueDefinition* DelimitedAB = MakeClue(TEXT("A|B"));
	UClueDefinition* DelimitedC = MakeClue(TEXT("C"));
	UInferenceDefinition* FirstDelimitedPair =
		MakeInference(TEXT("Inference.Delimited.First"), DelimitedA, DelimitedBC);
	UInferenceDefinition* SecondDelimitedPair =
		MakeInference(TEXT("Inference.Delimited.Second"), DelimitedAB, DelimitedC);
	UStoryContentCatalog* CollisionSafeCatalog = NewObject<UStoryContentCatalog>();
	CollisionSafeCatalog->Clues = {DelimitedA, DelimitedBC, DelimitedAB, DelimitedC};
	CollisionSafeCatalog->Inferences = {FirstDelimitedPair, SecondDelimitedPair};
	TestTrue(TEXT("Distinct clue pairs cannot collide through delimiter characters"),
		CollisionSafeCatalog->ValidateDefinition(Errors));

	UCommissionDefinition* ReferencedCommission = MakeCommission(TEXT("Commission.Referenced"));
	UDialogueDefinition* CommissionDialogue = MakeOpenCommissionDialogue(ReferencedCommission);
	UStoryContentCatalog* UnregisteredDialogueCommissionCatalog = NewObject<UStoryContentCatalog>();
	UnregisteredDialogueCommissionCatalog->Dialogues = {CommissionDialogue};
	TestFalse(TEXT("Dialogue OpenCommission reference must be registered"),
		UnregisteredDialogueCommissionCatalog->ValidateDefinition(Errors));
	TestTrue(TEXT("Unregistered reference diagnostic identifies the owning asset"),
		Errors.ContainsByPredicate([CommissionDialogue](const FText& Error)
		{
			return Error.ToString().Contains(CommissionDialogue->GetPathName());
		}));
	TestTrue(TEXT("Unregistered reference diagnostic identifies the exact authored field"),
		Errors.ContainsByPredicate([](const FText& Error)
		{
			return Error.ToString().Contains(TEXT("Nodes[0].Effects[0].Commission"));
		}));
	TestTrue(TEXT("Unregistered reference diagnostic identifies the referenced asset and reason"),
		Errors.ContainsByPredicate([ReferencedCommission](const FText& Error)
		{
			const FString Message = Error.ToString();
			return Message.Contains(ReferencedCommission->GetPathName())
				&& Message.Contains(TEXT("not registered"));
		}));

	UStoryContentCatalog* RegisteredDialogueCommissionCatalog = NewObject<UStoryContentCatalog>();
	RegisteredDialogueCommissionCatalog->Dialogues = {CommissionDialogue};
	RegisteredDialogueCommissionCatalog->Commissions = {ReferencedCommission};
	TestTrue(TEXT("Registered dialogue OpenCommission reference validates"),
		RegisteredDialogueCommissionCatalog->ValidateDefinition(Errors));

	UClueDefinition* MissingIDClue = NewObject<UClueDefinition>();
	MissingIDClue->Title = FText::FromString(TEXT("Missing ID"));
	UStoryContentCatalog* InvalidChildCatalog = NewObject<UStoryContentCatalog>();
	InvalidChildCatalog->Clues = {MissingIDClue};
	TestFalse(TEXT("Invalid child definition fails"), InvalidChildCatalog->ValidateDefinition(Errors));
	FDataValidationContext InvalidChildContext;
	TestEqual(TEXT("Editor validation rejects an invalid catalog"),
		InvalidChildCatalog->IsDataValid(InvalidChildContext), EDataValidationResult::Invalid);
	TestEqual(TEXT("Editor validation forwards each catalog error"), InvalidChildContext.GetNumErrors(), uint32(2));

	return true;
}

#endif
