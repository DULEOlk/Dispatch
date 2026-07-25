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

