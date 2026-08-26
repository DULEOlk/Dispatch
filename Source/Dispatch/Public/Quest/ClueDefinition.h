#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Quest/ReadableContentTypes.h"
#include "Story/Content/StoryContentDefinition.h"
#include "ClueDefinition.generated.h"

class UTexture2D;

UCLASS(BlueprintType)
class DISPATCH_API UClueDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FName ClueID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	TSoftObjectPtr<UTexture2D> EvidenceImage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FName SubjectID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FName CategoryID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue|Source")
	FName DefaultSourceID = NAME_None;

	UFUNCTION(BlueprintPure, Category = "Clue")
	FClueDefinitionRow MakeLegacyRow() const;

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;
};
