#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/ReadableContentTypes.h"
#include "Story/Content/StoryContentCatalog.h"

namespace ClueSubsystemTests
{
UDataTable* MakeClueTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();

	FClueDefinitionRow Definition;
	Definition.Title = FText::FromString(TEXT("Merchant did not return"));
	Definition.Description = FText::FromString(TEXT("The merchant was absent in the morning."));
	Definition.SubjectID = TEXT("Person.Merchant");
	Definition.CategoryID = TEXT("Event");
	Table->AddRow(TEXT("Clue.Day01.MerchantMissing"), Definition);
	return Table;
}

UStoryContentCatalog* MakeCatalog(UClueDefinition*& OutClueA, UClueDefinition*& OutClueB,
	UInferenceDefinition*& OutInferenceAB)
{
	OutClueA = NewObject<UClueDefinition>();
	OutClueA->ClueID = TEXT("Clue.A");
	OutClueA->Title = FText::FromString(TEXT("Catalog A"));

	OutClueB = NewObject<UClueDefinition>();
	OutClueB->ClueID = TEXT("Clue.B");
	OutClueB->Title = FText::FromString(TEXT("Catalog B"));

	OutInferenceAB = NewObject<UInferenceDefinition>();
	OutInferenceAB->InferenceID = TEXT("Inference.AB");
	OutInferenceAB->Title = FText::FromString(TEXT("A plus B"));
	OutInferenceAB->RequiredClues = {OutClueA, OutClueB};

	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Clues = {OutClueA, OutClueB};
	Catalog->Inferences = {OutInferenceAB};
	return Catalog;
}

UDataTable* MakeCatalogConflictTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();

	FClueDefinitionRow CatalogConflict;
	CatalogConflict.Title = FText::FromString(TEXT("Legacy A"));
	Table->AddRow(TEXT("Clue.A"), CatalogConflict);

	FClueDefinitionRow LegacyOnly;
	LegacyOnly.Title = FText::FromString(TEXT("Legacy Only"));
	Table->AddRow(TEXT("Clue.Legacy"), LegacyOnly);
	return Table;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueSubsystemCollectionTest,
	"Dispatch.Quest.Clue.Collection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueSubsystemCollectionTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* System = NewObject<UClueSubsystem>(GameInstance);
	System->SetClueTableForTesting(ClueSubsystemTests::MakeClueTable());

	int32 BroadcastCount = 0;
	System->OnClueCollectedNative.AddLambda([&BroadcastCount](FName) { ++BroadcastCount; });

	TestFalse(TEXT("Empty clue ID is rejected"), System->CollectClue(NAME_None));
	AddExpectedError(TEXT("Unknown clue ID"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Unknown clue ID is rejected"), System->CollectClue(TEXT("Clue.Unknown")));
	TestTrue(TEXT("Known clue definition exists"), System->HasClueDefinition(TEXT("Clue.Day01.MerchantMissing")));
	TestTrue(TEXT("Known clue collects"), System->CollectClue(TEXT("Clue.Day01.MerchantMissing")));
	TestTrue(TEXT("Collected state is retained"), System->HasClue(TEXT("Clue.Day01.MerchantMissing")));
	TestTrue(TEXT("Duplicate collection is idempotently successful"), System->CollectClue(TEXT("Clue.Day01.MerchantMissing")));
	TestEqual(TEXT("First acquisition broadcasts exactly once"), BroadcastCount, 1);
	TestEqual(TEXT("Collected list contains one ID"), System->GetCollectedClueIDs().Num(), 1);

	FClueDefinitionRow Resolved;
	TestTrue(TEXT("Known definition resolves"), System->FindClueDefinition(TEXT("Clue.Day01.MerchantMissing"), Resolved));
	TestEqual(TEXT("Resolved definition preserves title"), Resolved.Title.ToString(), FString(TEXT("Merchant did not return")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueSubsystemMissingTableTest,
	"Dispatch.Quest.Clue.MissingTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueSubsystemMissingTableTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* System = NewObject<UClueSubsystem>(GameInstance);
	System->SetClueTableForTesting(nullptr);

	AddExpectedError(TEXT("Clue table is not configured"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Collection fails safely without clue definitions"), System->CollectClue(TEXT("Clue.Day01.MerchantMissing")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueSubsystemCatalogResolutionTest,
	"Dispatch.Clue.Catalog.Resolution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueSubsystemCatalogResolutionTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	UClueDefinition* ClueA = nullptr;
	UClueDefinition* ClueB = nullptr;
	UInferenceDefinition* InferenceAB = nullptr;
	UStoryContentCatalog* Catalog = ClueSubsystemTests::MakeCatalog(ClueA, ClueB, InferenceAB);
	Clues->SetClueTableForTesting(ClueSubsystemTests::MakeCatalogConflictTable());
	Clues->SetContentCatalog(Catalog);

	TestEqual(TEXT("Catalog clue asset resolves"), Clues->FindClueDefinitionAsset(TEXT("Clue.A")), ClueA);
	TestTrue(TEXT("Catalog clue can be collected"),
		Clues->CollectClueWithContext(TEXT("Clue.A"), 1, TEXT("Preview"), NAME_None));
	FClueDefinitionRow Row;
	TestTrue(TEXT("Catalog definition wins over a same-ID legacy row"), Clues->FindClueDefinition(TEXT("Clue.A"), Row));
	TestEqual(TEXT("Catalog title wins"), Row.Title.ToString(), FString(TEXT("Catalog A")));
	TestEqual(TEXT("Catalog inference matches reverse pair"),
		Clues->FindInferenceForPair(TEXT("Clue.B"), TEXT("Clue.A")), InferenceAB);
	TestEqual(TEXT("Subsystem uses the Catalog's exact inference resolver"),
		Clues->FindInferenceForPair(TEXT("Clue.A"), TEXT("Clue.B")),
		Catalog->FindInferenceForPair(TEXT("Clue.A"), TEXT("Clue.B")));
	UInferenceDefinition* Unlocked = nullptr;
	TestFalse(TEXT("Inference requires both collected clues"),
		Clues->TryUnlockInferenceFromPair(TEXT("Clue.A"), TEXT("Clue.B"), 1, Unlocked));
	TestFalse(TEXT("Inference rejects identical clue IDs"),
		Clues->TryUnlockInferenceFromPair(TEXT("Clue.A"), TEXT("Clue.A"), 1, Unlocked));

	TestTrue(TEXT("Second catalog clue can be collected"), Clues->CollectClue(TEXT("Clue.B")));
	TestTrue(TEXT("Reverse pair unlocks inference"),
		Clues->TryUnlockInferenceFromPair(TEXT("Clue.B"), TEXT("Clue.A"), 1, Unlocked));
	TestEqual(TEXT("Unlocked definition"), Unlocked, InferenceAB);
	TestTrue(TEXT("Inference is queryable"), Clues->HasInference(TEXT("Inference.AB")));
	TestEqual(TEXT("Inference is stored once"), Clues->GetUnlockedInferenceIDs().Num(), 1);
	TestTrue(TEXT("Inference unlock is idempotent"),
		Clues->TryUnlockInferenceFromPair(TEXT("Clue.A"), TEXT("Clue.B"), 2, Unlocked));
	TestEqual(TEXT("Idempotent inference keeps the same definition"), Unlocked, InferenceAB);
	TestEqual(TEXT("Inference remains stored once"), Clues->GetUnlockedInferenceIDs().Num(), 1);
	const TArray<FUnlockedInferenceRecord> InferenceRecords = Clues->GetUnlockedInferenceRecords();
	const FUnlockedInferenceRecord* InferenceRecord = InferenceRecords.FindByPredicate(
		[](const FUnlockedInferenceRecord& Record) { return Record.InferenceID == TEXT("Inference.AB"); });
	TestNotNull(TEXT("Unlocked inference exposes a record"), InferenceRecord);
	if (InferenceRecord)
	{
		TestEqual(TEXT("Idempotent inference keeps the first unlock day"), InferenceRecord->UnlockedDay, 1);
		TestEqual(TEXT("Idempotent inference keeps the first fact day"), InferenceRecord->ProducedFact.DayNumber, 1);
		TestEqual(TEXT("Inference fact remains owned by its definition"),
			InferenceRecord->ProducedFact.Key.SourceAsset.Get(), static_cast<UObject*>(InferenceAB));
	}
	UClueDefinition* ClueC = NewObject<UClueDefinition>();
	ClueC->ClueID = TEXT("Clue.C");
	ClueC->Title = FText::FromString(TEXT("Catalog C"));
	Catalog->Clues.Add(ClueC);
	TestTrue(TEXT("Unmatched catalog clue is collected"), Clues->CollectClue(TEXT("Clue.C")));
	TestFalse(TEXT("Collected clues without an inference pair are rejected"),
		Clues->TryUnlockInferenceFromPair(TEXT("Clue.A"), TEXT("Clue.C"), 1, Unlocked));

	UClueSubsystem* LegacyOnlyClues = NewObject<UClueSubsystem>(GameInstance);
	LegacyOnlyClues->SetClueTableForTesting(ClueSubsystemTests::MakeCatalogConflictTable());
	LegacyOnlyClues->SetContentCatalog(Catalog);
	TestTrue(TEXT("Legacy table remains a fallback"), LegacyOnlyClues->CollectClue(TEXT("Clue.Legacy")));
	return true;
}

#endif
