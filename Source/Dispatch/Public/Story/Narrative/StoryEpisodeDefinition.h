#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Story/Narrative/NarrativeFactLedger.h"

#include "StoryEpisodeDefinition.generated.h"

class UStoryEpisodeDefinition;

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeEpisodeExitDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ExitID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FNarrativeConditionSet> ConditionAlternatives;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FNarrativeEffect> Effects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UStoryEpisodeDefinition> NextEpisode = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NextEntryID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bDefault = false;
};

UCLASS(BlueprintType)
class DISPATCH_API UStoryEpisodeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	FName EpisodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	int32 DayNumber = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	FName DefaultEntryID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	TMap<FName, FName> NamedEntries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative", meta = (TitleProperty = "NodeID"))
	TArray<FNarrativeNodeDefinition> Nodes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative")
	TArray<FNarrativeEpisodeExitDefinition> Exits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|Triggers", meta = (TitleProperty = "RuleID"))
	TArray<FNarrativeTriggerDefinition> Triggers;

	const FNarrativeNodeDefinition* FindNode(FName NodeID) const;
	FName ResolveEntryNodeID(FName EntryID) const;
	const FNarrativeEpisodeExitDefinition* SelectExit(
		FName RequestedExitID,
		const FNarrativeFactLedger& Ledger) const;
	UFUNCTION(BlueprintCallable, Category = "Narrative|Validation")
	bool ValidateDefinition(TArray<FText>& OutErrors) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
