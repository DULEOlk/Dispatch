#pragma once

#include "CoreMinimal.h"
#include "Story/Content/StoryContentDefinition.h"

class UDataTable;
class UDispatchContentSettings;
class UStoryContentCatalog;
class FOutputDevice;

enum class EStoryLegacyMigrationStatus : uint8
{
	Mapped,
	Missing,
	Ambiguous,
	AlreadyMigrated
};

struct DISPATCHEDITOR_API FStoryLegacyMigrationRow
{
	FSoftObjectPath LegacySource;
	FName LegacyRowID = NAME_None;
	FString PropertyPath;
	EStoryContentType TargetType = EStoryContentType::Commission;
	FSoftObjectPath ResolvedFormalAsset;
	EStoryLegacyMigrationStatus Status = EStoryLegacyMigrationStatus::Missing;
	FText Diagnostic;
};

struct DISPATCHEDITOR_API FStoryLegacyMigrationSummary
{
	int32 Mapped = 0;
	int32 Missing = 0;
	int32 Ambiguous = 0;
	int32 AlreadyMigrated = 0;
	bool bReferenceZero = true;
};

struct DISPATCHEDITOR_API FStoryLegacyMigrationReport
{
	TArray<FStoryLegacyMigrationRow> Rows;
	FStoryLegacyMigrationSummary Summary;
};

struct DISPATCHEDITOR_API FStoryLegacyMigrationScanSources
{
	const UDataTable* QuestTable = nullptr;
	const UDataTable* DialogueTable = nullptr;
	const UDataTable* ClueTable = nullptr;
	const UDataTable* DocumentTable = nullptr;
	const UDataTable* CommissionRulesTable = nullptr;
	const UDataTable* ReportTemplateTable = nullptr;
	const UDataTable* ReportSectionTable = nullptr;
	const UDataTable* ReportOptionTable = nullptr;
	const UDataTable* WritingDefinitionTable = nullptr;
};

class DISPATCHEDITOR_API FStoryLegacyMigrationReportService
{
public:
	static const TCHAR* ReportCommandName();
	static const TCHAR* ReportCommandHelp();
	static bool NormalizeReportCommandArgs(TArray<FString>& InOutArgs);
	static void ExecuteReportCommand(const TArray<FString>& Args, FOutputDevice& OutputDevice);

	FStoryLegacyMigrationReport Scan(
		const FStoryLegacyMigrationScanSources& Sources,
		const UStoryContentCatalog* Catalog) const;

	FString BuildReportText(const FStoryLegacyMigrationReport& Report) const;

	FStoryLegacyMigrationReport ScanConfigured(
		const UDispatchContentSettings* Settings,
		const UStoryContentCatalog* Catalog) const;

	bool SaveReport(
		const FStoryLegacyMigrationReport& Report,
		FString& OutPath,
		FText& OutError) const;
};
