#include "Story/State/StoryWorldStateSubsystem.h"

void UStoryWorldStateSubsystem::ResetState()
{
	if (Tags.IsEmpty() && Values.IsEmpty() && NamedResults.IsEmpty() && ConsumedIDs.IsEmpty())
	{
		return;
	}

	Tags.Reset();
	Values.Reset();
	NamedResults.Reset();
	ConsumedIDs.Reset();
	Changed();
}

void UStoryWorldStateSubsystem::AddTag(const FGameplayTag Tag) { if (Tag.IsValid() && !Tags.HasTagExact(Tag)) { Tags.AddTag(Tag); Changed(); } }
void UStoryWorldStateSubsystem::RemoveTag(const FGameplayTag Tag) { if (Tag.IsValid() && Tags.HasTagExact(Tag)) { Tags.RemoveTag(Tag); Changed(); } }
bool UStoryWorldStateSubsystem::HasTag(const FGameplayTag Tag) const { return Tag.IsValid() && Tags.HasTag(Tag); }
void UStoryWorldStateSubsystem::SetValue(const FName Key, const int32 Value) { if (!Key.IsNone() && GetValue(Key) != Value) { Values.Add(Key, Value); Changed(); } }
void UStoryWorldStateSubsystem::AddValue(const FName Key, const int32 Delta) { if (!Key.IsNone() && Delta != 0) { Values.FindOrAdd(Key) += Delta; Changed(); } }
int32 UStoryWorldStateSubsystem::GetValue(const FName Key) const { return Values.FindRef(Key); }
void UStoryWorldStateSubsystem::SetNamedResult(const FName Key, const FName Value) { if (!Key.IsNone() && GetNamedResult(Key) != Value) { NamedResults.Add(Key, Value); Changed(); } }
FName UStoryWorldStateSubsystem::GetNamedResult(const FName Key) const { return NamedResults.FindRef(Key); }
void UStoryWorldStateSubsystem::MarkConsumed(const FName ID) { if (!ID.IsNone() && !ConsumedIDs.Contains(ID)) { ConsumedIDs.Add(ID); Changed(); } }
bool UStoryWorldStateSubsystem::IsConsumed(const FName ID) const { return !ID.IsNone() && ConsumedIDs.Contains(ID); }
void UStoryWorldStateSubsystem::Changed() { OnStoryStateChanged.Broadcast(); }
