#include "Story/Rules/StoryRuleTypes.h"

#include "Writing/DailyWritingSubsystem.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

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

#if WITH_EDITOR
EDataValidationResult UDayDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	if (DailyWriting.Sections.IsEmpty())
	{
		if (bAllowLegacyDayWithoutWriting)
		{
			Context.AddWarning(FText::FromString(TEXT(
				"Daily writing is empty. This day is allowed only by the legacy migration switch.")));
			return ParentResult;
		}
		Context.AddError(FText::FromString(TEXT(
			"Daily writing is required. Configure exactly three sections or enable the legacy migration switch.")));
		return EDataValidationResult::Invalid;
	}

	FString Error;
	if (!UDailyWritingSubsystem::ValidateTemplate(DailyWriting, Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return ParentResult;
}
#endif
