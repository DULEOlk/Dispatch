#include "Component/NPCCommissionComponent.h"

UNPCCommissionComponent::UNPCCommissionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UNPCCommissionComponent::CanAcceptCommission(const FQuestInfo& QuestInfo) const
{
	return QuestInfo.QuestID != NAME_None && !bHasActiveCommission;
}

bool UNPCCommissionComponent::CanAcceptCommission(FName CommissionID) const
{
	FQuestInfo QuestInfo;
	QuestInfo.QuestID = CommissionID;
	return IsAvailable() && CanAcceptCommission(QuestInfo);
}

bool UNPCCommissionComponent::CanAcceptCommission(const FCommissionInstance& Instance) const
{
	return IsAvailable()
		&& !bHasActiveCommission
		&& Instance.InstanceID.IsValid()
		&& !Instance.CommissionID.IsNone()
		&& !Instance.NPCID.IsNone()
		&& !Instance.ResolvedOutcomeID.IsNone()
		&& Instance.State == ECommissionInstanceState::Active;
}

bool UNPCCommissionComponent::AssignCommission(const FQuestInfo& QuestInfo)
{
	if (!CanAcceptCommission(QuestInfo))
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to assign commission '%s' to NPC owner '%s'."), *QuestInfo.QuestID.ToString(), *GetNameSafe(GetOwner()));
		return false;
	}

	ActiveCommission = QuestInfo;
	bHasActiveCommission = true;
	CurrentCommissionID = QuestInfo.QuestID;
	CommissionState = ENPCCommissionState::OnCommission;

	UE_LOG(LogTemp, Log, TEXT("Assigned commission '%s' to NPC owner '%s'."), *QuestInfo.QuestID.ToString(), *GetNameSafe(GetOwner()));
	return true;
}

bool UNPCCommissionComponent::AssignCommission(FName CommissionID)
{
	FQuestInfo QuestInfo;
	QuestInfo.QuestID = CommissionID;

	if (!CanAcceptCommission(CommissionID))
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to assign commission '%s' to NPC owner '%s'."), *CommissionID.ToString(), *GetNameSafe(GetOwner()));
		return false;
	}

	ActiveCommission = QuestInfo;
	bHasActiveCommission = true;
	CurrentCommissionID = CommissionID;
	CommissionState = ENPCCommissionState::OnCommission;

	UE_LOG(LogTemp, Log, TEXT("Assigned commission '%s' to NPC owner '%s'."), *CommissionID.ToString(), *GetNameSafe(GetOwner()));
	return true;
}

bool UNPCCommissionComponent::AssignCommission(const FCommissionInstance& Instance)
{
	if (!CanAcceptCommission(Instance))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Failed to assign commission instance. CommissionID=%s NPCID=%s InstanceID=%s OutcomeID=%s Owner=%s Stage=AssignInstance."),
			*Instance.CommissionID.ToString(),
			*Instance.NPCID.ToString(),
			*Instance.InstanceID.ToString(),
			*Instance.ResolvedOutcomeID.ToString(),
			*GetNameSafe(GetOwner()));
		return false;
	}

	ActiveCommissionInstance = Instance;
	ActiveCommissionInstanceID = Instance.InstanceID;
	CurrentCommissionID = Instance.CommissionID;
	ActiveCommission = FQuestInfo();
	ActiveCommission.QuestID = Instance.CommissionID;
	bHasActiveCommission = true;
	CommissionState = ENPCCommissionState::OnCommission;

	UE_LOG(LogTemp, Log,
		TEXT("Assigned commission instance. CommissionID=%s NPCID=%s InstanceID=%s OutcomeID=%s Owner=%s."),
		*Instance.CommissionID.ToString(),
		*Instance.NPCID.ToString(),
		*Instance.InstanceID.ToString(),
		*Instance.ResolvedOutcomeID.ToString(),
		*GetNameSafe(GetOwner()));
	return true;
}

void UNPCCommissionComponent::ClearCommission()
{
	CurrentCommissionID = NAME_None;
	ActiveCommission = FQuestInfo();
	ActiveCommissionInstanceID.Invalidate();
	ActiveCommissionInstance = FCommissionInstance();
	bHasActiveCommission = false;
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
