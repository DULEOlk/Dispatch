#include "Component/NPCInfoComponent.h"

#include "NPC/NPCDefinition.h"

UNPCInfoComponent::UNPCInfoComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UNPCInfoComponent::InitializeFromDefinition(UNPCDefinition* Definition)
{
	if (!IsValid(Definition))
	{
		return false;
	}

	NPCDefinition = Definition;
	NPCInfo = Definition->MakeInitialInfo();
	return true;
}

UNPCDefinition* UNPCInfoComponent::GetNPCDefinition() const
{
	return NPCDefinition;
}

bool UNPCInfoComponent::SetBodyState(const ENPCBodyState NewState)
{
	if (NPCInfo.BodyState == NewState)
	{
		return false;
	}

	const FNPCInfo Previous = NPCInfo;
	NPCInfo.BodyState = NewState;
	OnNPCInfoChanged.Broadcast(Previous, NPCInfo);
	OnNPCInfoChangedNative.Broadcast(Previous, NPCInfo);
	return true;
}

bool UNPCInfoComponent::SetCurrentState(const ENPCCurrentState NewState)
{
	if (NPCInfo.CurrentState == NewState)
	{
		return false;
	}

	const FNPCInfo Previous = NPCInfo;
	NPCInfo.CurrentState = NewState;
	OnNPCInfoChanged.Broadcast(Previous, NPCInfo);
	OnNPCInfoChangedNative.Broadcast(Previous, NPCInfo);
	return true;
}

bool UNPCInfoComponent::SetMoodState(const ENPCMoodState NewState)
{
	if (NPCInfo.MoodState == NewState)
	{
		return false;
	}

	const FNPCInfo Previous = NPCInfo;
	NPCInfo.MoodState = NewState;
	OnNPCInfoChanged.Broadcast(Previous, NPCInfo);
	OnNPCInfoChangedNative.Broadcast(Previous, NPCInfo);
	return true;
}

bool UNPCInfoComponent::SetTrustLevel(const ENPCTrustLevel NewLevel)
{
	if (NPCInfo.TrustLevel == NewLevel)
	{
		return false;
	}

	const FNPCInfo Previous = NPCInfo;
	NPCInfo.TrustLevel = NewLevel;
	OnNPCInfoChanged.Broadcast(Previous, NPCInfo);
	OnNPCInfoChangedNative.Broadcast(Previous, NPCInfo);
	return true;
}

FNPCInfo UNPCInfoComponent::GetNPCInfo() const
{
	FNPCInfo Result = NPCInfo;
	if (IsValid(NPCDefinition))
	{
		Result.NPCID = NPCDefinition->NPCID;
		Result.DisplayName = NPCDefinition->DisplayName;
		Result.Description = NPCDefinition->Description;
	}

	return Result;
}
