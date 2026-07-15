#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "CageDoorActor.generated.h"

class APlayerCharacter;
class UBoxComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
class UPrimitiveComponent;
struct FHitResult;

UCLASS(Blueprintable)
class DISPATCH_API ACageDoorActor : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	ACageDoorActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Cage Door|Interaction")
	virtual void Interact(AActor* Interactor) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cage Door")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cage Door")
	TObjectPtr<USceneComponent> DoorPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cage Door")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cage Door|Interaction")
	TObjectPtr<UBoxComponent> InteractionBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cage Door|Movement")
	float OpenAngle = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cage Door|Movement", meta = (ClampMin = "0.0"))
	float OpenDuration = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cage Door|Audio")
	TObjectPtr<USoundBase> OpenSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cage Door|Audio")
	TObjectPtr<USoundBase> CloseSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cage Door")
	bool bStartsOpen = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Cage Door")
	bool bIsOpen = false;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

private:
	void SetDoorYaw(float Yaw);
	void FinishMovement();

	FRotator ClosedRelativeRotation = FRotator::ZeroRotator;
	float MovementStartYaw = 0.0f;
	float MovementTargetYaw = 0.0f;
	float MovementElapsed = 0.0f;
	bool bIsMoving = false;
};
