// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Commission/CommissionTypes.h"
#include "Component/NPCInfoComponent.h"
#include "Quest/QuestTypes.h"
#include "UCommissionUIBase.generated.h"

class ANPCCharacter;
class UButton;
class UCommissionPreparationViewModel;
class UCommissionSubsystem;
class UListView;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnCommissionUICancelledNative);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCommissionUIDispatchedNative, const FCommissionInstance&);

UCLASS()
class DISPATCH_API UCommissionUIBase : public UUserWidget
{
	GENERATED_BODY()

public:
	// Legacy quest-list state and entry points remain available to existing Widget Blueprints.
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

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	FResolvedCommissionDefinition CurrentDefinition;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	TArray<FCommissionPreparationRef> PreparationSlots;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	FText CurrentPreviewReaction;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	FText CurrentErrorMessage;

	/** Legacy compatibility only. Hidden branch outcomes are never exposed before departure. */
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	FName CurrentOutcomeID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	bool bCanDispatch = false;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Unified")
	int32 SelectedPreparationSlotIndex = INDEX_NONE;

	FOnCommissionUICancelledNative OnCommissionCancelledNative;
	FOnCommissionUIDispatchedNative OnCommissionDispatchedNative;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	void InitializeCommissionUI(ANPCCharacter* InTargetNPC, const TArray<FQuestInfo>& InAvailableQuests);

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool SelectQuestByIndex(int32 QuestIndex);

	UFUNCTION(BlueprintCallable, Category = "Commission|Unified")
	bool InitializeCommissionDraft(ANPCCharacter* InTargetNPC);

	UFUNCTION(BlueprintCallable, Category = "Commission|Unified")
	bool SelectPreparationSlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Commission|Unified")
	bool ChoosePreparation(UCommissionPreparationViewModel* PreparationViewModel);

	UFUNCTION(BlueprintCallable, Category = "Commission|Unified")
	bool ClearUnifiedPreparationSlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Commission|Unified")
	void RefreshDraftPresentation();

	UFUNCTION(BlueprintPure, Category = "Commission|Unified")
	TArray<UCommissionPreparationViewModel*> GetAvailablePreparationViewModels() const;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool ConfirmCommission();

	UFUNCTION(BlueprintCallable, Category = "Commission|Unified")
	void CancelCommission();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnNPCInfoUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnQuestListUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnSelectedQuestUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission")
	void OnCommissionAssigned(bool bSuccess);

#if WITH_DEV_AUTOMATION_TESTS
	void SetCommissionSubsystemForTesting(UCommissionSubsystem* InSubsystem);
#endif

protected:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_CommissionTitle;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_CommissionSummary;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_NPCName;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_PreviewReaction;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_Error;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UListView> List_AvailablePreparations;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UButton> Button_PreparationSlot0;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UButton> Button_PreparationSlot1;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UButton> Button_PreparationSlot2;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_PreparationSlot0;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_PreparationSlot1;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UTextBlock> Text_PreparationSlot2;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UButton> Button_Dispatch;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Widgets")
	TObjectPtr<UButton> Button_Return;

private:
	UCommissionSubsystem* ResolveCommissionSubsystem() const;
	void RebuildAvailablePreparations();
	void RefreshBoundWidgets();

	UFUNCTION() void HandlePreparationClicked(UObject* Item);
	UFUNCTION() void HandleSlot0Clicked();
	UFUNCTION() void HandleSlot1Clicked();
	UFUNCTION() void HandleSlot2Clicked();
	UFUNCTION() void HandleDispatchClicked();
	UFUNCTION() void HandleReturnClicked();

	UPROPERTY(Transient)
	TObjectPtr<UCommissionSubsystem> CommissionSubsystemForTesting;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCommissionPreparationViewModel>> AvailablePreparationViewModels;

	bool bUsingUnifiedDraft = false;
};
