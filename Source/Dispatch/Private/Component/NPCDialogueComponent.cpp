#include "Component/NPCDialogueComponent.h"

UNPCDialogueComponent::UNPCDialogueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FText UNPCDialogueComponent::GetDialogueLine(ENPCDialogueContext Context) const
{
	for (const FNPCDialogueLine& DialogueLine : DialogueLines)
	{
		if (DialogueLine.Context == Context)
		{
			return DialogueLine.Line;
		}
	}

	return FText::FromString(TEXT("..."));
}

void UNPCDialogueComponent::SetSceneInteractionDialogueTreeID(const FName DialogueTreeID)
{
	SceneInteractionDialogueTreeID = DialogueTreeID;
}

void UNPCDialogueComponent::ClearSceneInteractionDialogueTreeID()
{
	SceneInteractionDialogueTreeID = NAME_None;
}

FName UNPCDialogueComponent::GetInteractionDialogueTreeID() const
{
	if (!SceneInteractionDialogueTreeID.IsNone())
	{
		return SceneInteractionDialogueTreeID;
	}
	if (!StoryDialogueTreeID.IsNone())
	{
		return StoryDialogueTreeID;
	}
	return DailyDialogueTreeID;
}

void UNPCDialogueComponent::SetSceneInteractionSetID(const FName InInteractionSetID)
{
	SceneInteractionSetID = InInteractionSetID;
}

void UNPCDialogueComponent::ClearSceneInteractionSetID()
{
	SceneInteractionSetID = NAME_None;
}

FName UNPCDialogueComponent::GetInteractionSetID() const
{
	if (!SceneInteractionSetID.IsNone())
	{
		return SceneInteractionSetID;
	}
	return DefaultInteractionSetID;
}
