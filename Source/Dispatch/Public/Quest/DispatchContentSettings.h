#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DispatchContentSettings.generated.h"

class UDataTable;
class UDialogueScreenWidget;
class UCommissionUIBase;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Dispatch Content"))
class DISPATCH_API UDispatchContentSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only legacy quest table. Use CommissionDefinition and UDayDefinition assets."))
	TSoftObjectPtr<UDataTable> QuestTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> DocumentTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> ClueTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only. Put daily writing sections directly on UDayDefinition."))
	TSoftObjectPtr<UDataTable> ReportTemplateTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only. Put daily writing sections directly on UDayDefinition."))
	TSoftObjectPtr<UDataTable> ReportSectionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only. Put daily writing options directly on UDayDefinition."))
	TSoftObjectPtr<UDataTable> ReportOptionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Report", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only. Use UDailyWritingSubsystem with UDayDefinition::DailyWriting."))
	TSoftObjectPtr<UDataTable> WritingDefinitionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Dialogue", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only. Create one UDialogueDefinition asset per conversation session."))
	TSoftObjectPtr<UDataTable> DialogueTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|NPC Scene")
	TSoftObjectPtr<UDataTable> NPCSceneTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|NPC Interaction")
	TSoftObjectPtr<UDataTable> NPCInteractionTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|NPC Interaction")
	TSoftClassPtr<UDialogueScreenWidget> DialogueWidgetClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Commission", meta = (DeprecatedProperty,
		DeprecationMessage = "Migration-only. Create one UCommissionDefinition asset per commission."))
	TSoftObjectPtr<UDataTable> CommissionRulesTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content|Commission")
	TSoftClassPtr<UCommissionUIBase> CommissionWidgetClass;

	const UDataTable* LoadQuestTable() const;
	const UDataTable* LoadDocumentTable() const;
	const UDataTable* LoadClueTable() const;
	const UDataTable* LoadReportTemplateTable() const;
	const UDataTable* LoadReportSectionTable() const;
	const UDataTable* LoadReportOptionTable() const;
	const UDataTable* LoadWritingDefinitionTable() const;
	const UDataTable* LoadDialogueTable() const;
	const UDataTable* LoadNPCSceneTable() const;
	const UDataTable* LoadNPCInteractionTable() const;
	const UDataTable* LoadCommissionRulesTable() const;
};

