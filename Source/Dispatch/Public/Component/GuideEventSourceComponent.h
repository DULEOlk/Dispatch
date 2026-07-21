#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GuideEventSourceComponent.generated.h"

class APlayerController;

/** Small authoring component for item, NPC, and area story/narration triggers. */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UGuideEventSourceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGuideEventSourceComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	FGameplayTag Trigger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	FName SourceID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide|Legacy")
	FName EventID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	bool bTriggerOnlyOnce = true;

	UPROPERTY(BlueprintReadOnly, Category = "Guide")
	bool bHasTriggered = false;

	UFUNCTION(BlueprintCallable, Category = "Guide")
	void TriggerGuideEvent(APlayerController* PlayerController);
};
