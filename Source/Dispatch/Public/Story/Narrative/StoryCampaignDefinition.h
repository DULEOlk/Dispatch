#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

#include "StoryCampaignDefinition.generated.h"

class UStoryEpisodeDefinition;
class UStoryContentCatalog;
class UStateTree;

UCLASS(BlueprintType)
class DISPATCH_API UStoryCampaignDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	FName CampaignID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|Content")
	TObjectPtr<UStoryContentCatalog> ContentCatalog = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|Flow")
	TSoftObjectPtr<UStateTree> RootStateTree;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	TObjectPtr<UStoryEpisodeDefinition> StartingEpisode = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	FName StartingEntryID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	TArray<TObjectPtr<UStoryEpisodeDefinition>> Episodes;

	UStoryEpisodeDefinition* FindEpisode(FName EpisodeID) const;
	UStoryEpisodeDefinition* FindEpisodeForDay(int32 DayNumber) const;
	bool ValidateDefinition(TArray<FText>& OutErrors) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
