#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Quest/InferenceDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueInferenceDefinitionTest,
	"Dispatch.Story.Content.Definitions.ClueInference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueInferenceDefinitionTest::RunTest(const FString& Parameters)
{
	UClueDefinition* A = NewObject<UClueDefinition>();
	A->ClueID = TEXT("Clue.A");
	A->Title = FText::FromString(TEXT("A"));
	A->Description = FText::FromString(TEXT("First clue"));
	A->SubjectID = TEXT("Subject.A");
	A->CategoryID = TEXT("Category.A");
	TArray<FText> Errors;
	TestTrue(TEXT("Complete clue validates"), A->ValidateStoryContent(Errors));
	TestTrue(TEXT("Complete clue emits no validation errors"), Errors.IsEmpty());
	const FClueDefinitionRow LegacyRow = A->MakeLegacyRow();
	TestEqual(TEXT("Legacy row keeps title"), LegacyRow.Title.ToString(), FString(TEXT("A")));
	TestEqual(TEXT("Legacy row keeps description"), LegacyRow.Description.ToString(), FString(TEXT("First clue")));
	TestEqual(TEXT("Legacy row keeps subject"), LegacyRow.SubjectID, A->SubjectID);
	TestEqual(TEXT("Legacy row keeps category"), LegacyRow.CategoryID, A->CategoryID);

	UClueDefinition* B = NewObject<UClueDefinition>();
	B->ClueID = TEXT("Clue.B");
	B->Title = FText::FromString(TEXT("B"));
	UClueDefinition* C = NewObject<UClueDefinition>();
	C->ClueID = TEXT("Clue.C");
	C->Title = FText::FromString(TEXT("C"));

	UInferenceDefinition* AB = NewObject<UInferenceDefinition>();
	AB->InferenceID = TEXT("Inference.AB");
	AB->Title = FText::FromString(TEXT("A plus B"));
	AB->RequiredClues = {A, B};
	TestTrue(TEXT("Pair matches forward"), AB->MatchesClues(TEXT("Clue.A"), TEXT("Clue.B")));
	TestTrue(TEXT("Pair matches reverse"), AB->MatchesClues(TEXT("Clue.B"), TEXT("Clue.A")));
	TestFalse(TEXT("Pair rejects equal clue IDs"), AB->MatchesClues(TEXT("Clue.A"), TEXT("Clue.A")));
	TestTrue(TEXT("Complete inference validates"), AB->ValidateStoryContent(Errors));

	UInferenceDefinition* Duplicate = NewObject<UInferenceDefinition>();
	Duplicate->InferenceID = TEXT("Inference.Duplicate");
	Duplicate->Title = FText::FromString(TEXT("Duplicate clue"));
	Duplicate->RequiredClues = {A, A};
	TestFalse(TEXT("Duplicate clue is rejected"), Duplicate->ValidateStoryContent(Errors));
	TestFalse(TEXT("Duplicate clue rejection describes the problem"), Errors.IsEmpty());

	UInferenceDefinition* ThreeClueInference = NewObject<UInferenceDefinition>();
	ThreeClueInference->InferenceID = TEXT("Inference.ABC");
	ThreeClueInference->Title = FText::FromString(TEXT("A plus B plus C"));
	ThreeClueInference->RequiredClues = {A, B, C};
	TestFalse(TEXT("Notebook inference definitions require exactly two clues"),
		ThreeClueInference->ValidateStoryContent(Errors));
	TestTrue(TEXT("Three-clue rejection explains the exact pair contract"),
		Errors.ContainsByPredicate([](const FText& Error)
		{
			return Error.ToString().Contains(TEXT("exactly two"));
		}));

	const FStoryFactRecord Fact = AB->MakeProducedFactRecord(3);
	TestEqual(TEXT("Fact type"), Fact.Key.Type, EStoryFactType::LeadUnlocked);
	TestEqual(TEXT("Fact source"), Fact.Key.SourceAsset.Get(), static_cast<UObject*>(AB));
	TestEqual(TEXT("Fact ID"), Fact.Key.SubID, AB->InferenceID);
	TestEqual(TEXT("Fact value type"), Fact.Value.ValueType, EStoryFactValueType::Boolean);
	TestTrue(TEXT("Fact is true"), Fact.Value.BoolValue);
	TestEqual(TEXT("Fact day"), Fact.DayNumber, 3);
	return true;
}

#endif
