#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Story/Content/StoryContentDefinition.h"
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
class DISPATCH_API UDialogueDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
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

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const override;
	virtual void GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
