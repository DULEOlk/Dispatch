#pragma once

#include "CoreMinimal.h"
#include "Characters/BaseCharacter.h"
#include "PlayerCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UCLASS()
class DISPATCH_API APlayerCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	APlayerCharacter();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* FirstPersonCamera;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputMappingContext* PlayerMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* RunAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float RunSpeed = 600.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Movement")
	float WalkSpeed = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float ViewPitch = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float ViewYawOffset = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float MaxPitchUp = 70.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float MaxPitchDown = -70.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float MaxYawOffset = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float MouseSensitivity = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Interaction")
	float InteractionTraceDistance = 300.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Interaction")
	AActor* CurrentInteractableActor;

	bool bHasMoveInput = false;
	bool bIsRunning = false;

	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void CacheWalkSpeed();
	void SyncBodyToViewYaw();
	void ApplyViewRotation();
	void TraceForInteractable();
	void SetCurrentInteractable(AActor* NewInteractableActor);
	void ShowInteractPrompt() const;
	void TryInteract();

public:
	virtual void Tick(float DeltaTime) override;

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	AActor* GetCurrentInteractableActor() const;

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StartRun();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopRun();
};
