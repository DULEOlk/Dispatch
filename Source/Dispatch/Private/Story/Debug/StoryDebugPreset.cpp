#include "Story/Debug/StoryDebugPreset.h"

#include "Story/State/StoryWorldStateSubsystem.h"

void UStoryDebugPreset::ApplyWorldState(UStoryWorldStateSubsystem* WorldState) const
{
	if (!IsValid(WorldState))
	{
		return;
	}

	for (const FGameplayTag Tag : WorldTags)
	{
		WorldState->AddTag(Tag);
	}

	for (const TPair<FName, int32>& Entry : WorldValues)
	{
		WorldState->SetValue(Entry.Key, Entry.Value);
	}

	for (const TPair<FName, FName>& Entry : NamedResults)
	{
		WorldState->SetNamedResult(Entry.Key, Entry.Value);
	}

	for (const FName ID : ConsumedIDs)
	{
		WorldState->MarkConsumed(ID);
	}
}
