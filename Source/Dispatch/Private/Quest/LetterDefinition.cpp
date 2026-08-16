#include "Quest/LetterDefinition.h"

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
			return Candidate.bIsClue && Candidate.ClueID == ClueID;
		});

	if (!Segment)
	{
		return false;
	}

	OutSegment = *Segment;
	return true;
}
