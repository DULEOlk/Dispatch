#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "DayFlowManager.generated.h"

class UDailyWritingSubsystem;
class UStoryCampaignDefinition;

UENUM(BlueprintType)
enum class EStoryDayPhase : uint8
{
	NotStarted,
	StartingDay,
	PlayingDay,
	ResolvingDay,
	Transitioning,
	EndingGame,
	/** Appended to preserve the serialized values of existing phases. */
	AwaitingSleep
};

UENUM(BlueprintType)
enum class EDayEndBlockerType : uint8
{
	InvalidPhase,
	MissingDayDefinition,
	RequiredWorkIncomplete,
	WritingNotSubmitted
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDayEndBlocker
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Day|End")
	EDayEndBlockerType Type = EDayEndBlockerType::InvalidPhase;

	UPROPERTY(BlueprintReadOnly, Category = "Day|End")
	int32 RemainingCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Day|End")
	FText Message;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStoryDayChanged, int32, Day);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSevenDaysFinished);

UCLASS(Blueprintable)
class DISPATCH_API ADayFlowManager : public AActor
{
	GENERATED_BODY()
public:
	ADayFlowManager();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day") TArray<TSoftObjectPtr<UDayDefinition>> DayDefinitions;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day") int32 MaxDays = 7;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Day") int32 CurrentDay = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Day") EStoryDayPhase Phase = EStoryDayPhase::NotStarted;
	UPROPERTY(BlueprintAssignable, Category = "Day") FOnStoryDayChanged OnDayStarted;
	UPROPERTY(BlueprintAssignable, Category = "Day") FOnStoryDayChanged OnDayEnding;
	UPROPERTY(BlueprintAssignable, Category = "Day") FOnSevenDaysFinished OnSevenDaysFinished;
	UFUNCTION(BlueprintCallable, Category = "Day") bool StartDayFlow(int32 FirstDay = 1);
	/** Selects Campaign content as the live day source. Only valid before the flow starts. */
	UFUNCTION(BlueprintCallable, Category = "Day") bool ConfigureCampaign(UStoryCampaignDefinition* Campaign);
	/** Releases a matching pre-start Campaign configuration during session rollback. */
	bool ClearCampaignConfiguration(const UStoryCampaignDefinition* Campaign);
	UFUNCTION(BlueprintCallable, Category = "Day") void RegisterCompletedWork(FName WorkID);
	UFUNCTION(BlueprintCallable, Category = "Day|End") bool RequestEndCurrentDay();
	UFUNCTION(BlueprintCallable, Category = "Day|End") bool CancelEndDayRequest();
	UFUNCTION(BlueprintCallable, Category = "Day|End") bool TrySleepAndAdvanceDay();
	UFUNCTION(BlueprintCallable, Category = "Day") bool TryEndCurrentDay();
	UFUNCTION(BlueprintCallable, Category = "Day") bool CompleteDayTransition();
	UFUNCTION(BlueprintPure, Category = "Day") bool CanEndCurrentDay() const;
	UFUNCTION(BlueprintPure, Category = "Day|End") TArray<FDayEndBlocker> GetEndDayBlockers() const;
	UFUNCTION(BlueprintPure, Category = "Day") UDayDefinition* GetCurrentDefinition() const;
	UFUNCTION(BlueprintPure, Category = "Day") int32 GetEffectiveMaxDays() const;
#if WITH_DEV_AUTOMATION_TESTS
	void SetWritingSubsystemForTesting(UDailyWritingSubsystem* InWriting) { WritingForTesting = InWriting; }
#endif
protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	TSet<FName> CompletedWork;
	UPROPERTY(Transient)
	TObjectPtr<UDayDefinition> CurrentDefinition;
	UPROPERTY(Transient)
	TObjectPtr<UStoryCampaignDefinition> ActiveCampaign;
	bool LoadDay(int32 Day);
	bool ActivateDailyWriting();
	void BindWritingSubmission(UDailyWritingSubsystem* Writing);
	void UnbindWritingSubmission();
	void HandleWritingSubmitted(UDayDefinition* SubmittedDay, const FSubmittedDailyRecord& Record);
	UDailyWritingSubsystem* ResolveWritingSubsystem() const;
	UPROPERTY(Transient) TObjectPtr<UDailyWritingSubsystem> WritingForTesting;
	TWeakObjectPtr<UDailyWritingSubsystem> BoundWritingSubsystem;
	FDelegateHandle WritingSubmittedHandle;
};
