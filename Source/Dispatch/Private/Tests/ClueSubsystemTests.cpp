#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/ReadableContentTypes.h"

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

#endif
