#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryObjectiveDefinition.generated.h"

/** Reusable presentation, navigation, and completion data for one story objective. */
UCLASS(BlueprintType)
class DISPATCH_API UStoryObjectiveDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName ObjectiveID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (MultiLine = "true"))
	FText ObjectiveText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Navigation")
	bool bShowMarker = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Navigation",
		meta = (EditCondition = "bShowMarker", EditConditionHides))
	FName TargetID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Completion")
	FGameplayTag CompletionTrigger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Completion")
	FName CompletionSourceID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Completion")
	FName CompletionContextName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Completion")
	bool bMatchContextValue = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective|Completion",
		meta = (EditCondition = "bMatchContextValue", EditConditionHides))
	int32 ContextValue = 0;

	UFUNCTION(BlueprintPure, Category = "Story|Objective")
	bool IsDefinitionValid() const;

	UFUNCTION(BlueprintPure, Category = "Story|Objective")
	bool MatchesSignal(const FStorySignal& Signal) const;
};
