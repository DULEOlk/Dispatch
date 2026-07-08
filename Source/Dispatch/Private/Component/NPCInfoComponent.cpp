#include "Component/NPCInfoComponent.h"

UNPCInfoComponent::UNPCInfoComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FNPCInfo UNPCInfoComponent::GetNPCInfo() const
{
	return NPCInfo;
}

void UNPCInfoComponent::SetTrust(int32 NewTrust)
{
	NPCInfo.Trust = NewTrust;
}

void UNPCInfoComponent::AddTrust(int32 Amount)
{
	NPCInfo.Trust += Amount;
}

void UNPCInfoComponent::SetEnergy(int32 NewEnergy)
{
	NPCInfo.Energy = NewEnergy;
}

bool UNPCInfoComponent::HasSkill(FName SkillName) const
{
	return NPCInfo.Skills.Contains(SkillName);
}
