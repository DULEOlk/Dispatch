#include "Component/NPCRoutineComponent.h"

#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

UNPCRoutineComponent::UNPCRoutineComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UNPCRoutineComponent::BeginDestroy()
{
	if (RoutineMoveController.IsValid() && RoutineMoveFinishedHandle.IsValid())
	{
		if (UPathFollowingComponent* PathFollowing = RoutineMoveController->GetPathFollowingComponent())
		{
			PathFollowing->OnRequestFinished.Remove(RoutineMoveFinishedHandle);
		}
	}
	RoutineMoveFinishedHandle.Reset();
	RoutineMoveController.Reset();
	Super::BeginDestroy();
}

ENPCRoutineState UNPCRoutineComponent::GetRoutineState() const
{
	return RoutineState;
}

void UNPCRoutineComponent::SetRoutineState(ENPCRoutineState NewState)
{
	if (RoutineState == NewState)
	{
		return;
	}

	const ENPCRoutineState PreviousState = RoutineState;
	if (PreviousState == ENPCRoutineState::Wandering && NewState != ENPCRoutineState::Wandering)
	{
		StopRoutineMovement();
	}
	RoutineState = NewState;
	SetComponentTickEnabled(RoutineState == ENPCRoutineState::Wandering && !bRoutinePaused);
	OnRoutineStateChanged.Broadcast(PreviousState, NewState);
	OnRoutineStateChangedNative.Broadcast(PreviousState, NewState);
}

void UNPCRoutineComponent::ConfigureRoutineArea(const FVector Center, const float Radius)
{
	RoutineCenter = Center;
	RoutineRadius = FMath::Max(0.0f, Radius);
}

void UNPCRoutineComponent::SetRoutinePaused(const bool bPaused)
{
	if (bRoutinePaused == bPaused)
	{
		return;
	}
	bRoutinePaused = bPaused;
	if (bRoutinePaused)
	{
		StopRoutineMovement();
	}
	SetComponentTickEnabled(RoutineState == ENPCRoutineState::Wandering && !bRoutinePaused);
}

void UNPCRoutineComponent::StartWandering()
{
	SetRoutineState(ENPCRoutineState::Wandering);
	WanderCooldownRemaining = 0.0f;
	SetComponentTickEnabled(!bRoutinePaused);
}

void UNPCRoutineComponent::StopRoutineMovement()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (AAIController* AIController = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr)
	{
		bSuppressRoutineMoveResult = true;
		AIController->StopMovement();
		bSuppressRoutineMoveResult = false;
	}
	bRoutineMoveInProgress = false;
	RoutineMoveRequestID = 0;
}

void UNPCRoutineComponent::NotifyMoveStarted()
{
	OnNPCMoveStarted.Broadcast();
	OnNPCMoveStartedNative.Broadcast();
}

void UNPCRoutineComponent::NotifyMoveCompleted()
{
	OnNPCMoveCompleted.Broadcast();
	OnNPCMoveCompletedNative.Broadcast();
}

void UNPCRoutineComponent::NotifyMoveFailed()
{
	OnNPCMoveFailed.Broadcast();
	OnNPCMoveFailedNative.Broadcast();
}

void UNPCRoutineComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bRoutinePaused || RoutineState != ENPCRoutineState::Wandering || RoutineRadius <= 0.0f)
	{
		return;
	}

	WanderCooldownRemaining -= DeltaTime;
	if (WanderCooldownRemaining > 0.0f)
	{
		return;
	}

	APawn* Pawn = Cast<APawn>(GetOwner());
	AAIController* AIController = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!AIController)
	{
		NotifyMoveFailed();
		WanderCooldownRemaining = 1.0f;
		return;
	}

	if (bRoutineMoveInProgress)
	{
		return;
	}

	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Destination;
	if (!Navigation || !Navigation->GetRandomReachablePointInRadius(RoutineCenter, RoutineRadius, Destination))
	{
		WanderCooldownRemaining = 1.0f;
		NotifyMoveFailed();
		return;
	}

	EnsureRoutineMoveBinding(AIController);
	const EPathFollowingRequestResult::Type Result = AIController->MoveToLocation(Destination.Location);
	if (Result == EPathFollowingRequestResult::Failed)
	{
		WanderCooldownRemaining = 1.0f;
		NotifyMoveFailed();
		return;
	}
	bRoutineMoveInProgress = Result == EPathFollowingRequestResult::RequestSuccessful;
	RoutineMoveController = AIController;
	RoutineMoveRequestID = bRoutineMoveInProgress ? AIController->GetCurrentMoveRequestID().GetID() : 0;
	NotifyMoveStarted();
	if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
	{
		WanderCooldownRemaining = 1.0f;
		NotifyMoveCompleted();
	}
}

void UNPCRoutineComponent::EnsureRoutineMoveBinding(AAIController* Controller)
{
	if (RoutineMoveController.Get() == Controller && RoutineMoveFinishedHandle.IsValid())
	{
		return;
	}
	if (RoutineMoveController.IsValid() && RoutineMoveFinishedHandle.IsValid())
	{
		if (UPathFollowingComponent* PreviousPathFollowing = RoutineMoveController->GetPathFollowingComponent())
		{
			PreviousPathFollowing->OnRequestFinished.Remove(RoutineMoveFinishedHandle);
		}
	}
	RoutineMoveFinishedHandle.Reset();
	RoutineMoveController = Controller;
	if (Controller)
	{
		if (UPathFollowingComponent* PathFollowing = Controller->GetPathFollowingComponent())
		{
			RoutineMoveFinishedHandle = PathFollowing->OnRequestFinished.AddUObject(
				this,
				&UNPCRoutineComponent::HandleRoutineMoveFinished);
		}
	}
}

void UNPCRoutineComponent::HandleRoutineMoveFinished(
	const FAIRequestID RequestID,
	const FPathFollowingResult& Result)
{
	if (!bRoutineMoveInProgress || RoutineMoveRequestID != RequestID.GetID())
	{
		return;
	}
	bRoutineMoveInProgress = false;
	RoutineMoveRequestID = 0;
	WanderCooldownRemaining = 1.0f;
	if (bSuppressRoutineMoveResult)
	{
		return;
	}
	if (Result.IsSuccess())
	{
		NotifyMoveCompleted();
	}
	else
	{
		NotifyMoveFailed();
	}
}
