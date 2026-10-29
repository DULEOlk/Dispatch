#include "NPC/NPCDefinition.h"

FNPCInfo UNPCDefinition::MakeInitialInfo() const
{
	FNPCInfo Info;
	Info.NPCID = NPCID;
	Info.DisplayName = DisplayName;
	Info.Description = Description;
	Info.BodyState = InitialBodyState;
	Info.CurrentState = InitialCurrentState;
	Info.MoodState = InitialMoodState;
	Info.TrustLevel = InitialTrustLevel;
	return Info;
}

FName UNPCDefinition::GetStoryContentID() const
{
	return NPCID;
}

FText UNPCDefinition::GetStoryContentDisplayName() const
{
	return DisplayName;
}

EStoryContentType UNPCDefinition::GetStoryContentType() const
{
	return EStoryContentType::NPC;
}

TSoftObjectPtr<UTexture2D> UNPCDefinition::GetStoryContentIcon() const
{
	return Portrait;
}

bool UNPCDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	if (NPCID.IsNone())
	{
		OutErrors.Add(FText::FromString(TEXT("NPCID is required.")));
	}
	if (DisplayName.IsEmpty())
	{
		OutErrors.Add(FText::FromString(TEXT("NPC display name is required.")));
	}
	return OutErrors.IsEmpty();
}
