#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryFlowBlueprintLibrary.generated.h"

class AStoryDirector;
class UStoryWorldStateSubsystem;

/** Small Blueprint surface; gameplay systems can also call these functions from C++. */
UCLASS()
class DISPATCH_API UStoryFlowBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintPure, Category = "Story|Flow", meta = (WorldContext = "WorldContextObject"))
	static AStoryDirector* GetStoryDirector(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Story|Signals", meta = (WorldContext = "WorldContextObject"))
	static bool SubmitStorySignal(const UObject* WorldContextObject, FGameplayTag Trigger, FName SourceID = NAME_None, FName ContextName = NAME_None, int32 ContextValue = 0);

	UFUNCTION(BlueprintPure, Category = "Story|State", meta = (WorldContext = "WorldContextObject"))
	static UStoryWorldStateSubsystem* GetStoryWorldState(const UObject* WorldContextObject);
};
