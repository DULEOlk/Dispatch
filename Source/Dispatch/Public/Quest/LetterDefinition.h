#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/Item.h"
#include "LetterDefinition.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct DISPATCH_API FLetterContentSegment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter", meta = (MultiLine = "true"))
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue")
	bool bIsClue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue", meta = (EditCondition = "bIsClue"))
	FName ClueID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue", meta = (EditCondition = "bIsClue", MultiLine = "true"))
	FText WritingText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter|Clue", meta = (EditCondition = "bIsClue"))
	FName WritingSectionID;
};

UCLASS(BlueprintType)
class DISPATCH_API ULetterDefinition : public UPrimaryDataAsset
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

	UFUNCTION(BlueprintPure, Category = "Letter|Inventory")
	FDispatchItemInfo MakeInventoryItemInfo() const;
};
