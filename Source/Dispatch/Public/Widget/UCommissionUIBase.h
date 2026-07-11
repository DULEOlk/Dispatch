// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Characters/NPCCharacter.h"
#include "Component/NPCInfoComponent.h"
#include "Quest/QuestTypes.h"
#include "UCommissionUIBase.generated.h"

UCLASS()
class DISPATCH_API UCommissionUIBase : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	TObjectPtr<ANPCCharacter> TargetNPC;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|NPC")
	FNPCInfo CurrentNPCInfo;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	TArray<FQuestInfo> AvailableQuests;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	FQuestInfo SelectedQuest;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	int32 SelectedQuestIndex = INDEX_NONE;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	void InitializeCommissionUI(ANPCCharacter* InTargetNPC, const TArray<FQuestInfo>& InAvailableQuests);

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool SelectQuestByIndex(int32 QuestIndex);

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool ConfirmCommission();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnNPCInfoUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnQuestListUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnSelectedQuestUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnCommissionAssigned(bool bSuccess);
};