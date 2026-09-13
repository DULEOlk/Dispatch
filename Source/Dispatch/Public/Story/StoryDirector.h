#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryDirector.generated.h"

class ADayFlowManager;
class AStoryEventBase;
class UStateTree;
class UStateTreeComponent;
class UStoryDebugPreset;
class UStoryEventRuleAsset;
class UStoryObjectiveDefinition;
class UStoryWorldStateSubsystem;
class UStoryCampaignDefinition;
class UStoryGameplayBridgeComponent;
class UStoryActionExecutorComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStorySignalSubmitted, FStorySignal, Signal);

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryEventDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story Event")
	FName EventID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story Event")
	TSubclassOf<AStoryEventBase> EventClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story Event")
	bool bRunOnce = true;
};

/** Central runtime for the visual story StateTree and legacy special scene events. */
UCLASS(Blueprintable)
class DISPATCH_API AStoryDirector : public AActor
{
	GENERATED_BODY()

public:
	AStoryDirector();

	/** Opt-in narrative campaign. Empty retains the existing StateTree entry point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Campaign")
	TObjectPtr<UStoryCampaignDefinition> Campaign;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Campaign")
	TObjectPtr<UStoryGameplayBridgeComponent> GameplayBridge;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Campaign")
	TObjectPtr<UStoryActionExecutorComponent> ActionExecutor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Flow")
	TObjectPtr<UStateTreeComponent> StoryStateTreeComponent;

	/** One root flow for the demo. Daily trees can be inserted as Linked Assets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Flow")
	TObjectPtr<UStateTree> RootStoryTree;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Flow")
	bool bStartStoryFlowAutomatically = true;

#if WITH_EDITORONLY_DATA
	/** Editor-only checkpoint start. Shipping builds always use the normal opening flow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug", meta = (DisplayName = "Enable Debug Start"))
	bool bEnableDebugStart = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug",
		meta = (EditCondition = "bEnableDebugStart", DisplayName = "Debug Preset"))
	TObjectPtr<UStoryDebugPreset> DebugPreset = nullptr;
#endif

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Signals")
	FStorySignal LastSubmittedSignal;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|HUD")
	FText CurrentObjective;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|HUD")
	FName CurrentObjectiveID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|HUD")
	FName CurrentObjectiveMarkerTarget = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|HUD")
	bool bDayCountdownVisible = false;

	UPROPERTY(BlueprintAssignable, Category = "Story|Signals")
	FOnStorySignalSubmitted OnStorySignalSubmitted;

	/** Special blocking scenes and CG events. Ordinary story flow belongs in the StateTree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Special Events")
	TArray<FStoryEventDefinition> StoryEventDefinitions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Special Events")
	TArray<TSoftObjectPtr<UStoryEventRuleAsset>> EventRuleCatalog;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Special Events")
	TArray<FName> CompletedStoryEventIDs;

	UFUNCTION(BlueprintCallable, Category = "Story|Flow")
	bool StartStoryFlow();

	UFUNCTION(BlueprintCallable, Category = "Story|Flow")
	void StopStoryFlow();

	UFUNCTION(BlueprintPure, Category = "Story|Flow")
	bool IsStoryFlowRunning() const;

	/** All gameplay systems use this one entry point to notify the story. */
	UFUNCTION(BlueprintCallable, Category = "Story|Signals")
	bool SubmitStorySignal(const FStorySignal& Signal);

	uint64 GetSubmittedSignalSerial() const { return SubmittedSignalSerial; }
	bool HasMatchingSignalSince(uint64 StartingSerial, FGameplayTag Trigger, FName SourceID,
		FName ContextName, bool bMatchContextValue, int32 ContextValue) const;
	bool HasMatchingSignalSince(uint64 StartingSerial, const UStoryObjectiveDefinition* Objective) const;

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool StartStoryDay(int32 Day);

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool TryEndStoryDay();

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool CompleteStoryDayTransition();

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool TrySleepAndAdvanceStoryDay();

	UFUNCTION(BlueprintPure, Category = "Story|Day")
	bool CanStartDailyWritingSession() const;

	UFUNCTION(BlueprintPure, Category = "Story|Day")
	int32 GetCurrentStoryDay() const;

	UFUNCTION(BlueprintPure, Category = "Story|Day")
	int32 GetMaxStoryDays() const;

	UFUNCTION(BlueprintCallable, Category = "Story|HUD")
	void SetCurrentObjective(const FText& Objective);

	UFUNCTION(BlueprintCallable, Category = "Story|HUD")
	void ClearCurrentObjective();

	UFUNCTION(BlueprintPure, Category = "Story|HUD")
	FText GetCurrentObjective() const { return CurrentObjective; }

	UFUNCTION(BlueprintCallable, Category = "Story|Objective")
	bool BeginObjective(const UStoryObjectiveDefinition* Objective);

	UFUNCTION(BlueprintCallable, Category = "Story|Objective")
	void EndObjective(FName ObjectiveID);

	UFUNCTION(BlueprintPure, Category = "Story|Objective")
	FName GetCurrentObjectiveID() const { return CurrentObjectiveID; }

	UFUNCTION(BlueprintCallable, Category = "Story|HUD")
	void SetObjectiveMarkerTarget(FName TargetID);

	UFUNCTION(BlueprintCallable, Category = "Story|HUD")
	void ClearObjectiveMarkerTarget();

	UFUNCTION(BlueprintPure, Category = "Story|HUD")
	FName GetObjectiveMarkerTarget() const { return CurrentObjectiveMarkerTarget; }

	UFUNCTION(BlueprintCallable, Category = "Story|HUD")
	void ShowDayCountdown();

	UFUNCTION(BlueprintCallable, Category = "Story|HUD")
	void HideDayCountdown();

	UFUNCTION(BlueprintPure, Category = "Story|HUD")
	bool IsDayCountdownVisible() const { return bDayCountdownVisible; }

	UFUNCTION(BlueprintPure, Category = "Story|State")
	UStoryWorldStateSubsystem* GetStoryWorldState() const;

	UFUNCTION(BlueprintPure, Category = "Story|Debug")
	bool IsDebugStartEnabled() const;

	UFUNCTION(BlueprintPure, Category = "Story|Debug")
	bool ShouldSkipOpeningForDebug() const;

	/** Applies the selected editor checkpoint and starts the configured day. */
	UFUNCTION(BlueprintCallable, Category = "Story|Debug", meta = (DevelopmentOnly))
	bool StartDebugFromPreset();

	UFUNCTION(BlueprintCallable, Category = "Story|Special Events")
	bool TryStartStoryEvent(FName EventID);

	UFUNCTION(BlueprintPure, Category = "Story|Special Events")
	bool IsStoryEventCompleted(FName EventID) const;

	UFUNCTION(BlueprintCallable, Category = "Story|Special Events")
	void MarkStoryEventCompleted(FName EventID);

	void NotifyStoryEventCompleted(AStoryEventBase* CompletedEvent);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleDayStarted(int32 Day);

	UFUNCTION()
	void HandleDayEnding(int32 Day);

	UFUNCTION()
	void HandleSevenDaysFinished();

	ADayFlowManager* ResolveDayFlowManager() const;
	bool SubmitBuiltInSignal(FName TagName, FName SourceID, FName ContextName = NAME_None, int32 ContextValue = 0);
	bool TryStartMatchingSpecialEvent(const FStorySignal& Signal);
	const FStoryEventDefinition* FindStoryEventDefinition(FName EventID) const;

	uint64 SubmittedSignalSerial = 0;
	TArray<TPair<uint64, FStorySignal>> SubmittedSignalHistory;
	TMap<FName, TWeakObjectPtr<AStoryEventBase>> RunningStoryEvents;
	bool bDebugStartApplied = false;
};
