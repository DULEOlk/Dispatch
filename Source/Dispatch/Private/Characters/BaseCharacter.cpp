#include "Characters/BaseCharacter.h"

ABaseCharacter::ABaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	CharacterID = NAME_None;
	DisplayName = FText::GetEmpty();
}

void ABaseCharacter::BeginPlay()
{
	Super::BeginPlay();
}

void ABaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

FText ABaseCharacter::GetDisplayName() const
{
	return DisplayName;
}

FName ABaseCharacter::GetCharacterID() const
{
	return CharacterID;
}
