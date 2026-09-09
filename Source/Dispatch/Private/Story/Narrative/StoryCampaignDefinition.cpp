#include "Story/Narrative/StoryCampaignDefinition.h"

#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Narrative/NarrativeDataContract.h"
#include "Story/Rules/StoryRuleTypes.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
FString CampaignDescription(const UStoryCampaignDefinition& Campaign)
{
	return FString::Printf(
		TEXT("Campaign '%s' (%s)"),
		Campaign.CampaignID.IsNone() ? TEXT("<none>") : *Campaign.CampaignID.ToString(),
		*Campaign.GetPathName());
}
}

UStoryEpisodeDefinition* UStoryCampaignDefinition::FindEpisode(const FName EpisodeID) const
{
	if (EpisodeID.IsNone())
	{
		return nullptr;
	}

	for (UStoryEpisodeDefinition* Episode : Episodes)
	{
		if (Episode != nullptr && Episode->EpisodeID == EpisodeID)
		{
			return Episode;
		}
	}
	return nullptr;
}

UStoryEpisodeDefinition* UStoryCampaignDefinition::FindEpisodeForDay(const int32 DayNumber) const
{
	if (DayNumber == 0)
	{
		return nullptr;
	}

	for (UStoryEpisodeDefinition* Episode : Episodes)
	{
		if (Episode != nullptr && Episode->DayNumber == DayNumber)
		{
			return Episode;
		}
	}
	return nullptr;
}

bool UStoryCampaignDefinition::ValidateDefinition(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	const FString AssetDescription = CampaignDescription(*this);
	const auto AddError = [&OutErrors, &AssetDescription](const FString& Message)
	{
		OutErrors.Add(FText::FromString(FString::Printf(TEXT("%s: %s"), *AssetDescription, *Message)));
	};

	if (MaxDays < 1) AddError(TEXT("MaxDays must be at least 1."));
	if (ContentCatalog != nullptr)
	{
		for (const TSoftObjectPtr<UDayDefinition>& DayReference : ContentCatalog->Days)
		{
			if (const UDayDefinition* Day = DayReference.LoadSynchronous())
				if (Day->DayNumber < 1 || Day->DayNumber > MaxDays)
					AddError(FString::Printf(TEXT("Day '%s' DayNumber %d is outside 1..%d."), *Day->GetPathName(), Day->DayNumber, MaxDays));
		}
		TArray<FText> CatalogErrors;
		if (!ContentCatalog->ValidateDefinition(CatalogErrors))
		{
			for (const FText& CatalogError : CatalogErrors)
			{
				AddError(FString::Printf(TEXT("ContentCatalog is invalid: %s"), *CatalogError.ToString()));
			}
		}
	}

	if (StartingEpisode == nullptr)
	{
		AddError(TEXT("StartingEpisode is empty."));
	}
	else
	{
		if (!Episodes.Contains(StartingEpisode))
		{
			AddError(FString::Printf(
				TEXT("StartingEpisode '%s' is not present in Episodes."),
				*StartingEpisode->EpisodeID.ToString()));
		}
		if (StartingEpisode->ResolveEntryNodeID(StartingEntryID).IsNone())
		{
			AddError(FString::Printf(
				TEXT("Starting entry '%s' does not exist on starting episode '%s'."),
				StartingEntryID.IsNone() ? TEXT("<default>") : *StartingEntryID.ToString(),
				*StartingEpisode->EpisodeID.ToString()));
		}
	}

	TMap<FName, int32> EpisodeIndices;
	TMap<int32, int32> DayIndices;
	for (int32 EpisodeIndex = 0; EpisodeIndex < Episodes.Num(); ++EpisodeIndex)
	{
		UStoryEpisodeDefinition* Episode = Episodes[EpisodeIndex];
		if (Episode == nullptr)
		{
			AddError(FString::Printf(TEXT("Episode at index %d is a null reference."), EpisodeIndex));
			continue;
		}

		if (const int32* ExistingIndex = EpisodeIndices.Find(Episode->EpisodeID))
		{
			AddError(FString::Printf(
				TEXT("Episode '%s' duplicates the EpisodeID at index %d (duplicate index %d)."),
				*Episode->EpisodeID.ToString(), *ExistingIndex, EpisodeIndex));
		}
		else
		{
			EpisodeIndices.Add(Episode->EpisodeID, EpisodeIndex);
		}

		if (Episode->DayNumber != 0)
		{
			if (const int32* ExistingIndex = DayIndices.Find(Episode->DayNumber))
			{
				AddError(FString::Printf(
					TEXT("DayNumber %d duplicates the day at index %d (duplicate index %d)."),
					Episode->DayNumber, *ExistingIndex, EpisodeIndex));
			}
			else
			{
				DayIndices.Add(Episode->DayNumber, EpisodeIndex);
			}
		}

		TArray<FText> EpisodeErrors;
		for (const FNarrativeTriggerDefinition& Trigger : Episode->Triggers)
			if (Trigger.DayNumber > MaxDays)
				AddError(FString::Printf(TEXT("Episode '%s' Trigger '%s' day exceeds MaxDays."), *Episode->EpisodeID.ToString(), *Trigger.RuleID.ToString()));
		if (Episode->DayNumber > MaxDays)
			AddError(FString::Printf(TEXT("Episode '%s' DayNumber %d exceeds MaxDays %d."), *Episode->EpisodeID.ToString(), Episode->DayNumber, MaxDays));
		FNarrativeDataContract::ValidateReferences(*this, *Episode, OutErrors);
		if (!Episode->ValidateDefinition(EpisodeErrors))
		{
			for (const FText& EpisodeError : EpisodeErrors)
			{
				AddError(FString::Printf(TEXT("Episode at index %d is invalid: %s"), EpisodeIndex, *EpisodeError.ToString()));
			}
		}

		for (const FNarrativeEpisodeExitDefinition& Exit : Episode->Exits)
		{
			if (Exit.NextEpisode != nullptr && !Episodes.Contains(Exit.NextEpisode))
			{
				AddError(FString::Printf(
					TEXT("Episode '%s' exit '%s' targets episode '%s' outside this campaign."),
					*Episode->EpisodeID.ToString(),
					*Exit.ExitID.ToString(),
					*Exit.NextEpisode->EpisodeID.ToString()));
			}
		}
	}

	return OutErrors.IsEmpty();
}

#if WITH_EDITOR
EDataValidationResult UStoryCampaignDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	TArray<FText> Errors;
	if (!ValidateDefinition(Errors))
	{
		for (const FText& Error : Errors)
		{
			Context.AddError(Error);
		}
		return EDataValidationResult::Invalid;
	}
	return ParentResult == EDataValidationResult::Invalid
		? EDataValidationResult::Invalid
		: EDataValidationResult::Valid;
}
#endif
