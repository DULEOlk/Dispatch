#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Story/Content/StoryContentDefinition.h"
#include "Story/Narrative/NarrativeTypes.h"
#include "InferenceDefinition.generated.h"

class UClueDefinition;

UCLASS(BlueprintType)
class DISPATCH_API UInferenceDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inference")
	FName InferenceID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inference")
	TArray<TSoftObjectPtr<UClueDefinition>> RequiredClues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inference")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inference", meta = (MultiLine = "true"))
	FText MarginNote;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inference", meta = (MultiLine = "true"))
	FText InferenceText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inference", meta = (MultiLine = "true"))
	FText InvestigationDirection;

	UFUNCTION(BlueprintPure, Category = "Inference")
	bool MatchesClues(FName FirstClueID, FName SecondClueID) const;

	UFUNCTION(BlueprintPure, Category = "Inference")
	FStoryFactRecord MakeProducedFactRecord(int32 DayNumber) const;

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const override;
	virtual void GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;
};
