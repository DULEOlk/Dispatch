#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DispatchContentSettings.generated.h"

class UDataTable;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Dispatch Content"))
class DISPATCH_API UDispatchContentSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> QuestTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> DocumentTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> ClueTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report")
	TSoftObjectPtr<UDataTable> ReportTemplateTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report")
	TSoftObjectPtr<UDataTable> ReportSectionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report")
	TSoftObjectPtr<UDataTable> ReportOptionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report")
	TSoftObjectPtr<UDataTable> WritingDefinitionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Dialogue")
	TSoftObjectPtr<UDataTable> DialogueTable;

	const UDataTable* LoadQuestTable() const;
	const UDataTable* LoadDocumentTable() const;
	const UDataTable* LoadClueTable() const;
	const UDataTable* LoadReportTemplateTable() const;
	const UDataTable* LoadReportSectionTable() const;
	const UDataTable* LoadReportOptionTable() const;
	const UDataTable* LoadWritingDefinitionTable() const;
	const UDataTable* LoadDialogueTable() const;
};

