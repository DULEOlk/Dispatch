#include "Story/Rules/StoryRuleTypes.h"

bool FStoryConditionList::Matches(const FStoryEvaluationContext& Context) const
{
	if (Conditions.IsEmpty()) return true;
	if (MatchMode == EStoryConditionMatchMode::MatchAll)
	{
		for (const UStoryConditionBase* Condition : Conditions) if (!IsValid(Condition) || !Condition->Matches(Context)) return false;
		return true;
	}
	for (const UStoryConditionBase* Condition : Conditions) if (IsValid(Condition) && Condition->Matches(Context)) return true;
	return false;
}

bool UStoryEventRuleAsset::Matches(const FStoryEvaluationContext& Context) const
{
	return bEnabled && !EventID.IsNone() && Trigger.IsValid() && Context.Signal.Trigger.MatchesTagExact(Trigger)
		&& (SourceID.IsNone() || SourceID == Context.Signal.SourceID) && Conditions.Matches(Context);
}
