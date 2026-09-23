#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/LetterDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Quest/QuestContentSubsystem.h"
#include "Quest/ReadableContentTypes.h"
#include "Quest/QuestSubsystem.h"
#include "Subsystems/GameInstanceSubsystem.h"

namespace QuestPrototypeTests
{
FQuestWritingOption MakeOption(const TCHAR* OptionID, const TCHAR* Text)
{
	FQuestWritingOption Option;
	Option.OptionID = OptionID;
	Option.Text = FText::FromString(Text);
	return Option;
}

FQuestDefinition MakeQuest()
{
	FQuestDefinition Quest;
	Quest.QuestID = TEXT("Quest_Day01_Prototype");
	Quest.QuestTitle = FText::FromString(TEXT("Old Road Horse"));

	FQuestWritingSection Scene;
	Scene.SectionID = TEXT("Scene");
	Scene.Heading = FText::FromString(TEXT("Scene"));
	Scene.Options = {
		MakeOption(TEXT("SceneAbandoned"), TEXT("The horse was abandoned on the old road.")),
		MakeOption(TEXT("SceneUnhurt"), TEXT("The horse had no visible injuries."))
	};

	FQuestWritingSection Finding;
	Finding.SectionID = TEXT("Finding");
	Finding.Heading = FText::FromString(TEXT("Finding"));
	Finding.Options = {
		MakeOption(TEXT("FindingNoBody"), TEXT("No courier was found.")),
		MakeOption(TEXT("FindingSignature"), TEXT("A signature was left behind."))
	};

	Quest.WritingSections = {Scene, Finding};
	return Quest;
}
UClueSubsystem* MakeClueSubsystem(UGameInstance* GameInstance, const FName ClueID)
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow Definition;
	Definition.Title = FText::FromString(TEXT("Horse was unhurt"));
	Definition.CategoryID = TEXT("Scene");
	Table->AddRow(ClueID, Definition);

	UClueSubsystem* ClueSubsystem = NewObject<UClueSubsystem>(GameInstance);
	ClueSubsystem->SetClueTableForTesting(Table);
	return ClueSubsystem;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeRuntimeOwnershipTest,
	"Dispatch.Quest.Prototype.RuntimeOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeRuntimeOwnershipTest::RunTest(const FString& Parameters)
{
	TestTrue(
		TEXT("Quest subsystem has a game-instance runtime owner"),
		UQuestSubsystem::StaticClass()->IsChildOf(UGameInstanceSubsystem::StaticClass()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeLifecycleTest,
	"Dispatch.Quest.Prototype.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeLifecycleTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestSubsystem* System = NewObject<UQuestSubsystem>(GameInstance);
	const FQuestDefinition Quest = QuestPrototypeTests::MakeQuest();

	TestTrue(TEXT("Valid quest publishes"), System->PublishQuest(Quest));
	TestEqual(TEXT("Published quest is available"), System->GetActiveQuestState(), EQuestRuntimeState::Available);
	TestFalse(TEXT("Available quest cannot be sealed"), System->SealActiveReport());
	TestTrue(TEXT("Available quest can be accepted"), System->AcceptActiveQuest());
	TestTrue(TEXT("Accepted quest can be written"), System->CanWriteActiveQuest());
	TestTrue(TEXT("First section accepts a valid option"), System->SelectWritingOption(TEXT("Scene"), 1));
	TestFalse(TEXT("Out-of-range option is rejected"), System->SelectWritingOption(TEXT("Finding"), 3));
	TestFalse(TEXT("Incomplete report cannot be sealed"), System->SealActiveReport());
	TestTrue(TEXT("Second section accepts a valid option"), System->SelectWritingOption(TEXT("Finding"), 0));
	TestTrue(TEXT("Complete report can be sealed"), System->SealActiveReport());
	TestEqual(TEXT("Sealed quest reaches sealed state"), System->GetActiveQuestState(), EQuestRuntimeState::Sealed);
	TestEqual(TEXT("Selected option is retained"), System->GetSelectedOption(TEXT("Scene")), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeValidationTest,
	"Dispatch.Quest.Prototype.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeValidationTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestSubsystem* System = NewObject<UQuestSubsystem>(GameInstance);
	FQuestDefinition InvalidQuest = QuestPrototypeTests::MakeQuest();
	InvalidQuest.QuestID = NAME_None;

	TestFalse(TEXT("Quest without an ID is rejected"), System->PublishQuest(InvalidQuest));
	TestFalse(TEXT("Nothing can be accepted after rejected publication"), System->AcceptActiveQuest());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeClueWritingTest,
	"Dispatch.Quest.Prototype.ClueWriting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeClueWritingTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestSubsystem* System = NewObject<UQuestSubsystem>(GameInstance);
	System->SetClueSubsystemForTesting(QuestPrototypeTests::MakeClueSubsystem(GameInstance, TEXT("Clue.HorseUnhurt")));
	FQuestDefinition Quest = QuestPrototypeTests::MakeQuest();
	Quest.ResultLetterID = TEXT("Letter_Day01_Report");
	Quest.WritingSections[0].Options[1].RequiredClueIDs = {TEXT("Clue.HorseUnhurt")};

	TestTrue(TEXT("Quest publishes"), System->PublishQuest(Quest));
	TestTrue(TEXT("Quest accepts"), System->AcceptActiveQuest());
	TestEqual(TEXT("Locked option is hidden"), System->GetAvailableWritingOptions(TEXT("Scene")).Num(), 1);
	TestFalse(TEXT("Locked option cannot be selected"), System->SelectWritingOption(TEXT("Scene"), 1));
	TestFalse(TEXT("Empty clue cannot be collected"), System->CollectClue(NAME_None));
	TestTrue(TEXT("Clue can be collected"), System->CollectClue(TEXT("Clue.HorseUnhurt")));
	TestTrue(TEXT("Collected clue is retained"), System->HasClue(TEXT("Clue.HorseUnhurt")));
	TestEqual(TEXT("Collected clue unlocks option"), System->GetAvailableWritingOptions(TEXT("Scene")).Num(), 2);
	TestTrue(TEXT("Unlocked option can be selected"), System->SelectWritingOption(TEXT("Scene"), 1));
	TestTrue(TEXT("Second section can be selected"), System->SelectWritingOption(TEXT("Finding"), 0));
	TestTrue(TEXT("Complete report seals"), System->SealActiveReport());

	FWrittenLetter WrittenLetter;
	TestTrue(TEXT("Sealed report builds a written letter"), System->BuildWrittenLetter(WrittenLetter));
	TestEqual(TEXT("Written letter keeps configured ID"), WrittenLetter.LetterID, FName(TEXT("Letter_Day01_Report")));
	TestEqual(TEXT("Written letter keeps source quest ID"), WrittenLetter.SourceQuestID, Quest.QuestID);
	TestTrue(TEXT("Written body contains selected scene text"), WrittenLetter.Body.ToString().Contains(TEXT("no visible injuries")));
	TestTrue(TEXT("Written letter records used clue"), WrittenLetter.UsedClueIDs.Contains(TEXT("Clue.HorseUnhurt")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeLetterDefinitionTest,
	"Dispatch.Quest.Prototype.LetterDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeLetterDefinitionTest::RunTest(const FString& Parameters)
{
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Letter_Day01_Source");

	FLetterContentSegment NormalSegment;
	NormalSegment.Text = FText::FromString(TEXT("The innkeeper said "));

	FLetterContentSegment ClueSegment;
	ClueSegment.Text = FText::FromString(TEXT("the merchant never returned"));
	ClueSegment.bIsClue = true;
	ClueSegment.ClueID = TEXT("Clue.MerchantMissing");
	ClueSegment.WritingText = FText::FromString(TEXT("The merchant failed to return."));
	ClueSegment.WritingSectionID = TEXT("Event");
	Letter->ContentSegments = {NormalSegment, ClueSegment};

	FLetterContentSegment FoundSegment;
	TestTrue(TEXT("Configured clue can be found"), Letter->FindClueSegment(TEXT("Clue.MerchantMissing"), FoundSegment));
	TestEqual(TEXT("Found clue exposes writing text"), FoundSegment.WritingText.ToString(), FString(TEXT("The merchant failed to return.")));
	TestFalse(TEXT("Normal text is not returned as a clue"), Letter->FindClueSegment(NAME_None, FoundSegment));

	UClueDefinition* FormalClue = NewObject<UClueDefinition>();
	FormalClue->ClueID = TEXT("Clue.FormalMerchantMissing");
	FormalClue->Title = FText::FromString(TEXT("Formal clue"));
	Letter->ContentSegments[1].Clue = FormalClue;
	Letter->ContentSegments[1].ClueID = TEXT("Clue.StaleLegacyValue");
	TestTrue(TEXT("Typed clue asset identity overrides a stale legacy ID"),
		Letter->FindClueSegment(FormalClue->ClueID, FoundSegment));
	TestFalse(TEXT("Stale legacy ID is not authoritative when a typed clue is assigned"),
		Letter->FindClueSegment(TEXT("Clue.StaleLegacyValue"), FoundSegment));
	TArray<TSoftObjectPtr<UObject>> DirectReferences;
	Letter->GetDirectStoryContentReferences(DirectReferences);
	TestTrue(TEXT("Letter exposes its typed clue to Catalog reference discovery"),
		DirectReferences.ContainsByPredicate([FormalClue](const TSoftObjectPtr<UObject>& Reference)
		{
			return Reference.Get() == FormalClue;
		}));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeDataTablePublishTest,
	"Dispatch.Quest.Prototype.DataTablePublish",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeDataTablePublishTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestSubsystem* System = NewObject<UQuestSubsystem>(GameInstance);
	UClueSubsystem* ClueSubsystem = NewObject<UClueSubsystem>(GameInstance);

	UDataTable* ClueTable = NewObject<UDataTable>();
	ClueTable->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow ClueDef;
	ClueDef.Title = FText::FromString(TEXT("Test Clue"));
	ClueTable->AddRow(TEXT("Clue.Test"), ClueDef);
	ClueSubsystem->SetClueTableForTesting(ClueTable);
	System->SetClueSubsystemForTesting(ClueSubsystem);

	UDataTable* DefinitionTable = NewObject<UDataTable>();
	DefinitionTable->RowStruct = FQuestDefinition::StaticStruct();
	FQuestDefinition QuestDef = QuestPrototypeTests::MakeQuest();
	QuestDef.QuestID = TEXT("Quest_TestDT");
	DefinitionTable->AddRow(FName(TEXT("Quest_TestDT")), (const FTableRowBase&)QuestDef);
	System->SetWritingDefinitionTableForTesting(DefinitionTable);

	TestTrue(TEXT("Publish by ID succeeds"), System->PublishQuestByID(TEXT("Quest_TestDT")));
	TestEqual(TEXT("State is Available after publish by ID"), System->GetActiveQuestState(), EQuestRuntimeState::Available);
	TestTrue(TEXT("Quest can be accepted after publish by ID"), System->AcceptActiveQuest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeBuildQuestDefinitionTest,
	"Dispatch.Quest.Prototype.BuildQuestDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeBuildQuestDefinitionTest::RunTest(const FString& Parameters)
{
	UDataTable* TemplateTable = NewObject<UDataTable>();
	TemplateTable->RowStruct = FReportTemplateRow::StaticStruct();
	FReportTemplateRow Template;
	Template.QuestID = TEXT("Quest.Test");
	Template.ResultLetterID = TEXT("Letter.Test");
	Template.SectionOrder = {TEXT("Section.Scene"), TEXT("Section.Finding")};
	TemplateTable->AddRow(TEXT("Quest.Test"), Template);

	UDataTable* SectionTable = NewObject<UDataTable>();
	SectionTable->RowStruct = FReportSectionRow::StaticStruct();
	{
		FReportSectionRow Section;
		Section.Heading = FText::FromString(TEXT("Scene"));
		Section.OptionIDs = {TEXT("Option.SceneA"), TEXT("Option.SceneB")};
		SectionTable->AddRow(TEXT("Section.Scene"), Section);
	}
	{
		FReportSectionRow Section;
		Section.Heading = FText::FromString(TEXT("Finding"));
		Section.OptionIDs = {TEXT("Option.FindA")};
		SectionTable->AddRow(TEXT("Section.Finding"), Section);
	}

	UDataTable* OptionTable = NewObject<UDataTable>();
	OptionTable->RowStruct = FReportOptionRow::StaticStruct();
	{
		FReportOptionRow Option;
		Option.Text = FText::FromString(TEXT("Scene A text"));
		Option.RequiredClueIDs = {};
		OptionTable->AddRow(TEXT("Option.SceneA"), Option);
	}
	{
		FReportOptionRow Option;
		Option.Text = FText::FromString(TEXT("Scene B text"));
		Option.RequiredClueIDs = {TEXT("Clue.Test")};
		OptionTable->AddRow(TEXT("Option.SceneB"), Option);
	}
	{
		FReportOptionRow Option;
		Option.Text = FText::FromString(TEXT("Finding A text"));
		Option.RequiredClueIDs = {};
		OptionTable->AddRow(TEXT("Option.FindA"), Option);
	}

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestContentSubsystem* ContentSubsystem = NewObject<UQuestContentSubsystem>(GameInstance);
	ContentSubsystem->SetReportTablesForTesting(TemplateTable, SectionTable, OptionTable);

	FQuestDefinition BuiltDefinition;
	TestTrue(TEXT("BuildQuestDefinition succeeds"), ContentSubsystem->BuildQuestDefinition(TEXT("Quest.Test"), BuiltDefinition));
	TestEqual(TEXT("Built definition has correct QuestID"), BuiltDefinition.QuestID, FName(TEXT("Quest.Test")));
	TestEqual(TEXT("Built definition has correct ResultLetterID"), BuiltDefinition.ResultLetterID, FName(TEXT("Letter.Test")));
	TestEqual(TEXT("Built definition has 2 sections"), BuiltDefinition.WritingSections.Num(), 2);
	TestEqual(TEXT("Section 0 has 2 options"), BuiltDefinition.WritingSections[0].Options.Num(), 2);
	TestEqual(TEXT("Section 1 has 1 option"), BuiltDefinition.WritingSections[1].Options.Num(), 1);
	TestEqual(TEXT("Section 0 Option 0 has no clue requirement"), BuiltDefinition.WritingSections[0].Options[0].RequiredClueIDs.Num(), 0);
	TestEqual(TEXT("Section 0 Option 1 requires Clue.Test"), BuiltDefinition.WritingSections[0].Options[1].RequiredClueIDs[0], FName(TEXT("Clue.Test")));
	return true;
}

#endif
