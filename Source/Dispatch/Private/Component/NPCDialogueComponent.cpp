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
