#include "StoryWorkspace/StoryLegacyMigrationReport.h"

#include "Commission/CommissionDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/LetterDefinition.h"
#include "Quest/ReadableContentTypes.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "UObject/UObjectGlobals.h"

#define LOCTEXT_NAMESPACE "StoryLegacyMigrationReport"

const TCHAR* FStoryLegacyMigrationReportService::ReportCommandName()
{
	return TEXT("StoryWorkspace.WriteLegacyMigrationReport");
}

const TCHAR* FStoryLegacyMigrationReportService::ReportCommandHelp()
{
	return TEXT("Write a read-only legacy content migration report. Usage: StoryWorkspace.WriteLegacyMigrationReport /Game/Path/Catalog.Catalog");
}

bool FStoryLegacyMigrationReportService::NormalizeReportCommandArgs(
	TArray<FString>& InOutArgs)
{
	if (InOutArgs.IsEmpty())
	{
		return false;
	}
	FString& LastArg = InOutArgs.Last();
	if (!LastArg.EndsWith(TEXT(";Quit"), ESearchCase::IgnoreCase))
	{
		return false;
	}
	LastArg.LeftChopInline(5, EAllowShrinking::No);
	if (LastArg.IsEmpty())
	{
		InOutArgs.Pop();
	}
	return true;
}

void FStoryLegacyMigrationReportService::ExecuteReportCommand(
	const TArray<FString>& Args,
	FOutputDevice& OutputDevice)
{
	TArray<FString> NormalizedArgs = Args;
	const bool bRequestExit = NormalizeReportCommandArgs(NormalizedArgs);
	auto FinishCommand = [bRequestExit]()
	{
		if (bRequestExit)
		{
			FPlatformMisc::RequestExit(false);
		}
	};
	if (NormalizedArgs.Num() != 1)
	{
		OutputDevice.Logf(TEXT("%s"), ReportCommandHelp());
		FinishCommand();
		return;
	}

	UStoryContentCatalog* Catalog = LoadObject<UStoryContentCatalog>(nullptr, *NormalizedArgs[0]);
	if (Catalog == nullptr)
	{
		OutputDevice.Logf(TEXT("Story migration report failed: could not load Catalog %s"), *NormalizedArgs[0]);
		FinishCommand();
		return;
	}

	FStoryLegacyMigrationReportService Service;
	const FStoryLegacyMigrationReport Report = Service.ScanConfigured(
		GetDefault<UDispatchContentSettings>(), Catalog);
	FString OutputPath;
	FText Error;
	if (!Service.SaveReport(Report, OutputPath, Error))
	{
		OutputDevice.Logf(TEXT("Story migration report failed: %s"), *Error.ToString());
		FinishCommand();
		return;
	}

	OutputDevice.Logf(
		TEXT("Story migration report written: %s Rows=%d Mapped=%d Missing=%d Ambiguous=%d AlreadyMigrated=%d ReferenceZero=%s"),
		*OutputPath,
		Report.Rows.Num(),
		Report.Summary.Mapped,
		Report.Summary.Missing,
		Report.Summary.Ambiguous,
		Report.Summary.AlreadyMigrated,
		Report.Summary.bReferenceZero ? TEXT("true") : TEXT("false"));
	FinishCommand();
}

namespace
{
void CountStatus(
	const EStoryLegacyMigrationStatus Status,
	FStoryLegacyMigrationSummary& Summary)
{
	switch (Status)
	{
	case EStoryLegacyMigrationStatus::Mapped:
		++Summary.Mapped;
		break;
	case EStoryLegacyMigrationStatus::Missing:
		++Summary.Missing;
		break;
	case EStoryLegacyMigrationStatus::Ambiguous:
		++Summary.Ambiguous;
		break;
	case EStoryLegacyMigrationStatus::AlreadyMigrated:
		++Summary.AlreadyMigrated;
		break;
	}
}

void ScanQuestTable(
	const UDataTable* QuestTable,
	const UStoryContentCatalog* Catalog,
	FStoryLegacyMigrationReport& Report)
{
	if (QuestTable == nullptr || QuestTable->GetRowStruct() != FQuestContentRow::StaticStruct())
	{
		return;
	}

	TArray<FName> RowNames = QuestTable->GetRowNames();
	RowNames.Sort(FNameLexicalLess());
	for (const FName RowName : RowNames)
	{
		FStoryLegacyMigrationRow Row;
		Row.LegacySource = FSoftObjectPath(QuestTable);
		Row.LegacyRowID = RowName;
		Row.PropertyPath = FString::Printf(TEXT("QuestTable.Rows[%s]"), *RowName.ToString());
		Row.TargetType = EStoryContentType::Commission;

		TArray<UCommissionDefinition*> Matches;
		if (Catalog != nullptr)
		{
			for (const TSoftObjectPtr<UCommissionDefinition>& CommissionReference : Catalog->Commissions)
			{
				UCommissionDefinition* Commission = CommissionReference.LoadSynchronous();
				if (Commission != nullptr && Commission->CommissionID == RowName)
				{
					Matches.Add(Commission);
				}
			}
		}

		if (Matches.IsEmpty())
		{
			Row.Status = EStoryLegacyMigrationStatus::Missing;
			Row.Diagnostic = FText::Format(
				LOCTEXT("QuestMissing", "No formal Commission asset resolves legacy quest row {0}."),
				FText::FromName(RowName));
		}
		else if (Matches.Num() > 1)
		{
			Row.Status = EStoryLegacyMigrationStatus::Ambiguous;
			Row.Diagnostic = FText::Format(
				LOCTEXT("QuestAmbiguous", "Legacy quest row {0} resolves to {1} formal Commission assets."),
				FText::FromName(RowName),
				FText::AsNumber(Matches.Num()));
		}
		else
		{
			Row.ResolvedFormalAsset = FSoftObjectPath(Matches[0]);
			if (Matches[0]->Presentation.HasAuthoredContent())
			{
				Row.Status = EStoryLegacyMigrationStatus::AlreadyMigrated;
				Row.Diagnostic = LOCTEXT("QuestAlreadyMigrated", "Formal Commission presentation is already authored.");
			}
			else
			{
				Row.Status = EStoryLegacyMigrationStatus::Mapped;
				Row.Diagnostic = LOCTEXT("QuestMapped", "Formal Commission target exists but legacy quest presentation still needs review.");
			}
		}

		CountStatus(Row.Status, Report.Summary);
		Report.Rows.Add(MoveTemp(Row));
	}
}

bool HasMigratedAuthoredData(const UObject* Asset, const EStoryContentType Type)
{
	switch (Type)
	{
	case EStoryContentType::Commission:
		if (const UCommissionDefinition* Commission = Cast<UCommissionDefinition>(Asset))
		{
			return Commission->Presentation.HasAuthoredContent() || !Commission->Branches.IsEmpty();
		}
		break;
	case EStoryContentType::Dialogue:
		if (const UDialogueDefinition* Dialogue = Cast<UDialogueDefinition>(Asset))
		{
			return !Dialogue->Nodes.IsEmpty();
		}
		break;
	case EStoryContentType::Clue:
		if (const UClueDefinition* Clue = Cast<UClueDefinition>(Asset))
		{
			return !Clue->Title.IsEmpty() || !Clue->Description.IsEmpty();
		}
		break;
	case EStoryContentType::Letter:
		if (const ULetterDefinition* Letter = Cast<ULetterDefinition>(Asset))
		{
			return !Letter->Title.IsEmpty() || !Letter->ContentSegments.IsEmpty();
		}
		break;
	case EStoryContentType::Day:
		if (const UDayDefinition* Day = Cast<UDayDefinition>(Asset))
		{
			return !Day->DailyWriting.Sections.IsEmpty();
		}
		break;
	default:
		break;
	}
	return false;
}

void FindFormalMatches(
	const UStoryContentCatalog* Catalog,
	const EStoryContentType TargetType,
	const FName TargetID,
	TArray<UObject*>& OutMatches)
{
	OutMatches.Reset();
	if (Catalog == nullptr)
	{
		return;
	}

	TArray<TSoftObjectPtr<UObject>> Content;
	Catalog->GetAllContent(Content);
	for (const TSoftObjectPtr<UObject>& Reference : Content)
	{
		UObject* Asset = Reference.LoadSynchronous();
		const IStoryContentDefinition* Definition = Cast<IStoryContentDefinition>(Asset);
		if (Definition != nullptr
			&& Definition->GetStoryContentType() == TargetType
			&& Definition->GetStoryContentID() == TargetID)
		{
			OutMatches.Add(Asset);
		}
	}
}

void AddGenericRow(
	const UDataTable* Table,
	const TCHAR* SourceName,
	const FName RowName,
	const FName TargetID,
	const EStoryContentType TargetType,
	const UStoryContentCatalog* Catalog,
	FStoryLegacyMigrationReport& Report)
{
	FStoryLegacyMigrationRow Row;
	Row.LegacySource = FSoftObjectPath(Table);
	Row.LegacyRowID = RowName;
	Row.PropertyPath = FString::Printf(TEXT("%s.Rows[%s]"), SourceName, *RowName.ToString());
	Row.TargetType = TargetType;

	TArray<UObject*> Matches;
	FindFormalMatches(Catalog, TargetType, TargetID, Matches);
	if (Matches.IsEmpty())
	{
		Row.Status = EStoryLegacyMigrationStatus::Missing;
		Row.Diagnostic = FText::Format(
			LOCTEXT("GenericMissing", "No formal asset resolves legacy ID {0}."),
			FText::FromName(TargetID));
	}
	else if (Matches.Num() > 1)
	{
		Row.Status = EStoryLegacyMigrationStatus::Ambiguous;
		Row.Diagnostic = FText::Format(
			LOCTEXT("GenericAmbiguous", "Legacy ID {0} resolves to {1} formal assets."),
			FText::FromName(TargetID),
			FText::AsNumber(Matches.Num()));
	}
	else
	{
		Row.ResolvedFormalAsset = FSoftObjectPath(Matches[0]);
		Row.Status = HasMigratedAuthoredData(Matches[0], TargetType)
			? EStoryLegacyMigrationStatus::AlreadyMigrated
			: EStoryLegacyMigrationStatus::Mapped;
		Row.Diagnostic = Row.Status == EStoryLegacyMigrationStatus::AlreadyMigrated
			? LOCTEXT("GenericAlreadyMigrated", "Formal target already contains authored replacement data.")
			: LOCTEXT("GenericMapped", "Formal target exists and still needs legacy data review.");
	}

	CountStatus(Row.Status, Report.Summary);
	Report.Rows.Add(MoveTemp(Row));
}

void ScanGenericTable(
	const UDataTable* Table,
	const TCHAR* SourceName,
	const EStoryContentType TargetType,
	const UStoryContentCatalog* Catalog,
	FStoryLegacyMigrationReport& Report)
{
	if (Table == nullptr)
	{
		return;
	}
	TArray<FName> RowNames = Table->GetRowNames();
	RowNames.Sort(FNameLexicalLess());
	for (const FName RowName : RowNames)
	{
		AddGenericRow(Table, SourceName, RowName, RowName, TargetType, Catalog, Report);
	}
}

void ScanCommissionRulesTable(
	const UDataTable* Table,
	const UStoryContentCatalog* Catalog,
	FStoryLegacyMigrationReport& Report)
{
	if (Table == nullptr || Table->GetRowStruct() != FCommissionRuleSetRow::StaticStruct())
	{
		return;
	}
	TArray<FName> RowNames = Table->GetRowNames();
	RowNames.Sort(FNameLexicalLess());
	for (const FName RowName : RowNames)
	{
		const FCommissionRuleSetRow* Rule = Table->FindRow<FCommissionRuleSetRow>(
			RowName, TEXT("Legacy migration inventory"), false);
		const FName TargetID = Rule != nullptr && !Rule->QuestID.IsNone() ? Rule->QuestID : RowName;
		AddGenericRow(
			Table, TEXT("CommissionRulesTable"), RowName, TargetID,
			EStoryContentType::Commission, Catalog, Report);
	}
}

FString SanitizeColumn(FString Value)
{
	Value.ReplaceInline(TEXT("\t"), TEXT(" "));
	Value.ReplaceInline(TEXT("\r"), TEXT(" "));
	Value.ReplaceInline(TEXT("\n"), TEXT(" "));
	return Value;
}

const TCHAR* GetTypeName(const EStoryContentType Type)
{
	switch (Type)
	{
	case EStoryContentType::Letter: return TEXT("Letter");
	case EStoryContentType::Dialogue: return TEXT("Dialogue");
	case EStoryContentType::NPC: return TEXT("NPC");
	case EStoryContentType::Clue: return TEXT("Clue");
	case EStoryContentType::Inference: return TEXT("Inference");
	case EStoryContentType::Commission: return TEXT("Commission");
	case EStoryContentType::Day: return TEXT("Day");
	default: return TEXT("Unknown");
	}
}

const TCHAR* GetStatusName(const EStoryLegacyMigrationStatus Status)
{
	switch (Status)
	{
	case EStoryLegacyMigrationStatus::Mapped: return TEXT("Mapped");
	case EStoryLegacyMigrationStatus::Missing: return TEXT("Missing");
	case EStoryLegacyMigrationStatus::Ambiguous: return TEXT("Ambiguous");
	case EStoryLegacyMigrationStatus::AlreadyMigrated: return TEXT("AlreadyMigrated");
	default: return TEXT("Unknown");
	}
}
}

FStoryLegacyMigrationReport FStoryLegacyMigrationReportService::Scan(
	const FStoryLegacyMigrationScanSources& Sources,
	const UStoryContentCatalog* Catalog) const
{
	FStoryLegacyMigrationReport Report;
	ScanQuestTable(Sources.QuestTable, Catalog, Report);
	ScanGenericTable(Sources.DialogueTable, TEXT("DialogueTable"), EStoryContentType::Dialogue, Catalog, Report);
	ScanGenericTable(Sources.ClueTable, TEXT("ClueTable"), EStoryContentType::Clue, Catalog, Report);
	ScanGenericTable(Sources.DocumentTable, TEXT("DocumentTable"), EStoryContentType::Letter, Catalog, Report);
	ScanCommissionRulesTable(Sources.CommissionRulesTable, Catalog, Report);
	ScanGenericTable(Sources.ReportTemplateTable, TEXT("ReportTemplateTable"), EStoryContentType::Day, Catalog, Report);
	ScanGenericTable(Sources.ReportSectionTable, TEXT("ReportSectionTable"), EStoryContentType::Day, Catalog, Report);
	ScanGenericTable(Sources.ReportOptionTable, TEXT("ReportOptionTable"), EStoryContentType::Day, Catalog, Report);
	ScanGenericTable(Sources.WritingDefinitionTable, TEXT("WritingDefinitionTable"), EStoryContentType::Day, Catalog, Report);
	Report.Rows.Sort([](const FStoryLegacyMigrationRow& Left, const FStoryLegacyMigrationRow& Right)
	{
		return Left.PropertyPath < Right.PropertyPath;
	});
	Report.Summary.bReferenceZero = Report.Rows.IsEmpty();
	return Report;
}

FString FStoryLegacyMigrationReportService::BuildReportText(
	const FStoryLegacyMigrationReport& Report) const
{
	FString Text = FString::Printf(
		TEXT("ReferenceZero\t%s\nMapped\t%d\nMissing\t%d\nAmbiguous\t%d\nAlreadyMigrated\t%d\n")
		TEXT("LegacySource\tPropertyPath\tLegacyRowID\tTargetType\tResolvedFormalAsset\tStatus\tDiagnostic\n"),
		Report.Summary.bReferenceZero ? TEXT("true") : TEXT("false"),
		Report.Summary.Mapped,
		Report.Summary.Missing,
		Report.Summary.Ambiguous,
		Report.Summary.AlreadyMigrated);

	TArray<FStoryLegacyMigrationRow> Rows = Report.Rows;
	Rows.Sort([](const FStoryLegacyMigrationRow& Left, const FStoryLegacyMigrationRow& Right)
	{
		const FString LeftSource = Left.LegacySource.ToString();
		const FString RightSource = Right.LegacySource.ToString();
		return LeftSource == RightSource
			? Left.PropertyPath < Right.PropertyPath
			: LeftSource < RightSource;
	});
	for (const FStoryLegacyMigrationRow& Row : Rows)
	{
		Text += FString::Printf(
			TEXT("%s\t%s\t%s\t%s\t%s\t%s\t%s\n"),
			*SanitizeColumn(Row.LegacySource.ToString()),
			*SanitizeColumn(Row.PropertyPath),
			*SanitizeColumn(Row.LegacyRowID.ToString()),
			GetTypeName(Row.TargetType),
			*SanitizeColumn(Row.ResolvedFormalAsset.ToString()),
			GetStatusName(Row.Status),
			*SanitizeColumn(Row.Diagnostic.ToString()));
	}
	return Text;
}

FStoryLegacyMigrationReport FStoryLegacyMigrationReportService::ScanConfigured(
	const UDispatchContentSettings* Settings,
	const UStoryContentCatalog* Catalog) const
{
	FStoryLegacyMigrationScanSources Sources;
	if (Settings != nullptr)
	{
		Sources.QuestTable = Settings->LoadQuestTable();
		Sources.DialogueTable = Settings->LoadDialogueTable();
		Sources.ClueTable = Settings->LoadClueTable();
		Sources.DocumentTable = Settings->LoadDocumentTable();
		Sources.CommissionRulesTable = Settings->LoadCommissionRulesTable();
		Sources.ReportTemplateTable = Settings->LoadReportTemplateTable();
		Sources.ReportSectionTable = Settings->LoadReportSectionTable();
		Sources.ReportOptionTable = Settings->LoadReportOptionTable();
		Sources.WritingDefinitionTable = Settings->LoadWritingDefinitionTable();
	}
	return Scan(Sources, Catalog);
}

bool FStoryLegacyMigrationReportService::SaveReport(
	const FStoryLegacyMigrationReport& Report,
	FString& OutPath,
	FText& OutError) const
{
	const FString OutputDirectory = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("StoryMigration")));
	if (!IFileManager::Get().MakeDirectory(*OutputDirectory, true))
	{
		OutPath.Reset();
		OutError = FText::FromString(FString::Printf(
			TEXT("Could not create migration report directory: %s"), *OutputDirectory));
		return false;
	}

	OutPath = FPaths::Combine(OutputDirectory, TEXT("LegacyContentMigration.tsv"));
	if (!FFileHelper::SaveStringToFile(
		BuildReportText(Report),
		*OutPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError = FText::FromString(FString::Printf(
			TEXT("Could not write migration report: %s"), *OutPath));
		OutPath.Reset();
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}

#undef LOCTEXT_NAMESPACE
