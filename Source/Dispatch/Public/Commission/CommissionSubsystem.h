#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CommissionSubsystem.generated.h"

class APlayerCharacter;
class ANPCCharacter;
class AStoryDirector;
class UClueSubsystem;
class UCommissionDefinition;
class UDataTable;
class UDialogueSubsystem;
class UNPCSceneSubsystem;
class UQuestContentSubsystem;
class UStoryWorldStateSubsystem;

/** Committed lifecycle snapshot. Subscribers must not hold a reference to the callback argument. */
DECLARE_MULTICAST_DELEGATE_OneParam(FCommissionStateCommittedNative, const FCommissionInstance&);

UCLASS(BlueprintType)
class DISPATCH_API UCommissionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	FCommissionStateCommittedNative OnStateCommittedNative;

	UFUNCTION(BlueprintCallable, Category = "Commission", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy Commission DataTable lookup. Use SetPendingDispatchCommissionDefinition."))
	bool SetPendingDispatchCommission(FName CommissionID);

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool SetPendingDispatchCommissionDefinition(UCommissionDefinition* Commission);

	UFUNCTION(BlueprintPure, Category = "Commission")
	FName GetPendingDispatchCommissionID() const { return PendingDispatchCommissionID; }

	UFUNCTION(BlueprintPure, Category = "Commission")
	UCommissionDefinition* GetPendingDispatchCommissionDefinition() const { return PendingDispatchCommissionDefinition; }

	UFUNCTION(BlueprintPure, Category = "Commission", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy Commission DataTable lookup. Use ResolveCommissionDefinitionAsset."))
	bool ResolveCommissionDefinition(FName CommissionID, FResolvedCommissionDefinition& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Commission")
	bool ResolveCommissionDefinitionAsset(const UCommissionDefinition* Commission, FResolvedCommissionDefinition& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Commission")
	bool CanOpenPendingCommissionForNPC(ANPCCharacter* TargetNPC) const;

	UFUNCTION(BlueprintCallable, Category = "Commission|Draft", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy Commission DataTable lookup. Use BeginDraftFromDefinition."))
	bool BeginDraft(FName CommissionID, ANPCCharacter* TargetNPC);

	UFUNCTION(BlueprintCallable, Category = "Commission|Draft")
	bool BeginDraftFromDefinition(UCommissionDefinition* Commission, ANPCCharacter* TargetNPC);

	UFUNCTION(BlueprintCallable, Category = "Commission|Draft")
	bool SetPreparationSlot(int32 SlotIndex, const FCommissionPreparationRef& Preparation);

	UFUNCTION(BlueprintCallable, Category = "Commission|Draft")
	bool ClearPreparationSlot(int32 SlotIndex);

	UFUNCTION(BlueprintPure, Category = "Commission|Draft")
	bool EvaluateCurrentDraft(FCommissionEvaluation& OutEvaluation) const;

	UFUNCTION(BlueprintPure, Category = "Commission|Draft")
	bool GetAvailablePreparations(TArray<FCommissionPreparationViewData>& OutPreparations) const;

	UFUNCTION(BlueprintCallable, Category = "Commission|Draft")
	bool ConfirmDispatch(FCommissionInstance& OutInstance);

	UFUNCTION(BlueprintCallable, Category = "Commission|Draft")
	void CancelDraft();

	UFUNCTION(BlueprintPure, Category = "Commission|Draft")
	bool HasCurrentDraft() const { return bHasCurrentDraft; }

	const FCommissionDraft& GetCurrentDraft() const { return CurrentDraft; }

	UFUNCTION(BlueprintPure, Category = "Commission")
	FText GetLastErrorText() const { return LastErrorText; }

	UFUNCTION(BlueprintPure, Category = "Commission|Instance")
	bool FindCommissionInstance(FGuid InstanceID, FCommissionInstance& OutInstance) const;

	UFUNCTION(BlueprintPure, Category = "Commission|Instance")
	TArray<FCommissionInstance> GetCommissionInstances() const;

	UFUNCTION(BlueprintPure, Category = "Commission|Instance")
	bool HasResolvedCommissionOutcome(FName CommissionID, FName OutcomeID = NAME_None) const;

	UFUNCTION(BlueprintCallable, Category = "Commission|Instance")
	bool MarkCommissionReady(FGuid InstanceID);

	/** Moves every due Active instance to the returned/waiting-report state exactly once. */
	UFUNCTION(BlueprintCallable, Category = "Commission|Instance")
	int32 ProcessDueCommissionsForDay(int32 CurrentDay);

	UFUNCTION(BlueprintPure, Category = "Commission|Instance")
	TArray<FCommissionInstance> GetAwaitingReportInstances() const;

	UFUNCTION(BlueprintPure, Category = "Commission|Instance")
	TArray<FCommissionInstance> GetCampaignEndUnresolvedInstances() const;

	UFUNCTION(BlueprintCallable, Category = "Commission|Report")
	bool BeginCommissionReport(FGuid InstanceID, FCommissionOutcome& OutOutcome);

	UFUNCTION(BlueprintCallable, Category = "Commission|Report")
	bool CancelCommissionReport(FGuid InstanceID);

	UFUNCTION(BlueprintCallable, Category = "Commission|Instance")
	bool ResolveCommission(FGuid InstanceID, FCommissionOutcome& OutOutcome);

#if WITH_DEV_AUTOMATION_TESTS
	void SetDependenciesForTesting(
		UQuestContentSubsystem* InQuestContent,
		UDataTable* InRuleTable,
		UDataTable* InDialogueTable,
		UDataTable* InSceneTable,
		UClueSubsystem* InClues,
		UStoryWorldStateSubsystem* InWorldState,
		APlayerCharacter* InPlayer);
	void SetOutcomeDependenciesForTesting(
		UDialogueSubsystem* InDialogue,
		UNPCSceneSubsystem* InScenes,
		AStoryDirector* InStoryDirector);
#endif

private:
	bool ValidateExternalReferences(
		FName CommissionID,
		FName RuleSetID,
		const FCommissionRuleSetRow& RuleSet,
		bool bDirectDefinition = false) const;
	bool ResolveCurrentDraftDefinition(FResolvedCommissionDefinition& OutDefinition) const;
	bool ResolveInstanceDefinition(const FCommissionInstance& Instance, FResolvedCommissionDefinition& OutDefinition) const;
	bool EvaluateCurrentDraftInternal(FCommissionEvaluation& OutEvaluation, FCommissionEvaluationContext* OutContext) const;
	bool BuildEvaluationContext(FCommissionEvaluationContext& OutContext) const;
	bool IsPreparationAvailable(const FCommissionPreparationRef& Preparation, FString& OutDetail) const;
	bool SetError(FName CommissionID, FName RuleSetID, FName NPCID, FGuid InstanceID,
		FName OutcomeID, const TCHAR* Stage, const FString& Detail) const;

	const UDataTable* ResolveRuleTable() const;
	const UDataTable* ResolveDialogueTable() const;
	const UDataTable* ResolveSceneTable() const;
	UQuestContentSubsystem* ResolveQuestContentSubsystem() const;
	UClueSubsystem* ResolveClueSubsystem() const;
	UStoryWorldStateSubsystem* ResolveWorldState() const;
	APlayerCharacter* ResolvePlayer() const;
	UDialogueSubsystem* ResolveDialogueSubsystem() const;
	UNPCSceneSubsystem* ResolveSceneSubsystem() const;
	AStoryDirector* ResolveStoryDirector() const;
	ANPCCharacter* ResolveInstanceNPC(const FCommissionInstance& Instance) const;
	int32 ResolveCurrentStoryDay() const;
	int32 ResolveCampaignMaxDays() const;
	bool ApplyPhysicalReturn(FCommissionInstance& Instance);
	void BroadcastCommittedState(const FCommissionInstance& Instance);
	void PresentOutcome(const FCommissionInstance& Instance, const FCommissionOutcome& Outcome, ANPCCharacter* NPC);
	void EnsureOutcomeDialogueBinding();
	void HandleOutcomeDialogueEnded(FName DialogueTreeID, ANPCCharacter* NPC);

	UPROPERTY(Transient)
	FName PendingDispatchCommissionID = NAME_None;

	UPROPERTY(Transient)
	TObjectPtr<UCommissionDefinition> PendingDispatchCommissionDefinition = nullptr;

	UPROPERTY(Transient)
	FCommissionDraft CurrentDraft;

	UPROPERTY(Transient)
	bool bHasCurrentDraft = false;

	UPROPERTY(Transient)
	TMap<FGuid, FCommissionInstance> CommissionInstances;

	TMap<FGuid, TWeakObjectPtr<ANPCCharacter>> CommissionInstanceNPCs;
	int64 LastStateChangeSerial = 0;
	TArray<FCommissionInstance> PendingStateNotifications;
	bool bBroadcastingStateNotifications = false;

	UPROPERTY(Transient)
	mutable FText LastErrorText;

	UPROPERTY(Transient) TObjectPtr<UQuestContentSubsystem> QuestContentForTesting;
	UPROPERTY(Transient) TObjectPtr<UDataTable> RuleTableForTesting;
	UPROPERTY(Transient) TObjectPtr<UDataTable> DialogueTableForTesting;
	UPROPERTY(Transient) TObjectPtr<UDataTable> SceneTableForTesting;
	UPROPERTY(Transient) TObjectPtr<UClueSubsystem> CluesForTesting;
	UPROPERTY(Transient) TObjectPtr<UStoryWorldStateSubsystem> WorldStateForTesting;
	UPROPERTY(Transient) TObjectPtr<APlayerCharacter> PlayerForTesting;
	UPROPERTY(Transient) TObjectPtr<UDialogueSubsystem> DialogueForTesting;
	UPROPERTY(Transient) TObjectPtr<UNPCSceneSubsystem> ScenesForTesting;
	UPROPERTY(Transient) TObjectPtr<AStoryDirector> StoryDirectorForTesting;
	bool bUseDependenciesForTesting = false;

	struct FPendingOutcomePresentation
	{
		FName DialogueTreeID = NAME_None;
		FName SceneID = NAME_None;
		TWeakObjectPtr<ANPCCharacter> NPC;
	};
	TArray<FPendingOutcomePresentation> PendingOutcomePresentations;
	FDelegateHandle OutcomeDialogueEndedHandle;
};
