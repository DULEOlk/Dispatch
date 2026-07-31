#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Quest/QuestContentSubsystem.h"
#include "Quest/ReadableContentTypes.h"

namespace QuestContentSubsystemTests
{
UDataTable* MakeClueTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();

	FClueDefinitionRow MerchantMissing;
	MerchantMissing.Title = FText::FromString(TEXT("Merchant did not return"));
	MerchantMissing.Description = FText::FromString(TEXT("The merchant was absent in the morning."));
	MerchantMissing.SubjectID = TEXT("Person.Merchant");
	MerchantMissing.CategoryID = TEXT("Event");
	Table->AddRow(TEXT("Clue.Day01.MerchantMissing"), MerchantMissing);
	return Table;
}

UDataTable* MakeDocumentTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FReadableDocumentRow::StaticStruct();

	FReadableDocumentRow Document;

	FReadableTextSegment Prefix;
	Prefix.Text = FText::FromString(TEXT("Look <here> & \"now\": "));

	FReadableTextSegment Clue;
	Clue.Text = FText::FromString(TEXT("merchant <missing>"));
	Clue.bIsClue = true;
	Clue.ClueID = TEXT("Clue.Day01.MerchantMissing");

	FReadableTextSegment InvalidClue;
	InvalidClue.Text = FText::FromString(TEXT(" unknown & clue"));
	InvalidClue.bIsClue = true;
	InvalidClue.ClueID = TEXT("Clue.Unknown");

	Document.Segments = {Prefix, Clue, InvalidClue};
	Table->AddRow(TEXT("Document.Day01.MerchantNotice"), Document);
	return Table;
}

UDataTable* MakeQuestTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FQuestContentRow::StaticStruct();

	FQuestContentRow Quest;
	Quest.Title = FText::FromString(TEXT("Find the missing merchant"));
	Quest.QuestSummary = FText::FromString(TEXT("Trace the missing merchant."));
	Quest.QuestMeta = FText::FromString(TEXT("Innkeeper / North Forest / 20 coins"));
	Quest.QuestLocation = FText::FromString(TEXT("North Forest"));
	Quest.QuestListIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_MerchantList.T_MerchantList")));
	Quest.QuestDetailImage = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_MerchantDetail.T_MerchantDetail")));
	Quest.QuestMapImage = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_MerchantMap.T_MerchantMap")));
	Quest.DocumentID = TEXT("Document.Day01.MerchantNotice");
	Table->AddRow(TEXT("Quest.Day01.MerchantMissing"), Quest);
	return Table;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestContentDocumentRenderingTest,
	"Dispatch.Quest.Content.DocumentRendering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestContentDocumentRenderingTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestContentSubsystem* System = NewObject<UQuestContentSubsystem>(GameInstance);
	System->SetTablesForTesting(
		QuestContentSubsystemTests::MakeQuestTable(),
		QuestContentSubsystemTests::MakeDocumentTable(),
		QuestContentSubsystemTests::MakeClueTable());

	AddExpectedError(TEXT("Unknown clue ID"), EAutomationExpectedErrorFlags::Contains, 1);
	FText RichText;
	TestTrue(
		TEXT("Configured document builds rich text"),
		System->BuildDocumentRichText(TEXT("Document.Day01.MerchantNotice"), RichText));
	TestEqual(
		TEXT("Renderer escapes authored text and generates only validated clue markup"),
		RichText.ToString(),
		FString(TEXT("Look &lt;here&gt; &amp; &quot;now&quot;: <clue id=\"Clue.Day01.MerchantMissing\">merchant &lt;missing&gt;</> unknown &amp; clue")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestContentResolutionTest,
	"Dispatch.Quest.Content.ResolveQuest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestContentResolutionTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestContentSubsystem* System = NewObject<UQuestContentSubsystem>(GameInstance);
	System->SetTablesForTesting(
		QuestContentSubsystemTests::MakeQuestTable(),
		QuestContentSubsystemTests::MakeDocumentTable(),
		QuestContentSubsystemTests::MakeClueTable());

	AddExpectedError(TEXT("Unknown clue ID"), EAutomationExpectedErrorFlags::Contains, 1);
	FResolvedQuestContent Resolved;
	TestTrue(
		TEXT("Quest resolves through its document ID"),
		System->ResolveQuestContent(TEXT("Quest.Day01.MerchantMissing"), Resolved));
	TestEqual(TEXT("Resolved content retains quest ID"), Resolved.QuestID, FName(TEXT("Quest.Day01.MerchantMissing")));
	TestEqual(TEXT("Resolved content retains title"), Resolved.Title.ToString(), FString(TEXT("Find the missing merchant")));
	TestEqual(TEXT("Resolved content retains summary"), Resolved.QuestSummary.ToString(), FString(TEXT("Trace the missing merchant.")));
	TestEqual(TEXT("Resolved content retains meta"), Resolved.QuestMeta.ToString(), FString(TEXT("Innkeeper / North Forest / 20 coins")));
	TestEqual(TEXT("Resolved content retains location"), Resolved.QuestLocation.ToString(), FString(TEXT("North Forest")));
	TestEqual(TEXT("Resolved content retains list icon"), Resolved.QuestListIcon.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_MerchantList.T_MerchantList")));
	TestEqual(TEXT("Resolved content retains detail image"), Resolved.QuestDetailImage.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_MerchantDetail.T_MerchantDetail")));
	TestEqual(TEXT("Resolved content retains map image"), Resolved.QuestMapImage.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_MerchantMap.T_MerchantMap")));
	TestTrue(TEXT("Resolved description contains generated clue run"), Resolved.Description.ToString().Contains(TEXT("<clue id=\"Clue.Day01.MerchantMissing\">")));

	AddExpectedError(TEXT("Unknown quest ID"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Unknown quest is rejected"), System->ResolveQuestContent(TEXT("Quest.Unknown"), Resolved));
	return true;
}

#endif
