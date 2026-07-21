#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "StoryNavigationSubsystem.generated.h"

class UStoryNavigationTargetComponent;

/** World-scoped lookup for fixed story navigation targets. */
UCLASS()
class DISPATCH_API UStoryNavigationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterTarget(UStoryNavigationTargetComponent* Target);
	void UnregisterTarget(UStoryNavigationTargetComponent* Target);

	UFUNCTION(BlueprintPure, Category = "Story|Navigation")
	bool ResolveTargetLocation(FName TargetID, FVector& OutLocation) const;

private:
	TMap<FName, TWeakObjectPtr<UStoryNavigationTargetComponent>> RegisteredTargets;
};
