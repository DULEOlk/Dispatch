#include "Writing/DailyWritingSubsystem.h"

#include "Commission/CommissionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"

namespace
{
constexpr int32 RequiredDailySectionCount = 3;

FName ContributionKey(const EWritingStance Stance)
{
	switch (Stance)
	{
	case EWritingStance::Truthful: return TEXT("Journal.Truthful");
	case EWritingStance::Cautious: return TEXT("Journal.Cautious");
	case EWritingStance::Concealing: return TEXT("Journal.Concealing");
	case EWritingStance::Official: return TEXT("Journal.Official");
	default: return NAME_None;
	}
}

}

void FDailyWritingCondition::GetResolvedRequiredClueIDs(TArray<FName>& OutClueIDs) const
{
	OutClueIDs.Reset();
	if (!RequiredClues.IsEmpty())
	{
		for (const TSoftObjectPtr<UClueDefinition>& ClueReference : RequiredClues)
		{
			if (const UClueDefinition* Clue = ClueReference.LoadSynchronous())
			{
				OutClueIDs.Add(Clue->ClueID);
			}
		}
		return;
	}
	OutClueIDs = RequiredClueIDs;
}

bool UDailyWritingSubsystem::ValidateTemplate(const FDailyWritingTemplate& Template, FString& OutError)
{
	OutError.Reset();
	if (Template.Sections.Num() != RequiredDailySectionCount)
	{
		OutError = FString::Printf(TEXT("Daily writing requires exactly %d sections."), RequiredDailySectionCount);
		return false;
	}

	TSet<FName> SectionIDs;
	TSet<FName> OptionIDs;
	for (const FDailyWritingSection& Section : Template.Sections)
	{
		if (Section.SectionID.IsNone() || SectionIDs.Contains(Section.SectionID))
		{
			OutError = TEXT("Every writing section needs a unique, non-empty SectionID.");
			return false;
		}
		SectionIDs.Add(Section.SectionID);
		if (Section.Options.IsEmpty())
		{
			OutError = FString::Printf(TEXT("Section '%s' has no options."), *Section.SectionID.ToString());
			return false;
		}

		int32 DefaultCount = 0;
		for (const FDailyWritingOption& Option : Section.Options)
		{
			if (Option.OptionID.IsNone() || OptionIDs.Contains(Option.OptionID))
			{
				OutError = TEXT("Every writing option needs a globally unique, non-empty OptionID.");
				return false;
			}
			OptionIDs.Add(Option.OptionID);
			TArray<FName> RequiredClueIDs;
			Option.Conditions.GetResolvedRequiredClueIDs(RequiredClueIDs);
			if (Option.Conditions.RequiredClues.ContainsByPredicate(
				[](const TSoftObjectPtr<UClueDefinition>& Clue) { return Clue.IsNull(); }))
			{
				OutError = FString::Printf(TEXT("Option '%s' has an empty required Clue reference."), *Option.OptionID.ToString());
				return false;
			}
			for (const FName ClueID : RequiredClueIDs)
			{
				if (ClueID.IsNone())
				{
					OutError = FString::Printf(TEXT("Option '%s' has an empty required ClueID."), *Option.OptionID.ToString());
					return false;
				}
			}
			for (const FWritingLeadRequirement& Lead : Option.Conditions.RequiredLeads)
			{
				if (Lead.CommissionID.IsNone() || Lead.LeadID.IsNone())
				{
					OutError = FString::Printf(TEXT("Option '%s' has an incomplete lead requirement."), *Option.OptionID.ToString());
					return false;
				}
			}
			for (const FWritingCommissionOutcomeRequirement& Outcome : Option.Conditions.RequiredCommissionOutcomes)
			{
				if (Outcome.CommissionID.IsNone() || Outcome.OutcomeID.IsNone())
				{
					OutError = FString::Printf(TEXT("Option '%s' has an incomplete commission outcome requirement."), *Option.OptionID.ToString());
					return false;
				}
			}
			for (const FWritingNamedResultRequirement& Result : Option.Conditions.RequiredNamedResults)
			{
				if (Result.Key.IsNone() || Result.Value.IsNone())
				{
					OutError = FString::Printf(TEXT("Option '%s' has an incomplete named result requirement."), *Option.OptionID.ToString());
					return false;
				}
			}
			if (Option.bDefaultOption)
			{
				++DefaultCount;
				if (Option.Conditions.HasRequirements())
				{
					OutError = FString::Printf(TEXT("Default option '%s' must be unconditional."), *Option.OptionID.ToString());
					return false;
				}
			}
			else if (!Option.Conditions.HasRequirements())
			{
				OutError = FString::Printf(TEXT("Non-default option '%s' needs an unlock condition."), *Option.OptionID.ToString());
				return false;
			}
		}
		if (DefaultCount != 1)
		{
			OutError = FString::Printf(TEXT("Section '%s' requires exactly one default option."), *Section.SectionID.ToString());
			return false;
		}
	}
	return true;
}

bool UDailyWritingSubsystem::BeginDay(UDayDefinition* DayDefinition)
{
	if (!DayDefinition || DayDefinition->DayNumber <= 0 || HasSubmittedDay(DayDefinition->DayNumber))
	{
		return false;
	}
	if (ActiveDayDefinition == DayDefinition)
	{
		return true;
	}
	FString Error;
	if (!ValidateTemplate(DayDefinition->DailyWriting, Error))
	{
		return false;
	}
	ActiveDayDefinition = DayDefinition;
	SelectedOptionIDs.Reset();
	bSubmissionEnabled = true;
	return true;
}

int32 UDailyWritingSubsystem::GetCurrentDay() const
{
	return ActiveDayDefinition ? ActiveDayDefinition->DayNumber : INDEX_NONE;
}

TArray<FDailyWritingOption> UDailyWritingSubsystem::GetAvailableOptions(const FName SectionID) const
{
	TArray<FDailyWritingOption> Result;
	if (const FDailyWritingSection* Section = FindSection(SectionID))
	{
		for (const FDailyWritingOption& Option : Section->Options)
		{
			if (IsOptionVisible(Option))
			{
				Result.Add(Option);
			}
		}
	}
	return Result;
}

bool UDailyWritingSubsystem::SelectOption(const FName SectionID, const FName OptionID)
{
	if (!ActiveDayDefinition || HasSubmittedDay(ActiveDayDefinition->DayNumber))
	{
		return false;
	}
	const FDailyWritingSection* Section = FindSection(SectionID);
	const FDailyWritingOption* Option = Section ? FindOption(*Section, OptionID) : nullptr;
	if (!Option || !IsOptionVisible(*Option))
	{
		return false;
	}
	SelectedOptionIDs.Add(SectionID, OptionID);
	return true;
}

FName UDailyWritingSubsystem::GetSelectedOptionID(const FName SectionID) const
{
	return SelectedOptionIDs.FindRef(SectionID);
}

bool UDailyWritingSubsystem::CanSubmitCurrentDay() const
{
	if (!bSubmissionEnabled || !ActiveDayDefinition || HasSubmittedDay(ActiveDayDefinition->DayNumber))
	{
		return false;
	}
	for (const FDailyWritingSection& Section : ActiveDayDefinition->DailyWriting.Sections)
	{
		const FDailyWritingOption* Option = FindOption(Section, SelectedOptionIDs.FindRef(Section.SectionID));
		if (!Option || !IsOptionVisible(*Option))
		{
			return false;
		}
	}
	return ActiveDayDefinition->DailyWriting.Sections.Num() == RequiredDailySectionCount;
}

bool UDailyWritingSubsystem::SubmitCurrentDay(FSubmittedDailyRecord& OutRecord)
{
	OutRecord = FSubmittedDailyRecord();
	if (!CanSubmitCurrentDay())
	{
		return false;
	}
	UStoryWorldStateSubsystem* WorldState = ResolveWorldState();
	if (!WorldState)
	{
		return false;
	}

	UDayDefinition* const SubmittedDayDefinition = ActiveDayDefinition;
	FSubmittedDailyRecord Record;
	Record.SourceDay = SubmittedDayDefinition;
	Record.Day = ActiveDayDefinition->DayNumber;
	Record.SelectedOptionIDs = SelectedOptionIDs;
	int32 CredibilityTotal = 0;
	for (const FDailyWritingSection& Section : ActiveDayDefinition->DailyWriting.Sections)
	{
		const FDailyWritingOption* Option = FindOption(Section, SelectedOptionIDs.FindRef(Section.SectionID));
		check(Option);
		CredibilityTotal += static_cast<int32>(Option->CredibilityGrade);
		switch (Option->HiddenStance)
		{
		case EWritingStance::Truthful: ++Record.Contributions.Truthful; break;
		case EWritingStance::Cautious: ++Record.Contributions.Cautious; break;
		case EWritingStance::Concealing: ++Record.Contributions.Concealing; break;
		case EWritingStance::Official: ++Record.Contributions.Official; break;
		default: break;
		}
		Record.KeyEndingTags.AppendTags(Option->KeyEndingTags);
	}
	const int32 Grade = FMath::Clamp(FMath::RoundToInt(
		static_cast<float>(CredibilityTotal) / RequiredDailySectionCount), 0, 3);
	Record.CredibilityGrade = static_cast<EWritingCredibilityGrade>(Grade);

	WorldState->AddValue(ContributionKey(EWritingStance::Truthful), Record.Contributions.Truthful);
	WorldState->AddValue(ContributionKey(EWritingStance::Cautious), Record.Contributions.Cautious);
	WorldState->AddValue(ContributionKey(EWritingStance::Concealing), Record.Contributions.Concealing);
	WorldState->AddValue(ContributionKey(EWritingStance::Official), Record.Contributions.Official);
	WorldState->AddValue(TEXT("Journal.Credibility"), Grade);
	for (const FGameplayTag Tag : Record.KeyEndingTags)
	{
		WorldState->AddTag(Tag);
	}

	SubmittedRecords.Add(Record.Day, Record);
	OutRecord = Record;
	// Keep the local record and source stable if an observer activates another day.
	OnSubmittedNative.Broadcast(SubmittedDayDefinition, Record);
	OnDailyWritingSubmitted.Broadcast(Record);
	return true;
}

bool UDailyWritingSubsystem::HasSubmittedDay(const int32 Day) const
{
	return SubmittedRecords.Contains(Day);
}

bool UDailyWritingSubsystem::FindSubmittedRecord(const int32 Day, FSubmittedDailyRecord& OutRecord) const
{
	if (const FSubmittedDailyRecord* Record = SubmittedRecords.Find(Day))
	{
		OutRecord = *Record;
		return true;
	}
	return false;
}

TArray<FSubmittedDailyRecord> UDailyWritingSubsystem::GetSubmittedRecords() const
{
	TArray<FSubmittedDailyRecord> Result;
	SubmittedRecords.GenerateValueArray(Result);
	Result.Sort([](const FSubmittedDailyRecord& A, const FSubmittedDailyRecord& B) { return A.Day < B.Day; });
	return Result;
}

const FDailyWritingSection* UDailyWritingSubsystem::FindSection(const FName SectionID) const
{
	if (!ActiveDayDefinition)
	{
		return nullptr;
	}
	return ActiveDayDefinition->DailyWriting.Sections.FindByPredicate(
		[SectionID](const FDailyWritingSection& Section) { return Section.SectionID == SectionID; });
}

const FDailyWritingOption* UDailyWritingSubsystem::FindOption(
	const FDailyWritingSection& Section, const FName OptionID) const
{
	return Section.Options.FindByPredicate(
		[OptionID](const FDailyWritingOption& Option) { return Option.OptionID == OptionID; });
}

bool UDailyWritingSubsystem::IsOptionVisible(const FDailyWritingOption& Option) const
{
	if (Option.bDefaultOption)
	{
		return true;
	}
	const UClueSubsystem* Clues = ResolveClues();
	TArray<FName> RequiredClueIDs;
	Option.Conditions.GetResolvedRequiredClueIDs(RequiredClueIDs);
	for (const FName ClueID : RequiredClueIDs)
	{
		if (!Clues || !Clues->HasClue(ClueID)) return false;
	}
	for (const FWritingLeadRequirement& Lead : Option.Conditions.RequiredLeads)
	{
		if (!Clues || !Clues->HasLeadForCommission(Lead.CommissionID, Lead.LeadID)) return false;
	}
	const UCommissionSubsystem* Commissions = ResolveCommissions();
	for (const FWritingCommissionOutcomeRequirement& Requirement : Option.Conditions.RequiredCommissionOutcomes)
	{
		if (!Commissions || !Commissions->HasResolvedCommissionOutcome(Requirement.CommissionID, Requirement.OutcomeID))
		{
			return false;
		}
	}
	const UStoryWorldStateSubsystem* WorldState = ResolveWorldState();
	for (const FGameplayTag Tag : Option.Conditions.RequiredStoryTags)
	{
		if (!WorldState || !WorldState->HasTag(Tag)) return false;
	}
	for (const FWritingNamedResultRequirement& Requirement : Option.Conditions.RequiredNamedResults)
	{
		if (!WorldState || WorldState->GetNamedResult(Requirement.Key) != Requirement.Value) return false;
	}
	return true;
}

UClueSubsystem* UDailyWritingSubsystem::ResolveClues() const
{
	if (CluesForTesting) return CluesForTesting;
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UClueSubsystem>() : nullptr;
}

UCommissionSubsystem* UDailyWritingSubsystem::ResolveCommissions() const
{
	if (CommissionsForTesting) return CommissionsForTesting;
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UCommissionSubsystem>() : nullptr;
}

UStoryWorldStateSubsystem* UDailyWritingSubsystem::ResolveWorldState() const
{
	if (WorldStateForTesting) return WorldStateForTesting;
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UStoryWorldStateSubsystem>() : nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
void UDailyWritingSubsystem::SetDependenciesForTesting(UClueSubsystem* InClues,
	UCommissionSubsystem* InCommissions, UStoryWorldStateSubsystem* InWorldState)
{
	CluesForTesting = InClues;
	CommissionsForTesting = InCommissions;
	WorldStateForTesting = InWorldState;
}
#endif
