#pragma once

#include "CoreMinimal.h"
#include "Story/Narrative/NarrativeTypes.h"

struct DISPATCH_API FNarrativeFactLedger
{
	bool RecordFact(const FStoryFactRecord& Record);
	bool RecordEvent(const FStoryFactRecord& Record);
	bool TryGetLatestFact(const FStoryFactKey& Key, FStoryFactRecord& OutRecord) const;
	bool HasFact(const FStoryFactKey& Key) const;
	const TArray<FStoryFactRecord>& GetHistory() const;
	bool RestoreHistory(const TArray<FStoryFactRecord>& SavedHistory, FText& OutError);
	void Reset();

private:
	TMap<FStoryFactKey, FStoryFactRecord> LatestFacts;
	TArray<FStoryFactRecord> History;
	int64 NextSequence = 0;
};
