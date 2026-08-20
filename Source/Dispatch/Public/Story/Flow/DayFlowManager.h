#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "DayFlowManager.generated.h"

class UDailyWritingSubsystem;

UENUM(BlueprintType)
enum class EStoryDayPhase : uint8 { NotStarted, StartingDay, PlayingDay, ResolvingDay, Transitioning, EndingGame };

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
	UFUNCTION(BlueprintCallable, Category = "Day") void RegisterCompletedWork(FName WorkID);
	UFUNCTION(BlueprintCallable, Category = "Day") bool TryEndCurrentDay();
	UFUNCTION(BlueprintCallable, Category = "Day") bool CompleteDayTransition();
	UFUNCTION(BlueprintPure, Category = "Day") bool CanEndCurrentDay() const;
	UFUNCTION(BlueprintPure, Category = "Day") UDayDefinition* GetCurrentDefinition() const;
#if WITH_DEV_AUTOMATION_TESTS
	void SetWritingSubsystemForTesting(UDailyWritingSubsystem* InWriting) { WritingForTesting = InWriting; }
#endif
private:
	TSet<FName> CompletedWork;
	UPROPERTY(Transient)
	TObjectPtr<UDayDefinition> CurrentDefinition;
	bool LoadDay(int32 Day);
	bool ActivateDailyWriting() const;
	UDailyWritingSubsystem* ResolveWritingSubsystem() const;
	UPROPERTY(Transient) TObjectPtr<UDailyWritingSubsystem> WritingForTesting;
};
