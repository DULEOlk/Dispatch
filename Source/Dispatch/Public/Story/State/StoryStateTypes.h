#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StoryStateTypes.generated.h"

class UStoryWorldStateSubsystem;

UENUM(BlueprintType)
enum class EStoryConditionMatchMode : uint8
{
	MatchAll,
	MatchAny
};

USTRUCT(BlueprintType)
struct DISPATCH_API FStorySignal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FGameplayTag Trigger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FName SourceID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	FName ContextName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story")
	int32 ContextValue = 0;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryEvaluationContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Story")
	int32 CurrentDay = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Story")
	TObjectPtr<UStoryWorldStateSubsystem> WorldState = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Story")
	FStorySignal Signal;
};
