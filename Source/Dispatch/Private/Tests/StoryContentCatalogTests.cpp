#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Quest/ClueDefinition.h"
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
