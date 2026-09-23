#include "Quest/LetterDefinition.h"

#include "Quest/ClueDefinition.h"

FName FLetterContentSegment::GetResolvedClueID() const
{
	if (!Clue.IsNull())
	{
		if (const UClueDefinition* Definition = Clue.LoadSynchronous())
		{
			return Definition->ClueID;
		}
		return NAME_None;
	}
	return ClueID;
}

FName ULetterDefinition::GetStoryContentID() const
{
	return LetterID;
}

FText ULetterDefinition::GetStoryContentDisplayName() const
{
	return Title;
}

EStoryContentType ULetterDefinition::GetStoryContentType() const
{
	return EStoryContentType::Letter;
}

TSoftObjectPtr<UTexture2D> ULetterDefinition::GetStoryContentIcon() const
{
	return InventoryIcon;
}

void ULetterDefinition::GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
{
	OutReferences.Reset();
	for (const FLetterContentSegment& Segment : ContentSegments)
	{
		if (Segment.bIsClue && !Segment.Clue.IsNull())
		{
			OutReferences.AddUnique(TSoftObjectPtr<UObject>(Segment.Clue.ToSoftObjectPath()));
		}
	}
}

void ULetterDefinition::GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const
{
	OutReferences.Reset();
	for (int32 Index = 0; Index < ContentSegments.Num(); ++Index)
	{
		const FLetterContentSegment& Segment = ContentSegments[Index];
		if (Segment.bIsClue && !Segment.Clue.IsNull())
		{
			OutReferences.Add({FString::Printf(TEXT("ContentSegments[%d].Clue"), Index),
				TSoftObjectPtr<UObject>(Segment.Clue.ToSoftObjectPath())});
		}
	}
}

bool ULetterDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	if (IsDefinitionValid())
	{
		return true;
	}

	OutErrors.Add(FText::FromString(TEXT("LetterID and Title are required.")));
	return false;
}

bool ULetterDefinition::IsDefinitionValid() const
{
	return !LetterID.IsNone() && !Title.IsEmpty();
}

FDispatchItemInfo ULetterDefinition::MakeInventoryItemInfo() const
{
	FDispatchItemInfo Item;
	Item.ItemID = LetterID;
	Item.ItemName = Title;
	Item.Description = InventorySummary;
	Item.Icon = InventoryIcon;
	Item.Count = 1;
	Item.MaxStack = 1;
	Item.LetterDefinition = const_cast<ULetterDefinition*>(this);
	return Item;
}

bool ULetterDefinition::FindClueSegment(const FName ClueID, FLetterContentSegment& OutSegment) const
{
	if (ClueID.IsNone())
	{
		return false;
	}

	const FLetterContentSegment* Segment = ContentSegments.FindByPredicate(
		[ClueID](const FLetterContentSegment& Candidate)
		{
			return Candidate.bIsClue && Candidate.GetResolvedClueID() == ClueID;
		});

	if (!Segment)
	{
		return false;
	}

	OutSegment = *Segment;
	return true;
}
