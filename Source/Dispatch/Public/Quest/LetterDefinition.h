#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/Item.h"
#include "Story/Content/StoryContentDefinition.h"
#include "LetterDefinition.generated.h"

class UTexture2D;
class UClueDefinition;

USTRUCT(BlueprintType)
struct DISPATCH_API FLetterContentSegment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter", meta = (MultiLine = "true"))
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue")
	bool bIsClue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue", meta = (EditCondition = "bIsClue"))
	TSoftObjectPtr<UClueDefinition> Clue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Migration",
		meta = (EditCondition = "bIsClue", DeprecatedProperty, DeprecationMessage = "Use Clue. Kept as a serialized fallback until migration is complete."))
	FName ClueID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue", meta = (EditCondition = "bIsClue", MultiLine = "true"))
	FText WritingText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue", meta = (EditCondition = "bIsClue"))
	FName WritingSectionID;

	FName GetResolvedClueID() const;
};

UCLASS(BlueprintType)
class DISPATCH_API ULetterDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Letter")
	FName LetterID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Letter")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Letter")
	FText Sender;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Letter|Inventory")
	TObjectPtr<UTexture2D> InventoryIcon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Letter|Inventory", meta = (MultiLine = "true"))
	FText InventorySummary;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Letter")
	TArray<FLetterContentSegment> ContentSegments;

	UFUNCTION(BlueprintPure, Category = "Letter|Clue")
	bool FindClueSegment(FName ClueID, FLetterContentSegment& OutSegment) const;

	UFUNCTION(BlueprintPure, Category = "Letter")
	bool IsDefinitionValid() const;

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const override;
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const override;
	virtual void GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;

	UFUNCTION(BlueprintPure, Category = "Letter|Inventory")
	FDispatchItemInfo MakeInventoryItemInfo() const;
};
