#include "Quest/DispatchContentSettings.h"

#include "Engine/DataTable.h"

const UDataTable* UDispatchContentSettings::LoadQuestTable() const
{
	return QuestTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadDocumentTable() const
{
	return DocumentTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadClueTable() const
{
	return ClueTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadReportTemplateTable() const
{
	return ReportTemplateTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadReportSectionTable() const
{
	return ReportSectionTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadReportOptionTable() const
{
	return ReportOptionTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadWritingDefinitionTable() const
{
	return WritingDefinitionTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadDialogueTable() const
{
	return DialogueTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadNPCSceneTable() const
{
	return NPCSceneTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadNPCInteractionTable() const
{
	return NPCInteractionTable.LoadSynchronous();
}

const UDataTable* UDispatchContentSettings::LoadCommissionRulesTable() const
{
	return CommissionRulesTable.LoadSynchronous();
}
