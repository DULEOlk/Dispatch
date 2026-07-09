// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "ABedInteractable.generated.h"

class APlayerCharacter;
class UBoxComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
struct FHitResult;

UCLASS(Blueprintable)
class DISPATCH_API ABedInteractable : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	ABedInteractable();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bed")
	TObjectPtr<UStaticMeshComponent> BedMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bed|Interaction")
	TObjectPtr<UBoxComponent> InteractionBox;

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Bed|Interaction")
	virtual void Interact(AActor* Interactor) override;

protected:
	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APlayerCharacter>> InteractorsInRange;

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const;
};
