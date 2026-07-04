// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/Pickup/PickupItems.h"

#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"

APickupItems::APickupItems()
{
	if (InteractionBox)
	{
		InteractionBox->OnComponentBeginOverlap.RemoveDynamic(this, &AItem::OnInteractionBoxBeginOverlap);
		InteractionBox->OnComponentEndOverlap.RemoveDynamic(this, &AItem::OnInteractionBoxEndOverlap);
		InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &APickupItems::OnPickupInteractionBoxBeginOverlap);
		InteractionBox->OnComponentEndOverlap.AddDynamic(this, &APickupItems::OnPickupInteractionBoxEndOverlap);
	}
}

FText APickupItems::GetInteractText_Implementation() const
{
	return FText::FromString(TEXT("E \u62FE\u53D6"));
}

void APickupItems::Interact(AActor* Interactor)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor);
	if (!PlayerCharacter || !PickupInteractorsInRange.Contains(PlayerCharacter))
	{
		return;
	}

	PlayerCharacter->ClearCurrentInteractable(this);
	PlayerCharacter->AddItem(GetItemInfo());

	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	Destroy();
}

void APickupItems::OnPickupInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	Super::OnInteractionBoxBeginOverlap(OverlappedComponent, OtherActor, OtherComp, OtherBodyIndex, bFromSweep, SweepResult);
	PickupInteractorsInRange.Add(PlayerCharacter);


}

void APickupItems::OnPickupInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	PickupInteractorsInRange.Remove(PlayerCharacter);

	Super::OnInteractionBoxEndOverlap(OverlappedComponent, OtherActor, OtherComp, OtherBodyIndex);
}

