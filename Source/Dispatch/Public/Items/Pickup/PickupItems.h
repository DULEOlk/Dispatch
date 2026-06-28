// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Items/Item.h"
#include "PickupItems.generated.h"

class APlayerCharacter;
class UPrimitiveComponent;
struct FHitResult;

/**
 * 
 */
UCLASS()
class DISPATCH_API APickupItems : public AItem
{
	GENERATED_BODY()

public:
	APickupItems();

	virtual FText GetInteractText_Implementation() const override;
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION()
	void OnPickupInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnPickupInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	TSet<TWeakObjectPtr<APlayerCharacter>> PickupInteractorsInRange;
};
