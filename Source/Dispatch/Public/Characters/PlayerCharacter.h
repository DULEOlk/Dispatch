#pragma once

#include "CoreMinimal.h"
#include "Characters/BaseCharacter.h"
#include "Interface/InteractInterface.h"
#include "PlayerCharacter.generated.h"

class UCameraComponent;
class USceneComponent;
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
	USceneComponent* CameraRoot;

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

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	UInputAction* JumpAction;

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

	UPROPERTY(EditDefaultsOnly, Category = "View|Airborne")
	float AirborneMaxPitchDown = -25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float MaxYawOffset = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View|Airborne", meta = (ClampMin = "0.0"))
	float AirborneMaxYawOffset = 15.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View")
	float MouseSensitivity = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View", meta = (ClampMin = "0.0"))
	float BodyYawFollowSpeed = 540.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View|Airborne", meta = (ClampMin = "0.0"))
	float AirborneBodyYawFollowSpeed = 1600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "View|Teleport", meta = (ClampMin = "0.0"))
	float TeleportViewBlendDuration = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Interaction")
	float InteractionTraceDistance = 300.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Interaction")
	TScriptInterface<IInteractInterface> CurrentInteractable;

	bool bHasMoveInput = false;
	bool bIsRunning = false;
	bool bCurrentInteractableFromOverlap = false;
	bool bTeleportViewBlendActive = false;
	float TeleportViewBlendElapsed = 0.0f;
	FRotator TeleportViewBlendStartRotation = FRotator::ZeroRotator;
	FRotator TeleportViewBlendTargetRotation = FRotator::ZeroRotator;

	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void CacheWalkSpeed();
	bool ShouldUseAirborneViewLimits() const;
	float GetCurrentMaxPitchDown() const;
	float GetCurrentMaxYawOffset() const;
	float GetCurrentBodyYawFollowSpeed() const;
	void SmoothBodyToViewYaw(float DeltaTime);
	void ApplyViewRotation();
	void SetViewRotationFromWorldRotation(const FRotator& WorldRotation);
	void UpdateTeleportViewBlend(float DeltaTime);
	void TraceForInteractable();
	void SetCurrentInteractableFromTrace(TScriptInterface<IInteractInterface> NewInteractable);
	void ShowInteractPrompt() const;
	void TryInteract();

public:
	void Look(const FInputActionValue& Value);
	bool ClampViewToCurrentLimits();

	virtual void Tick(float DeltaTime) override;

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	void HideFirstPersonBodyParts();

	UFUNCTION(BlueprintCallable, Category = "View|Teleport")
	void BeginTeleportViewBlend(const FRotator& TargetViewRotation);

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetCurrentInteractable(TScriptInterface<IInteractInterface> NewInteractable);

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void ClearCurrentInteractable(UObject* InteractableObject);

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	AActor* GetCurrentInteractableActor() const;

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StartRun();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopRun();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StartJump();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopJump();
};