#pragma once

#include "CoreMinimal.h"
#include "Characters/BaseCharacter.h"
#include "Commission/CommissionTypes.h"
#include "Interface/InteractInterface.h"
#include "Items/Item.h"
#include "PlayerCharacter.generated.h"

class ANoticeBoard;
class AWritingDesk;
class UCameraComponent;
class USceneComponent;
class UUserWidget;
class UPlayerHUDWidget;
class UInputAction;
class UInputMappingContext;
class ULetterDefinition;
struct FInputActionValue;

UCLASS()
class DISPATCH_API APlayerCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	APlayerCharacter();

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	TArray<FDispatchItemInfo> InventoryItems;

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
	UInputAction* EscapeAction;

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Interaction")
	float InteractionTraceRadius = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inspection", meta = (ClampMin = "0.0"))
	float InspectViewBlendDuration = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inspection")
	TSubclassOf<UUserWidget> BoardInspectWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Writing")
	TSubclassOf<UUserWidget> WritingWidgetClass;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Inspection")
	bool bIsInspecting = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Writing")
	bool bIsWriting = false;

	UPROPERTY(Transient, BlueprintReadWrite, Category = "Input")
	bool bBlockPlayerInput = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Input|NPC Dialogue")
	bool bIsInNPCDialogue = false;

	UPROPERTY(Transient)
	TObjectPtr<ANoticeBoard> CurrentInspectBoard;

	UPROPERTY(Transient)
	TObjectPtr<AWritingDesk> CurrentWritingDesk;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> BoardInspectWidget;

	UPROPERTY(Transient, BlueprintReadWrite, Category = "Inspection")
	UUserWidget* CurrentQuestDetailUI = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<AActor> CurrentInteractActor;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Interaction")
	TScriptInterface<IInteractInterface> CurrentInteractable;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> OverlapInteractCandidates;

	bool bHasMoveInput = false;
	bool bIsRunning = false;
	bool bCurrentInteractableFromOverlap = false;
	bool bClickEventsEnabledBeforeInspect = false;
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
	void SetCurrentInteractActor(AActor* NewInteractActor, bool bFromOverlap);
	AActor* ChooseOverlapInteractCandidate();
	void RemoveInvalidOverlapInteractCandidates();
	void UpdateInteractPrompt() const;
	UPlayerHUDWidget* FindPlayerHUD() const;
	void TryInteract();
	void HandleEscape();

public:
	void Look(const FInputActionValue& Value);
	bool ClampViewToCurrentLimits();

	virtual void Tick(float DeltaTime) override;

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	void HideFirstPersonBodyParts();

	UFUNCTION(BlueprintCallable, Category = "View|Teleport")
	void BeginTeleportViewBlend(const FRotator& TargetViewRotation);

	UFUNCTION(BlueprintCallable, Category = "Inspection")
	void EnterInspectMode(ANoticeBoard* Board);

	UFUNCTION(BlueprintCallable, Category = "Inspection")
	void ExitInspectMode();

	UFUNCTION(BlueprintCallable, Category = "Writing")
	void EnterWritingMode(AWritingDesk* Desk);
	bool TryEnterWritingMode(AWritingDesk* Desk);
	AWritingDesk* GetCurrentWritingDesk() const { return CurrentWritingDesk; }
	UUserWidget* GetActiveWritingWidget() const { return ActiveWritingWidget; }
	DECLARE_MULTICAST_DELEGATE(FWritingExited);
	FWritingExited OnWritingExitedNative;
	UPROPERTY(Transient) TObjectPtr<UUserWidget> ActiveWritingWidget;

	UFUNCTION(BlueprintCallable, Category = "Writing")
	void ExitWritingMode();

	UFUNCTION(BlueprintCallable, Category = "Inspection")
	void SetCurrentQuestDetailUI(UUserWidget* InWidget);

	UFUNCTION(BlueprintCallable, Category = "Inspection")
	void ClearCurrentQuestDetailUI();

	UFUNCTION(BlueprintCallable, Category = "Inspection")
	bool IsInspecting() const { return bIsInspecting; }

	UFUNCTION(BlueprintPure, Category = "Writing")
	bool IsWriting() const { return bIsWriting; }

	UFUNCTION(BlueprintCallable, Category = "Input")
	void SetBlockPlayerInput(bool bBlock);

	UFUNCTION(BlueprintPure, Category = "Input")
	bool IsPlayerInputBlocked() const { return bBlockPlayerInput; }

	UFUNCTION(BlueprintCallable, Category = "Input|NPC Dialogue")
	void EnterNPCDialogueMode(UUserWidget* FocusWidget);

	UFUNCTION(BlueprintCallable, Category = "Input|NPC Dialogue")
	void ExitNPCDialogueMode();

	UFUNCTION(BlueprintCallable, Category = "Input|NPC Dialogue")
	bool IsInNPCDialogueMode() const;

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetCurrentInteractable(TScriptInterface<IInteractInterface> NewInteractable);

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void ClearCurrentInteractable(UObject* InteractableObject);

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	AActor* GetCurrentInteractableActor() const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void AddItem(const FDispatchItemInfo& NewItem);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
	TArray<FDispatchItemInfo> GetInventoryItems() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
	int32 GetItemCount(FName ItemID) const;

	UFUNCTION(BlueprintCallable, Category = "Inventory|Letter")
	bool CollectLetter(const ULetterDefinition* Letter);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory|Letter")
	ULetterDefinition* FindCollectedLetter(FName LetterID) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
	int32 GetConsumableItemCount(FName ItemID) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inventory")
	bool CanApplyItemTransaction(
		const TArray<FCommissionItemAmount>& RemovedItems,
		const TArray<FCommissionItemAmount>& GrantedItems) const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool ApplyItemTransaction(
		const TArray<FCommissionItemAmount>& RemovedItems,
		const TArray<FCommissionItemAmount>& GrantedItems);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StartRun();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopRun();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StartJump();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopJump();
};
