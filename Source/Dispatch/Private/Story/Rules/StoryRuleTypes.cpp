#include "Story/Rules/StoryRuleTypes.h"

#include "Commission/CommissionDefinition.h"
#include "Quest/ClueDefinition.h"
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
	if (!NotebookCommissionReferences.IsEmpty())
	{
		for (const TSoftObjectPtr<UCommissionDefinition>& Commission : NotebookCommissionReferences)
		{
			if (!Commission.IsNull())
			{
				OutReferences.AddUnique(TSoftObjectPtr<UObject>(Commission.ToSoftObjectPath()));
			}
		}
	}
	else for (UCommissionDefinition* Commission : NotebookCommissions)
	{
		if (Commission)
		{
			OutReferences.Add(TSoftObjectPtr<UObject>(Commission));
		}
	}
	for (const FDailyWritingSection& Section : DailyWriting.Sections)
	{
		for (const FDailyWritingOption& Option : Section.Options)
		{
			for (const TSoftObjectPtr<UClueDefinition>& Clue : Option.Conditions.RequiredClues)
			{
				if (!Clue.IsNull())
				{
					OutReferences.AddUnique(TSoftObjectPtr<UObject>(Clue.ToSoftObjectPath()));
				}
			}
		}
	}
}

void UDayDefinition::GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const
{
	OutReferences.Reset();
	for (int32 Index = 0; Index < NotebookCommissionReferences.Num(); ++Index)
	{
		OutReferences.Add({FString::Printf(TEXT("NotebookCommissionReferences[%d]"), Index),
			TSoftObjectPtr<UObject>(NotebookCommissionReferences[Index].ToSoftObjectPath())});
	}
	if (NotebookCommissionReferences.IsEmpty())
	{
		for (int32 Index = 0; Index < NotebookCommissions.Num(); ++Index)
		{
			if (NotebookCommissions[Index]) OutReferences.Add({
				FString::Printf(TEXT("NotebookCommissions[%d]"), Index), TSoftObjectPtr<UObject>(NotebookCommissions[Index])});
		}
	}
	for (int32 SectionIndex = 0; SectionIndex < DailyWriting.Sections.Num(); ++SectionIndex)
	{
		const FDailyWritingSection& Section = DailyWriting.Sections[SectionIndex];
		for (int32 OptionIndex = 0; OptionIndex < Section.Options.Num(); ++OptionIndex)
		{
			const auto& Clues = Section.Options[OptionIndex].Conditions.RequiredClues;
			for (int32 ClueIndex = 0; ClueIndex < Clues.Num(); ++ClueIndex)
			{
				OutReferences.Add({FString::Printf(TEXT("DailyWriting.Sections[%d].Options[%d].Conditions.RequiredClues[%d]"), SectionIndex, OptionIndex, ClueIndex),
					TSoftObjectPtr<UObject>(Clues[ClueIndex].ToSoftObjectPath())});
			}
		}
	}
}

void UDayDefinition::GetResolvedNotebookCommissions(TArray<UCommissionDefinition*>& OutCommissions) const
{
	OutCommissions.Reset();
	if (!NotebookCommissionReferences.IsEmpty())
	{
		for (const TSoftObjectPtr<UCommissionDefinition>& Commission : NotebookCommissionReferences)
		{
			if (UCommissionDefinition* Loaded = Commission.LoadSynchronous())
			{
				OutCommissions.Add(Loaded);
			}
		}
		return;
	}
	for (UCommissionDefinition* Commission : NotebookCommissions)
	{
		if (Commission)
		{
			OutCommissions.Add(Commission);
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
	if (DailyWriting.Sections.IsEmpty() && bAllowLegacyDayWithoutWriting)
	{
		Context.AddWarning(FText::FromString(TEXT(
			"Daily writing is empty. This day is allowed only by the legacy migration switch.")));
		return ParentResult;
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
