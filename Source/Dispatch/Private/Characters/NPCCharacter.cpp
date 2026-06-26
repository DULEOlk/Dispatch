#include "Characters/NPCCharacter.h"

ANPCCharacter::ANPCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	NPCID = NAME_None;
	bCanInteract = true;
	DialogueText = FText::GetEmpty();
}

void ANPCCharacter::BeginPlay()
{
	Super::BeginPlay();
}

void ANPCCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

FText ANPCCharacter::GetDialogueText() const
{
	return DialogueText;
}

bool ANPCCharacter::CanInteract() const
{
	return bCanInteract;
}
