#pragma once

#include "CoreMinimal.h"
#include "Story/Narrative/NarrativeTypes.h"

class UStoryCampaignDefinition;
class UStoryEpisodeDefinition;

/** Authoring validation only. The fact ledger remains independent of asset loading. */
class DISPATCH_API FNarrativeDataContract
{
public:
	static bool ValidateAction(const FNarrativeActionDefinition& Action, FText& OutError);
	static void ValidateReferences(const UStoryCampaignDefinition& Campaign,
		const UStoryEpisodeDefinition& Episode, TArray<FText>& OutErrors);
};
