#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "StoryDebugPreset.generated.h"

class UStoryWorldStateSubsystem;

/**
 * Reusable editor test checkpoint. It describes the day and the prior story
 * decisions needed to reproduce a branch without playing the preceding days.
 */
UCLASS(BlueprintType)
class DISPATCH_API UStoryDebugPreset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug", meta = (ClampMin = "1", ClampMax = "7"))
	int32 StartDay = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug")
	bool bSkipOpening = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug|World State")
	FGameplayTagContainer WorldTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug|World State")
	TMap<FName, int32> WorldValues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug|World State")
	TMap<FName, FName> NamedResults;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug|World State")
	TArray<FName> ConsumedIDs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug|Progress")
	TArray<FName> CompletedStoryEventIDs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Debug|Progress")
	TArray<FName> CompletedWorkIDs;

	void ApplyWorldState(UStoryWorldStateSubsystem* WorldState) const;
};
