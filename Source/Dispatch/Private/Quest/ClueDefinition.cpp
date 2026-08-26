#include "Quest/ClueDefinition.h"

FClueDefinitionRow UClueDefinition::MakeLegacyRow() const
{
	FClueDefinitionRow Row;
	Row.Title = Title;
	Row.Description = Description;
	Row.SubjectID = SubjectID;
	Row.CategoryID = CategoryID;
	return Row;
}

FName UClueDefinition::GetStoryContentID() const
{
	return ClueID;
}

FText UClueDefinition::GetStoryContentDisplayName() const
{
	return Title;
}

EStoryContentType UClueDefinition::GetStoryContentType() const
{
	return EStoryContentType::Clue;
}

TSoftObjectPtr<UTexture2D> UClueDefinition::GetStoryContentIcon() const
{
	return Icon;
}

bool UClueDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	if (ClueID.IsNone())
	{
		OutErrors.Add(FText::FromString(TEXT("ClueID is required.")));
	}
	if (Title.IsEmpty())
	{
		OutErrors.Add(FText::FromString(TEXT("Clue title is required.")));
	}
	return OutErrors.IsEmpty();
}
