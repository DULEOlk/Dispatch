// Fill out your copyright notice in the Description page of Project Settings.

#include "Widget/UCommissionUIBase.h"

#include "Component/NPCCommissionComponent.h"

void UCommissionUIBase::InitializeCommissionUI(ANPCCharacter* InTargetNPC, const TArray<FQuestInfo>& InAvailableQuests)
{
	TargetNPC = InTargetNPC;
	AvailableQuests = InAvailableQuests;
	SelectedQuestIndex = INDEX_NONE;
	SelectedQuest = FQuestInfo();
	CurrentNPCInfo = FNPCInfo();

	if (!IsValid(InTargetNPC))
	{
		UE_LOG(LogTemp, Warning, TEXT("InitializeCommissionUI failed: target NPC is invalid."));
		OnNPCInfoUpdated();
		OnQuestListUpdated();
		return;
	}

	UNPCInfoComponent* NPCInfoComponent = InTargetNPC->NPCInfoComponent;
	if (!IsValid(NPCInfoComponent))
	{
		UE_LOG(LogTemp, Warning, TEXT("InitializeCommissionUI failed: NPCInfoComponent is invalid on '%s'."), *GetNameSafe(InTargetNPC));
		OnNPCInfoUpdated();
		OnQuestListUpdated();
		return;
	}

	CurrentNPCInfo = NPCInfoComponent->GetNPCInfo();
	OnNPCInfoUpdated();
	OnQuestListUpdated();
}

bool UCommissionUIBase::SelectQuestByIndex(int32 QuestIndex)
{
	if (!AvailableQuests.IsValidIndex(QuestIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("SelectQuestByIndex failed: invalid quest index %d."), QuestIndex);
		return false;
	}

	SelectedQuestIndex = QuestIndex;
	SelectedQuest = AvailableQuests[QuestIndex];
	OnSelectedQuestUpdated();
	return true;
}

bool UCommissionUIBase::ConfirmCommission()
{
	if (!IsValid(TargetNPC))
	{
		UE_LOG(LogTemp, Warning, TEXT("ConfirmCommission failed: target NPC is invalid."));
		OnCommissionAssigned(false);
		return false;
	}

	UNPCCommissionComponent* CommissionComponent = TargetNPC->NPCCommissionComponent;
	if (!IsValid(CommissionComponent))
	{
		UE_LOG(LogTemp, Warning, TEXT("ConfirmCommission failed: NPCCommissionComponent is invalid on '%s'."), *GetNameSafe(TargetNPC));
		OnCommissionAssigned(false);
		return false;
	}

	const bool bSuccess = CommissionComponent->AssignCommission(SelectedQuest);
	OnCommissionAssigned(bSuccess);
	return bSuccess;
}