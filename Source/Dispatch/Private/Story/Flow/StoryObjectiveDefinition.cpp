#include "Story/Flow/StoryObjectiveDefinition.h"

bool UStoryObjectiveDefinition::IsDefinitionValid() const
{
	return !ObjectiveID.IsNone()
		&& !ObjectiveText.IsEmpty()
		&& CompletionTrigger.IsValid()
		&& (!bShowMarker || !TargetID.IsNone());
}

bool UStoryObjectiveDefinition::MatchesSignal(const FStorySignal& Signal) const
{
	return CompletionTrigger.IsValid()
		&& Signal.Trigger == CompletionTrigger
		&& (CompletionSourceID.IsNone() || Signal.SourceID == CompletionSourceID)
		&& (CompletionContextName.IsNone() || Signal.ContextName == CompletionContextName)
		&& (!bMatchContextValue || Signal.ContextValue == ContextValue);
}
