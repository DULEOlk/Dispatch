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

	/** Authoring day limit; no real-time clock. DayFlow integration follows separately. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|Days", meta = (ClampMin = "1", DisplayName = "Maximum Days", ToolTip = "Maximum authored day number. Does not advance time or change weather."))
	int32 MaxDays = 7;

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
	UFUNCTION(BlueprintCallable, Category = "Narrative|Validation")
	bool ValidateDefinition(TArray<FText>& OutErrors) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
