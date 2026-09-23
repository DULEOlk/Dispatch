#include "Quest/InferenceDefinition.h"

#include "Quest/ClueDefinition.h"

bool UInferenceDefinition::MatchesClues(const FName FirstClueID, const FName SecondClueID) const
{
	if (FirstClueID.IsNone() || SecondClueID.IsNone() || FirstClueID == SecondClueID || RequiredClues.Num() != 2)
	{
		return false;
	}

	const UClueDefinition* FirstRequiredClue = RequiredClues[0].LoadSynchronous();
	const UClueDefinition* SecondRequiredClue = RequiredClues[1].LoadSynchronous();
	if (!FirstRequiredClue || !SecondRequiredClue
		|| FirstRequiredClue->ClueID.IsNone() || SecondRequiredClue->ClueID.IsNone()
		|| FirstRequiredClue->ClueID == SecondRequiredClue->ClueID)
	{
		return false;
	}

	return (FirstRequiredClue->ClueID == FirstClueID && SecondRequiredClue->ClueID == SecondClueID)
		|| (FirstRequiredClue->ClueID == SecondClueID && SecondRequiredClue->ClueID == FirstClueID);
}

FStoryFactRecord UInferenceDefinition::MakeProducedFactRecord(const int32 DayNumber) const
{
	FStoryFactRecord Fact;
	Fact.Key.Type = EStoryFactType::LeadUnlocked;
	Fact.Key.SourceAsset = const_cast<UInferenceDefinition*>(this);
	Fact.Key.SubID = InferenceID;
	Fact.Value = FStoryFactValue::MakeBool(true);
	Fact.DayNumber = DayNumber;
	return Fact;
}

FName UInferenceDefinition::GetStoryContentID() const
{
	return InferenceID;
}

FText UInferenceDefinition::GetStoryContentDisplayName() const
{
	return Title;
}

EStoryContentType UInferenceDefinition::GetStoryContentType() const
{
	return EStoryContentType::Inference;
}

void UInferenceDefinition::GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
{
	OutReferences.Reset();
	for (const TSoftObjectPtr<UClueDefinition>& RequiredClue : RequiredClues)
	{
		OutReferences.Add(TSoftObjectPtr<UObject>(RequiredClue.ToSoftObjectPath()));
	}
}

void UInferenceDefinition::GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const
{
	OutReferences.Reset();
	for (int32 Index = 0; Index < RequiredClues.Num(); ++Index)
	{
		OutReferences.Add({FString::Printf(TEXT("RequiredClues[%d]"), Index),
			TSoftObjectPtr<UObject>(RequiredClues[Index].ToSoftObjectPath())});
	}
}

bool UInferenceDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	if (InferenceID.IsNone())
	{
		OutErrors.Add(FText::FromString(TEXT("InferenceID is required.")));
	}
	if (Title.IsEmpty())
	{
		OutErrors.Add(FText::FromString(TEXT("Inference title is required.")));
	}
	if (RequiredClues.Num() != 2)
	{
		OutErrors.Add(FText::FromString(TEXT("A notebook inference requires exactly two clues.")));
		return false;
	}

	TSet<FName> RequiredClueIDs;
	for (int32 Index = 0; Index < RequiredClues.Num(); ++Index)
	{
		const TSoftObjectPtr<UClueDefinition>& RequiredClue = RequiredClues[Index];
		if (RequiredClue.IsNull())
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Required clue at index %d is null."), Index)));
			continue;
		}

		const UClueDefinition* Clue = RequiredClue.LoadSynchronous();
		if (!Clue)
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Required clue at index %d could not be loaded."), Index)));
			continue;
		}
		if (Clue->ClueID.IsNone())
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Required clue at index %d has an empty ClueID."), Index)));
			continue;
		}
		if (RequiredClueIDs.Contains(Clue->ClueID))
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Required clue ID '%s' is duplicated."), *Clue->ClueID.ToString())));
			continue;
		}
		RequiredClueIDs.Add(Clue->ClueID);
	}
	return OutErrors.IsEmpty();
}
