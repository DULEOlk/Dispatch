#pragma once

#include "CoreMinimal.h"
#include "Quest/ReadableContentTypes.h"
#include "Quest/QuestTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestContentSubsystem.generated.h"

class UDataTable;

UCLASS(BlueprintType)
class DISPATCH_API UQuestContentSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Quest|Content")
	bool ResolveQuestContent(FName QuestID, FResolvedQuestContent& OutContent) const;

	UFUNCTION(BlueprintPure, Category = "Quest|Content")
	bool BuildDocumentRichText(FName DocumentID, FText& OutRichText) const;

	UFUNCTION(BlueprintPure, Category = "Quest|Report")
	bool BuildQuestDefinition(FName QuestID, FQuestDefinition& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Quest|Commission")
	bool ResolveQuestDispatchRuleID(FName QuestID, FName& OutRuleSetID) const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetTablesForTesting(UDataTable* InQuestTable, UDataTable* InDocumentTable, UDataTable* InClueTable);
	void SetReportTablesForTesting(UDataTable* InTemplateTable, UDataTable* InSectionTable, UDataTable* InOptionTable);
#endif

private:
	const UDataTable* ResolveQuestTable() const;
	const UDataTable* ResolveDocumentTable() const;
	const UDataTable* ResolveClueTable() const;
	const UDataTable* ResolveReportTemplateTable() const;
	const UDataTable* ResolveReportSectionTable() const;
	const UDataTable* ResolveReportOptionTable() const;
	static FString EscapeRichText(const FString& Text);

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> QuestTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> DocumentTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ClueTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ReportTemplateTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ReportSectionTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ReportOptionTableForTesting;

	bool bUseTablesForTesting = false;
	bool bUseReportTablesForTesting = false;
};

