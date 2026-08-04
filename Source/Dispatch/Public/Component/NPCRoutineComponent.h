#pragma once

#include "AITypes.h"
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NPCRoutineComponent.generated.h"

class AAIController;

UENUM(BlueprintType)
enum class ENPCRoutineState : uint8
{
	Idle,
	Sitting,
	Wandering,
	Working,
	Talking,
	GoingToPoint,
	OnCommission
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCRoutineStateChanged, ENPCRoutineState, PreviousState, ENPCRoutineState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNPCMoveEvent);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnNPCRoutineStateChangedNative, ENPCRoutineState, ENPCRoutineState);
DECLARE_MULTICAST_DELEGATE(FOnNPCMoveEventNative);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCRoutineComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCRoutineComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void BeginDestroy() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Routine")
	ENPCRoutineState RoutineState = ENPCRoutineState::Idle;

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	ENPCRoutineState GetRoutineState() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	void SetRoutineState(ENPCRoutineState NewState);

	UPROPERTY(BlueprintAssignable, Category = "NPC|Routine")
	FOnNPCRoutineStateChanged OnRoutineStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Routine")
	FOnNPCMoveEvent OnNPCMoveStarted;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Routine")
	FOnNPCMoveEvent OnNPCMoveCompleted;

	UPROPERTY(BlueprintAssignable, Category = "NPC|Routine")
	FOnNPCMoveEvent OnNPCMoveFailed;

	FOnNPCRoutineStateChangedNative OnRoutineStateChangedNative;
	FOnNPCMoveEventNative OnNPCMoveStartedNative;
	FOnNPCMoveEventNative OnNPCMoveCompletedNative;
	FOnNPCMoveEventNative OnNPCMoveFailedNative;

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	void ConfigureRoutineArea(FVector Center, float Radius);

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	void SetRoutinePaused(bool bPaused);

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	void StartWandering();

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	void StopRoutineMovement();

	void NotifyMoveStarted();
	void NotifyMoveCompleted();
	void NotifyMoveFailed();

private:
	void EnsureRoutineMoveBinding(AAIController* Controller);
	void HandleRoutineMoveFinished(FAIRequestID RequestID, const FPathFollowingResult& Result);

	FVector RoutineCenter = FVector::ZeroVector;
	float RoutineRadius = 0.0f;
	float WanderCooldownRemaining = 0.0f;
	bool bRoutinePaused = false;
	bool bRoutineMoveInProgress = false;
	bool bSuppressRoutineMoveResult = false;
	TWeakObjectPtr<AAIController> RoutineMoveController;
	FDelegateHandle RoutineMoveFinishedHandle;
	uint32 RoutineMoveRequestID = 0;
};
