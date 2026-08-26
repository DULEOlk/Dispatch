#include "Quest/ClueSubsystem.h"

#include "Commission/CommissionDefinition.h"
#include "Engine/DataTable.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/InferenceDefinition.h"
#include "Story/Content/StoryContentCatalog.h"

void UClueSubsystem::SetContentCatalog(UStoryContentCatalog* InContentCatalog)
{
	ContentCatalog = InContentCatalog;
}

bool UClueSubsystem::CollectClue(const FName ClueID)
{
	return CollectClueWithContext(ClueID, INDEX_NONE, NAME_None, NAME_None);
}

bool UClueSubsystem::CollectClueWithContext(
	const FName ClueID,
	const int32 AcquiredDay,
	const FName SourceID,
	const FName CommissionID)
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

	if (FCollectedClueRecord* Existing = CollectedClues.Find(ClueID))
	{
		if (Existing->AcquiredDay == INDEX_NONE && AcquiredDay != INDEX_NONE) Existing->AcquiredDay = AcquiredDay;
		if (Existing->SourceID.IsNone() && !SourceID.IsNone()) Existing->SourceID = SourceID;
		if (Existing->CommissionID.IsNone() && !CommissionID.IsNone()) Existing->CommissionID = CommissionID;
	}
	else
	{
		FCollectedClueRecord Record;
		Record.ClueID = ClueID;
		Record.AcquiredDay = AcquiredDay;
		Record.SourceID = SourceID;
		Record.CommissionID = CommissionID;
		CollectedClues.Add(ClueID, Record);
		OnClueCollected.Broadcast(ClueID);
		OnClueCollectedNative.Broadcast(ClueID);
	}

	return true;
}

bool UClueSubsystem::HasClue(const FName ClueID) const
{
	return !ClueID.IsNone() && CollectedClues.Contains(ClueID);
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

	if (const UClueDefinition* DefinitionAsset = FindClueDefinitionAsset(ClueID))
	{
		OutDefinition = DefinitionAsset->MakeLegacyRow();
		return true;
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

UClueDefinition* UClueSubsystem::FindClueDefinitionAsset(const FName ClueID) const
{
	if (ClueID.IsNone() || !ContentCatalog)
	{
		return nullptr;
	}

	return Cast<UClueDefinition>(ContentCatalog->FindContentByID(ClueID));
}

TArray<FName> UClueSubsystem::GetCollectedClueIDs() const
{
	TArray<FName> Result;
	CollectedClues.GetKeys(Result);
	return Result;
}

TArray<FCollectedClueRecord> UClueSubsystem::GetCollectedClueRecords() const
{
	TArray<FCollectedClueRecord> Result;
	CollectedClues.GenerateValueArray(Result);
	return Result;
}

UInferenceDefinition* UClueSubsystem::FindInferenceForPair(
	const FName FirstClueID,
	const FName SecondClueID) const
{
	if (FirstClueID.IsNone() || SecondClueID.IsNone() || FirstClueID == SecondClueID || !ContentCatalog)
	{
		return nullptr;
	}

	for (const TSoftObjectPtr<UInferenceDefinition>& InferenceReference : ContentCatalog->Inferences)
	{
		UInferenceDefinition* Inference = InferenceReference.LoadSynchronous();
		if (Inference && Inference->MatchesClues(FirstClueID, SecondClueID))
		{
			return Inference;
		}
	}
	return nullptr;
}

bool UClueSubsystem::TryUnlockInferenceFromPair(
	const FName FirstClueID,
	const FName SecondClueID,
	const int32 UnlockedDay,
	UInferenceDefinition*& OutInference)
{
	OutInference = nullptr;
	if (FirstClueID.IsNone() || SecondClueID.IsNone() || FirstClueID == SecondClueID
		|| !HasClue(FirstClueID) || !HasClue(SecondClueID))
	{
		return false;
	}

	UInferenceDefinition* Inference = FindInferenceForPair(FirstClueID, SecondClueID);
	if (!Inference || Inference->InferenceID.IsNone())
	{
		return false;
	}

	OutInference = Inference;
	if (UnlockedInferences.Contains(Inference->InferenceID))
	{
		return true;
	}

	FUnlockedInferenceRecord Record;
	Record.InferenceID = Inference->InferenceID;
	Record.UnlockedDay = UnlockedDay;
	Record.ProducedFact = Inference->MakeProducedFactRecord(UnlockedDay);
	UnlockedInferences.Add(Record.InferenceID, Record);
	return true;
}

bool UClueSubsystem::HasInference(const FName InferenceID) const
{
	return !InferenceID.IsNone() && UnlockedInferences.Contains(InferenceID);
}

TArray<FName> UClueSubsystem::GetUnlockedInferenceIDs() const
{
	TArray<FName> Result;
	UnlockedInferences.GetKeys(Result);
	return Result;
}

TArray<FUnlockedInferenceRecord> UClueSubsystem::GetUnlockedInferenceRecords() const
{
	TArray<FUnlockedInferenceRecord> Result;
	UnlockedInferences.GenerateValueArray(Result);
	return Result;
}

bool UClueSubsystem::UnlockLead(
	const FName LeadID,
	const int32 UnlockedDay,
	const FName CommissionID)
{
	if (LeadID.IsNone())
	{
		return false;
	}
	const FName LeadKey = MakeLeadKey(CommissionID, LeadID);
	if (FUnlockedLeadRecord* Existing = UnlockedLeads.Find(LeadKey))
	{
		if (Existing->UnlockedDay == INDEX_NONE && UnlockedDay != INDEX_NONE) Existing->UnlockedDay = UnlockedDay;
		return true;
	}

	FUnlockedLeadRecord Record;
	Record.LeadID = LeadID;
	Record.UnlockedDay = UnlockedDay;
	Record.CommissionID = CommissionID;
	UnlockedLeads.Add(LeadKey, Record);
	OnLeadUnlocked.Broadcast(LeadID);
	return true;
}

bool UClueSubsystem::HasLead(const FName LeadID) const
{
	if (LeadID.IsNone()) return false;
	for (const TPair<FName, FUnlockedLeadRecord>& Pair : UnlockedLeads)
	{
		if (Pair.Value.LeadID == LeadID) return true;
	}
	return false;
}

bool UClueSubsystem::HasLeadForCommission(const FName CommissionID, const FName LeadID) const
{
	return !CommissionID.IsNone() && !LeadID.IsNone()
		&& UnlockedLeads.Contains(MakeLeadKey(CommissionID, LeadID));
}

TArray<FName> UClueSubsystem::GetUnlockedLeadIDs() const
{
	TArray<FName> Result;
	for (const TPair<FName, FUnlockedLeadRecord>& Pair : UnlockedLeads) Result.Add(Pair.Value.LeadID);
	return Result;
}

TArray<FName> UClueSubsystem::GetUnlockedLeadIDsForCommission(const FName CommissionID) const
{
	TArray<FName> Result;
	for (const TPair<FName, FUnlockedLeadRecord>& Pair : UnlockedLeads)
	{
		if (Pair.Value.CommissionID == CommissionID) Result.Add(Pair.Value.LeadID);
	}
	return Result;
}

TArray<FUnlockedLeadRecord> UClueSubsystem::GetUnlockedLeadRecords() const
{
	TArray<FUnlockedLeadRecord> Result;
	UnlockedLeads.GenerateValueArray(Result);
	return Result;
}

bool UClueSubsystem::TryUnlockLeadFromPair(
	const UCommissionDefinition* Commission,
	const FName FirstClueID,
	const FName SecondClueID,
	const int32 UnlockedDay,
	FName& OutLeadID)
{
	OutLeadID = NAME_None;
	if (!IsValid(Commission) || FirstClueID.IsNone() || SecondClueID.IsNone()
		|| FirstClueID == SecondClueID || !HasClue(FirstClueID) || !HasClue(SecondClueID))
	{
		return false;
	}

	for (const FCommissionLeadDefinition& Lead : Commission->Leads)
	{
		const bool bMatches =
			(Lead.FirstClueID == FirstClueID && Lead.SecondClueID == SecondClueID)
			|| (Lead.FirstClueID == SecondClueID && Lead.SecondClueID == FirstClueID);
		if (!bMatches)
		{
			continue;
		}
		if (!UnlockLead(Lead.LeadID, UnlockedDay, Commission->CommissionID))
		{
			return false;
		}
		OutLeadID = Lead.LeadID;
		return true;
	}
	return false;
}

FName UClueSubsystem::MakeLeadKey(const FName CommissionID, const FName LeadID)
{
	return CommissionID.IsNone()
		? LeadID
		: FName(*FString::Printf(TEXT("%s::%s"), *CommissionID.ToString(), *LeadID.ToString()));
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

