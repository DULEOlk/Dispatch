#include "Quest/ClueSubsystem.h"

#include "Engine/DataTable.h"
#include "Quest/DispatchContentSettings.h"

bool UClueSubsystem::CollectClue(const FName ClueID)
{
	if (ClueID.IsNone())
	{
		return false;
	}

	FClueDefinitionRow Definition;
	if (!FindClueDefinition(ClueID, Definition))
	{
		return false;
	}

	const bool bAlreadyCollected = CollectedClueIDs.Contains(ClueID);
	CollectedClueIDs.Add(ClueID);
	if (!bAlreadyCollected)
	{
		OnClueCollected.Broadcast(ClueID);
		OnClueCollectedNative.Broadcast(ClueID);
	}

	return true;
}

bool UClueSubsystem::HasClue(const FName ClueID) const
{
	return !ClueID.IsNone() && CollectedClueIDs.Contains(ClueID);
}

bool UClueSubsystem::HasClueDefinition(const FName ClueID) const
{
	FClueDefinitionRow Definition;
	return FindClueDefinition(ClueID, Definition);
}

bool UClueSubsystem::FindClueDefinition(const FName ClueID, FClueDefinitionRow& OutDefinition) const
{
	OutDefinition = FClueDefinitionRow();
	if (ClueID.IsNone())
	{
		return false;
	}

	const UDataTable* ClueTable = ResolveClueTable();
	if (!ClueTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Clue table is not configured."));
		return false;
	}

	const FClueDefinitionRow* Definition = ClueTable->FindRow<FClueDefinitionRow>(
		ClueID,
		TEXT("Resolve clue definition"),
		false);
	if (!Definition)
	{
		UE_LOG(LogTemp, Warning, TEXT("Unknown clue ID: %s"), *ClueID.ToString());
		return false;
	}

	OutDefinition = *Definition;
	return true;
}

TArray<FName> UClueSubsystem::GetCollectedClueIDs() const
{
	return CollectedClueIDs.Array();
}

const UDataTable* UClueSubsystem::ResolveClueTable() const
{
	if (bUseClueTableForTesting)
	{
		return ClueTableForTesting;
	}

	return GetDefault<UDispatchContentSettings>()->LoadClueTable();
}

#if WITH_DEV_AUTOMATION_TESTS
void UClueSubsystem::SetClueTableForTesting(UDataTable* InClueTable)
{
	bUseClueTableForTesting = true;
	ClueTableForTesting = InClueTable;
}
#endif

