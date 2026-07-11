#include "Component/NPCInfoComponent.h"

UNPCInfoComponent::UNPCInfoComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FNPCInfo UNPCInfoComponent::GetNPCInfo() const
{
	return NPCInfo;
}
