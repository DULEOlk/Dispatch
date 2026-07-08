#include "Component/NPCCommissionComponent.h"

UNPCCommissionComponent::UNPCCommissionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UNPCCommissionComponent::CanAcceptCommission(FName CommissionID) const
{
	return IsAvailable();
}

bool UNPCCommissionComponent::AssignCommission(FName CommissionID)
{
	if (!CanAcceptCommission(CommissionID))
	{
		return false;
	}

	CurrentCommissionID = CommissionID;
	CommissionState = ENPCCommissionState::OnCommission;
	return true;
}

void UNPCCommissionComponent::ClearCommission()
{
	CurrentCommissionID = NAME_None;
	CommissionState = ENPCCommissionState::Available;
}

ENPCCommissionState UNPCCommissionComponent::GetCommissionState() const
{
	return CommissionState;
}

void UNPCCommissionComponent::SetCommissionState(ENPCCommissionState NewState)
{
	CommissionState = NewState;
}

bool UNPCCommissionComponent::IsAvailable() const
{
	return CommissionState == ENPCCommissionState::Available;
}
