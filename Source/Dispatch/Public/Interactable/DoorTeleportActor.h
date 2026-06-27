#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "DoorTeleportActor.generated.h"

class UBoxComponent;
class USceneComponent;

UCLASS()
class DISPATCH_API ADoorTeleportActor : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	ADoorTeleportActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	USceneComponent* Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	UBoxComponent* InteractionBox;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Teleport")
	bool bUseLevelTravel = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Teleport")
	FName TargetLevelName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Teleport")
	AActor* TargetActor = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Teleport")
	FVector TargetLocation = FVector::ZeroVector;

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	virtual void Interact(AActor* Interactor) override;

protected:
	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};