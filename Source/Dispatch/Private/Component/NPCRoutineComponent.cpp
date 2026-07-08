#include "Component/NPCRoutineComponent.h"

UNPCRoutineComponent::UNPCRoutineComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ENPCRoutineState UNPCRoutineComponent::GetRoutineState() const
{
	return RoutineState;
}

void UNPCRoutineComponent::SetRoutineState(ENPCRoutineState NewState)
{
	RoutineState = NewState;
}
