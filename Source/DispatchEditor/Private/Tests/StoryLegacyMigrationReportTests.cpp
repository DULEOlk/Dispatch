#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Commission/CommissionDefinition.h"
#include "Engine/DataTable.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Quest/QuestTypes.h"
#include "Quest/ReadableContentTypes.h"
#include "Commission/CommissionTypes.h"
#include "Quest/DispatchContentSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Story/Content/StoryContentCatalog.h"
#include "StoryWorkspace/StoryLegacyMigrationReport.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLegacyMigrationReportClassificationTest,
	"Dispatch.Editor.StoryWorkspace.Migration.ClassificationAndReadOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLegacyMigrationReportClassificationTest::RunTest(const FString& Parameters)
{
	UDataTable* QuestTable = NewObject<UDataTable>();
	QuestTable->RowStruct = FQuestContentRow::StaticStruct();
	QuestTable->AddRow(TEXT("Commission.Mapped"), FQuestContentRow());
	QuestTable->AddRow(TEXT("Commission.Missing"), FQuestContentRow());
	QuestTable->AddRow(TEXT("Commission.Ambiguous"), FQuestContentRow());
	QuestTable->AddRow(TEXT("Commission.Complete"), FQuestContentRow());

	UCommissionDefinition* Mapped = NewObject<UCommissionDefinition>();
	Mapped->CommissionID = TEXT("Commission.Mapped");
	UCommissionDefinition* AmbiguousA = NewObject<UCommissionDefinition>();
	AmbiguousA->CommissionID = TEXT("Commission.Ambiguous");
	UCommissionDefinition* AmbiguousB = NewObject<UCommissionDefinition>();
	AmbiguousB->CommissionID = TEXT("Commission.Ambiguous");
	UCommissionDefinition* Complete = NewObject<UCommissionDefinition>();
	Complete->CommissionID = TEXT("Commission.Complete");
	Complete->Presentation.Title = FText::FromString(TEXT("Migrated title"));

	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Commissions = {Mapped, AmbiguousA, AmbiguousB, Complete};

	FStoryLegacyMigrationScanSources Sources;
	Sources.QuestTable = QuestTable;
	const FStoryLegacyMigrationReport Report =
		FStoryLegacyMigrationReportService().Scan(Sources, Catalog);

	TestEqual(TEXT("Every legacy quest row is reported"), Report.Rows.Num(), 4);
	TestEqual(TEXT("Exactly one row needs mapped data copied"), Report.Summary.Mapped, 1);
	TestEqual(TEXT("Exactly one row has no formal target"), Report.Summary.Missing, 1);
	TestEqual(TEXT("Exactly one row has ambiguous formal targets"), Report.Summary.Ambiguous, 1);
	TestEqual(TEXT("Exactly one row is already migrated"), Report.Summary.AlreadyMigrated, 1);
	TestFalse(TEXT("A non-empty legacy table cannot pass the reference-zero gate"), Report.Summary.bReferenceZero);

	const FStoryLegacyMigrationRow* MissingRow = Report.Rows.FindByPredicate(
		[](const FStoryLegacyMigrationRow& Row)
		{
			return Row.LegacyRowID == TEXT("Commission.Missing");
		});
	TestNotNull(TEXT("Missing row remains individually addressable"), MissingRow);
	if (MissingRow != nullptr)
	{
		TestEqual(TEXT("Quest rows target Commission definitions"),
			MissingRow->TargetType, EStoryContentType::Commission);
		TestTrue(TEXT("Diagnostic includes the exact table row path"),
			MissingRow->PropertyPath.Contains(TEXT("Rows[Commission.Missing]")));
		TestEqual(TEXT("Missing row has no invented formal asset"),
			MissingRow->ResolvedFormalAsset, FSoftObjectPath());
	}

	TestFalse(TEXT("Dry-run scan does not dirty the legacy table package"),
		QuestTable->GetPackage()->IsDirty());
	TestFalse(TEXT("Dry-run scan does not dirty the Catalog package"),
		Catalog->GetPackage()->IsDirty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLegacyMigrationReportSourceCoverageTest,
	"Dispatch.Editor.StoryWorkspace.Migration.SourceCoverageAndOrdering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLegacyMigrationReportSourceCoverageTest::RunTest(const FString& Parameters)
{
	auto MakeTable = [](UScriptStruct* RowStruct)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = RowStruct;
		return Table;
	};

	UDataTable* DialogueTable = MakeTable(FDialogueNodeRow::StaticStruct());
	DialogueTable->AddRow(TEXT("Dialogue.Legacy"), FDialogueNodeRow());
	UDataTable* ClueTable = MakeTable(FClueDefinitionRow::StaticStruct());
	ClueTable->AddRow(TEXT("Clue.Legacy"), FClueDefinitionRow());
	UDataTable* DocumentTable = MakeTable(FReadableDocumentRow::StaticStruct());
	DocumentTable->AddRow(TEXT("Letter.Legacy"), FReadableDocumentRow());
	UDataTable* CommissionRulesTable = MakeTable(FCommissionRuleSetRow::StaticStruct());
	FCommissionRuleSetRow Rule;
	Rule.QuestID = TEXT("Commission.LegacyRule");
	CommissionRulesTable->AddRow(TEXT("Rule.Legacy"), Rule);
	UDataTable* ReportTemplateTable = MakeTable(FReportTemplateRow::StaticStruct());
	ReportTemplateTable->AddRow(TEXT("Day.1"), FReportTemplateRow());
	UDataTable* ReportSectionTable = MakeTable(FReportSectionRow::StaticStruct());
	ReportSectionTable->AddRow(TEXT("Day.1.Section.A"), FReportSectionRow());
	UDataTable* ReportOptionTable = MakeTable(FReportOptionRow::StaticStruct());
	ReportOptionTable->AddRow(TEXT("Day.1.Option.A"), FReportOptionRow());
	// The legacy setting can point at arbitrary imported table schemas; inventory is row-name based.
	UDataTable* WritingDefinitionTable = MakeTable(FReportTemplateRow::StaticStruct());
	WritingDefinitionTable->AddRow(TEXT("Day.1"), FReportTemplateRow());

	FStoryLegacyMigrationScanSources Sources;
	Sources.DialogueTable = DialogueTable;
	Sources.ClueTable = ClueTable;
	Sources.DocumentTable = DocumentTable;
	Sources.CommissionRulesTable = CommissionRulesTable;
	Sources.ReportTemplateTable = ReportTemplateTable;
	Sources.ReportSectionTable = ReportSectionTable;
	Sources.ReportOptionTable = ReportOptionTable;
	Sources.WritingDefinitionTable = WritingDefinitionTable;

	const FStoryLegacyMigrationReport Report =
		FStoryLegacyMigrationReportService().Scan(Sources, NewObject<UStoryContentCatalog>());
	TestEqual(TEXT("Every configured legacy source row is inventoried"), Report.Rows.Num(), 8);
	TestEqual(TEXT("All rows without formal assets are missing"), Report.Summary.Missing, 8);
	TestFalse(TEXT("Configured legacy rows keep the reference-zero gate closed"),
		Report.Summary.bReferenceZero);

	TSet<EStoryContentType> TargetTypes;
	for (int32 Index = 0; Index < Report.Rows.Num(); ++Index)
	{
		TargetTypes.Add(Report.Rows[Index].TargetType);
		if (Index > 0)
		{
			TestTrue(TEXT("Report ordering is deterministic by source and property path"),
				Report.Rows[Index - 1].PropertyPath <= Report.Rows[Index].PropertyPath);
		}
	}
	TestTrue(TEXT("Dialogue source targets Dialogue assets"), TargetTypes.Contains(EStoryContentType::Dialogue));
	TestTrue(TEXT("Clue source targets Clue assets"), TargetTypes.Contains(EStoryContentType::Clue));
	TestTrue(TEXT("Document source targets Letter assets"), TargetTypes.Contains(EStoryContentType::Letter));
	TestTrue(TEXT("Commission rules target Commission assets"), TargetTypes.Contains(EStoryContentType::Commission));
	TestTrue(TEXT("Report and writing sources target Day assets"), TargetTypes.Contains(EStoryContentType::Day));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLegacyMigrationReportSerializationTest,
	"Dispatch.Editor.StoryWorkspace.Migration.DeterministicReportText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLegacyMigrationReportSerializationTest::RunTest(const FString& Parameters)
{
	FStoryLegacyMigrationReport Report;
	FStoryLegacyMigrationRow Later;
	Later.LegacySource = FSoftObjectPath(TEXT("/Game/Legacy/DT_Z.DT_Z"));
	Later.LegacyRowID = TEXT("Zed");
	Later.PropertyPath = TEXT("QuestTable.Rows[Zed]");
	Later.TargetType = EStoryContentType::Commission;
	Later.Status = EStoryLegacyMigrationStatus::Missing;
	Later.Diagnostic = FText::FromString(TEXT("Needs\tformal target"));
	FStoryLegacyMigrationRow Earlier = Later;
	Earlier.LegacySource = FSoftObjectPath(TEXT("/Game/Legacy/DT_A.DT_A"));
	Earlier.LegacyRowID = TEXT("Alpha");
	Earlier.PropertyPath = TEXT("ClueTable.Rows[Alpha]");
	Earlier.TargetType = EStoryContentType::Clue;
	Earlier.Status = EStoryLegacyMigrationStatus::Mapped;
	Earlier.ResolvedFormalAsset = FSoftObjectPath(TEXT("/Game/Story/DA_Alpha.DA_Alpha"));
	Earlier.Diagnostic = FText::FromString(TEXT("Review\nlegacy value"));
	Report.Rows = {Later, Earlier};
	Report.Summary.Mapped = 1;
	Report.Summary.Missing = 1;
	Report.Summary.bReferenceZero = false;

	const FString Text = FStoryLegacyMigrationReportService().BuildReportText(Report);
	TestTrue(TEXT("Report starts with deterministic summary counts"),
		Text.StartsWith(TEXT("ReferenceZero\tfalse\nMapped\t1\nMissing\t1\nAmbiguous\t0\nAlreadyMigrated\t0\n")));
	TestTrue(TEXT("Rows are serialized in deterministic source/path order"),
		Text.Find(TEXT("DT_A")) < Text.Find(TEXT("DT_Z")));
	TestFalse(TEXT("Tabs in diagnostics cannot corrupt the TSV columns"),
		Text.Contains(TEXT("Needs\tformal target")));
	TestFalse(TEXT("Newlines in diagnostics cannot create phantom rows"),
		Text.Contains(TEXT("Review\nlegacy value")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLegacyMigrationConfiguredSaveTest,
	"Dispatch.Editor.StoryWorkspace.Migration.ConfiguredScanAndSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLegacyMigrationConfiguredSaveTest::RunTest(const FString& Parameters)
{
	UDataTable* QuestTable = NewObject<UDataTable>();
	QuestTable->RowStruct = FQuestContentRow::StaticStruct();
	QuestTable->AddRow(TEXT("Commission.Configured"), FQuestContentRow());
	UDispatchContentSettings* Settings = NewObject<UDispatchContentSettings>();
	Settings->QuestTable = QuestTable;
	Settings->DocumentTable.Reset();
	Settings->ClueTable.Reset();
	Settings->ReportTemplateTable.Reset();
	Settings->ReportSectionTable.Reset();
	Settings->ReportOptionTable.Reset();
	Settings->WritingDefinitionTable.Reset();
	Settings->DialogueTable.Reset();
	Settings->CommissionRulesTable.Reset();

	FStoryLegacyMigrationReportService Service;
	const FStoryLegacyMigrationReport Report = Service.ScanConfigured(Settings, nullptr);
	TestEqual(TEXT("Configured scan reads the legacy Quest table"), Report.Rows.Num(), 1);
	TestEqual(TEXT("Configured scan preserves unresolved rows"), Report.Summary.Missing, 1);

	FString OutputPath;
	FText Error;
	TestTrue(TEXT("Report saves under the project Saved migration directory"),
		Service.SaveReport(Report, OutputPath, Error));
	TestTrue(TEXT("Saved path is inside Saved/StoryMigration"),
		FPaths::IsUnderDirectory(OutputPath, FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("StoryMigration"))));
	FString SavedText;
	TestTrue(TEXT("Saved report can be read back"), FFileHelper::LoadFileToString(SavedText, *OutputPath));
	TestTrue(TEXT("Saved report contains the configured legacy row"),
		SavedText.Contains(TEXT("Commission.Configured")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLegacyMigrationCommandArgsTest,
	"Dispatch.Editor.StoryWorkspace.Migration.CommandArgs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLegacyMigrationCommandArgsTest::RunTest(const FString& Parameters)
{
	TArray<FString> Args = {
		TEXT("/Game/Story/DA_Catalog.DA_Catalog;Quit")};
	TestTrue(TEXT("Deferred Quit suffix is recognized"),
		FStoryLegacyMigrationReportService::NormalizeReportCommandArgs(Args));
	TestEqual(TEXT("Quit suffix is removed from the Catalog path"), Args.Num(), 1);
	if (Args.Num() == 1)
	{
		TestEqual(TEXT("Catalog path remains exact"), Args[0],
			FString(TEXT("/Game/Story/DA_Catalog.DA_Catalog")));
	}
	return true;
}

#endif
