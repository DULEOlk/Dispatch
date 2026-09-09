#include "Story/Narrative/NarrativeFactLedger.h"

namespace
{
FText LedgerError(const FString& Message)
{
	return FText::FromString(Message);
}

}

bool FNarrativeFactLedger::RecordFact(const FStoryFactRecord& Record)
{
	if (!Record.IsValid() || Record.Key.Type == EStoryFactType::EpisodeExit || Record.Key.Type == EStoryFactType::TriggerFired)
	{
		return false;
	}

	if (const FStoryFactRecord* ExistingRecord = LatestFacts.Find(Record.Key))
	{
		if (ExistingRecord->Value == Record.Value)
		{
			return false;
		}
	}

	FStoryFactRecord ChangedRecord = Record;
	ChangedRecord.Sequence = ++NextSequence;
	LatestFacts.Add(ChangedRecord.Key, ChangedRecord);
	History.Add(ChangedRecord);
	return true;
}

bool FNarrativeFactLedger::RecordEvent(const FStoryFactRecord& Record)
{
	if (!Record.IsValid() || (Record.Key.Type != EStoryFactType::EpisodeExit && Record.Key.Type != EStoryFactType::TriggerFired))
	{
		return false;
	}

	FStoryFactRecord AppendedRecord = Record;
	AppendedRecord.Sequence = ++NextSequence;
	LatestFacts.Add(AppendedRecord.Key, AppendedRecord);
	History.Add(AppendedRecord);
	return true;
}

bool FNarrativeFactLedger::TryGetLatestFact(const FStoryFactKey& Key, FStoryFactRecord& OutRecord) const
{
	if (const FStoryFactRecord* Record = LatestFacts.Find(Key))
	{
		OutRecord = *Record;
		return true;
	}

	return false;
}

bool FNarrativeFactLedger::HasFact(const FStoryFactKey& Key) const
{
	return LatestFacts.Contains(Key);
}

const TArray<FStoryFactRecord>& FNarrativeFactLedger::GetHistory() const
{
	return History;
}

bool FNarrativeFactLedger::RestoreHistory(
	const TArray<FStoryFactRecord>& SavedHistory,
	FText& OutError)
{
	TMap<FStoryFactKey, FStoryFactRecord> RestoredLatestFacts;
	for (int32 Index = 0; Index < SavedHistory.Num(); ++Index)
	{
		const FStoryFactRecord& Record = SavedHistory[Index];
		if (!Record.Key.IsValid())
		{
			OutError = LedgerError(FString::Printf(
				TEXT("Narrative fact history record %d has an invalid key."),
				Index));
			return false;
		}
		if (!Record.Value.IsValid())
		{
			OutError = LedgerError(FString::Printf(
				TEXT("Narrative fact history record %d has an invalid or None value."),
				Index));
			return false;
		}

		const int64 ExpectedSequence = static_cast<int64>(Index) + 1;
		if (Record.Sequence <= 0 || Record.Sequence != ExpectedSequence)
		{
			OutError = LedgerError(FString::Printf(
				TEXT("Narrative fact history record %d has sequence %lld; expected contiguous sequence %lld."),
				Index,
				Record.Sequence,
				ExpectedSequence));
			return false;
		}

		if (const FStoryFactRecord* ExistingRecord = RestoredLatestFacts.Find(Record.Key))
		{
			if (Record.Key.Type != EStoryFactType::EpisodeExit && Record.Key.Type != EStoryFactType::TriggerFired
				&& ExistingRecord->Value == Record.Value)
			{
				OutError = LedgerError(FString::Printf(
					TEXT("Narrative fact history record %d duplicates an identical no-change value from sequence %lld."),
					Index,
					ExistingRecord->Sequence));
				return false;
			}
		}
		RestoredLatestFacts.Add(Record.Key, Record);
	}

	LatestFacts = MoveTemp(RestoredLatestFacts);
	History = SavedHistory;
	NextSequence = SavedHistory.IsEmpty() ? 0 : SavedHistory.Last().Sequence;
	OutError = FText::GetEmpty();
	return true;
}

void FNarrativeFactLedger::Reset()
{
	LatestFacts.Reset();
	History.Reset();
	NextSequence = 0;
}
