#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Quest/DispatchDialogueTypes.h"
#include "DialogueDefinition.generated.h"

USTRUCT(BlueprintType)
struct DISPATCH_API FDialogueNodeDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName NodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FDialogueNodeRow Node;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	TArray<FDialogueEffect> Effects;
};

UCLASS(BlueprintType)
class DISPATCH_API UDialogueDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName DialogueID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName StartNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FDialogueNodeDefinition> Nodes;

	const FDialogueNodeDefinition* FindNode(FName NodeID) const;

	UFUNCTION(BlueprintPure, Category = "Dialogue|Validation")
	bool ValidateDefinition(FString& OutError) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
