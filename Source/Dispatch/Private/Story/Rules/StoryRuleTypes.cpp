#include "Story/Rules/StoryRuleTypes.h"

#include "Commission/CommissionDefinition.h"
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

FName UDayDefinition::GetStoryContentID() const
{
	return FName(*FString::Printf(TEXT("Day.%d"), DayNumber));
}

FText UDayDefinition::GetStoryContentDisplayName() const
{
	return DayTitle;
}

EStoryContentType UDayDefinition::GetStoryContentType() const
{
	return EStoryContentType::Day;
}

TSoftObjectPtr<UTexture2D> UDayDefinition::GetStoryContentIcon() const
{
	return NotebookImage;
}

void UDayDefinition::GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
{
	OutReferences.Reset();
	for (UCommissionDefinition* Commission : NotebookCommissions)
	{
		if (Commission)
		{
			OutReferences.Add(TSoftObjectPtr<UObject>(Commission));
		}
	}
}

bool UDayDefinition::ValidateDefinition(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	if (DailyWriting.Sections.IsEmpty())
	{
		if (bAllowLegacyDayWithoutWriting)
		{
			return true;
		}
		OutErrors.Add(FText::FromString(TEXT(
			"Daily writing is required. Configure exactly three sections or enable the legacy migration switch.")));
		return false;
	}

	FString Error;
	if (!UDailyWritingSubsystem::ValidateTemplate(DailyWriting, Error))
	{
		OutErrors.Add(FText::FromString(Error));
		return false;
	}
	return true;
}

bool UDayDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	return ValidateDefinition(OutErrors);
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

	TArray<FText> Errors;
	if (!ValidateDefinition(Errors))
	{
		for (const FText& Error : Errors)
		{
			Context.AddError(Error);
		}
		return EDataValidationResult::Invalid;
	}
	return ParentResult;
}
#endif
