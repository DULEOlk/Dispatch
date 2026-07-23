#include "Quest/LetterDefinition.h"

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
