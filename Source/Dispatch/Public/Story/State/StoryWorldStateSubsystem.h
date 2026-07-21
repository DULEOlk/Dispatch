#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "StoryWorldStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStoryWorldStateChanged);

UCLASS(BlueprintType)
class DISPATCH_API UStoryWorldStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Story State")
	FOnStoryWorldStateChanged OnStoryStateChanged;

	UFUNCTION(BlueprintCallable, Category = "Story State") void ResetState();
	UFUNCTION(BlueprintCallable, Category = "Story State") void AddTag(FGameplayTag Tag);
	UFUNCTION(BlueprintCallable, Category = "Story State") void RemoveTag(FGameplayTag Tag);
	UFUNCTION(BlueprintPure, Category = "Story State") bool HasTag(FGameplayTag Tag) const;
	UFUNCTION(BlueprintCallable, Category = "Story State") void SetValue(FName Key, int32 Value);
	UFUNCTION(BlueprintCallable, Category = "Story State") void AddValue(FName Key, int32 Delta);
	UFUNCTION(BlueprintPure, Category = "Story State") int32 GetValue(FName Key) const;
	UFUNCTION(BlueprintCallable, Category = "Story State") void SetNamedResult(FName Key, FName Value);
	UFUNCTION(BlueprintPure, Category = "Story State") FName GetNamedResult(FName Key) const;
	UFUNCTION(BlueprintCallable, Category = "Story State") void MarkConsumed(FName ID);
	UFUNCTION(BlueprintPure, Category = "Story State") bool IsConsumed(FName ID) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Story State") FGameplayTagContainer Tags;
	UPROPERTY(VisibleAnywhere, Category = "Story State") TMap<FName, int32> Values;
	UPROPERTY(VisibleAnywhere, Category = "Story State") TMap<FName, FName> NamedResults;
	UPROPERTY(VisibleAnywhere, Category = "Story State") TSet<FName> ConsumedIDs;
	void Changed();
};
