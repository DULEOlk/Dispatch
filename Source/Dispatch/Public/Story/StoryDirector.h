#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryDirector.generated.h"

class ADayFlowManager;
class AStoryEventBase;
class UStateTree;
class UStateTreeComponent;
class UStoryEventRuleAsset;
class UStoryWorldStateSubsystem;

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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Flow")
	TObjectPtr<UStateTreeComponent> StoryStateTreeComponent;

	/** One root flow for the demo. Daily trees can be inserted as Linked Assets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Flow")
	TObjectPtr<UStateTree> RootStoryTree;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Flow")
	bool bStartStoryFlowAutomatically = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Signals")
	FStorySignal LastSubmittedSignal;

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

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool StartStoryDay(int32 Day);

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool TryEndStoryDay();

	UFUNCTION(BlueprintCallable, Category = "Story|Day")
	bool CompleteStoryDayTransition();

	UFUNCTION(BlueprintPure, Category = "Story|Day")
	int32 GetCurrentStoryDay() const;

	UFUNCTION(BlueprintPure, Category = "Story|State")
	UStoryWorldStateSubsystem* GetStoryWorldState() const;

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

	TMap<FName, TWeakObjectPtr<AStoryEventBase>> RunningStoryEvents;
};
