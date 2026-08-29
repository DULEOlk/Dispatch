#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StoryContentCatalog.generated.h"

class UClueDefinition;
class UCommissionDefinition;
class UDayDefinition;
class UDialogueDefinition;
class UInferenceDefinition;
class ULetterDefinition;
class UNPCDefinition;

UCLASS(BlueprintType)
class DISPATCH_API UStoryContentCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<ULetterDefinition>> Letters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<UDialogueDefinition>> Dialogues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<UNPCDefinition>> NPCs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<UClueDefinition>> Clues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<UInferenceDefinition>> Inferences;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<UCommissionDefinition>> Commissions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Content")
	TArray<TSoftObjectPtr<UDayDefinition>> Days;

	void GetAllContent(TArray<TSoftObjectPtr<UObject>>& OutContent) const;

	UFUNCTION(BlueprintPure, Category = "Story Content")
	UObject* FindContentByID(FName ContentID) const;

	/** Authoritative first-match resolver shared by runtime clue logic and editor previews. */
	UFUNCTION(BlueprintPure, Category = "Story Content|Inference")
	UInferenceDefinition* FindInferenceForPair(FName FirstClueID, FName SecondClueID) const;

	UFUNCTION(BlueprintPure, Category = "Story Content")
	bool ContainsContent(const UObject* Content) const;

	bool ContainsContent(const FSoftObjectPath& ContentPath) const;
	bool ValidateDefinition(TArray<FText>& OutErrors) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
