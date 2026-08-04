#include "Widget/DialogueOptionViewModel.h"

#include "NPC/NPCInteractionTypes.h"
#include "Quest/DispatchDialogueTypes.h"

void UDialogueOptionViewModel::SetFromInteractionOption(const FNPCInteractionOption& Option)
{
	OptionID = Option.OptionID;
	OptionText = Option.OptionText;
	ActionType = Option.ActionType;
	bIsDialogueChoice = false;
}

void UDialogueOptionViewModel::SetFromDialogueChoice(const FDialogueChoiceOption& Choice)
{
	OptionID = Choice.ChoiceID;
	OptionText = Choice.ChoiceText;
	ActionType = ENPCInteractionActionType::StartDialogue;
	bIsDialogueChoice = true;
}
