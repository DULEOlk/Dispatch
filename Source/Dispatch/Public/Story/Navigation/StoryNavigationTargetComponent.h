#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StoryNavigationTargetComponent.generated.h"

/** Identifies a fixed world location that story flow can show on the compass. */
UCLASS(ClassGroup = (Story), meta = (BlueprintSpawnableComponent))
class DISPATCH_API UStoryNavigationTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStoryNavigationTargetComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Navigation")
	FName TargetID = NAME_None;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
