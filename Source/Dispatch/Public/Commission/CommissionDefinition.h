#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "Engine/DataAsset.h"
#include "Quest/QuestTypes.h"
#include "Story/Content/StoryContentDefinition.h"
#include "CommissionDefinition.generated.h"

UCLASS(BlueprintType)
class DISPATCH_API UCommissionDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission")
	FName CommissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Display")
	FQuestInfo Display;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Display", meta = (MultiLine = "true", DisplayName = "特殊要求"))
	FText SpecialRequirements;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Dispatch", meta = (ClampMin = "3", ClampMax = "3"))
	int32 MaxPreparationSlots = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lifecycle", meta = (ClampMin = "1"))
	int32 ExecutionDays = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lifecycle", meta = (ClampMin = "1"))
	int32 EarliestDispatchDay = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lifecycle")
	ECommissionFinalDayPolicy FinalDayPolicy = ECommissionFinalDayPolicy::RejectDispatch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Dispatch")
	TArray<ECommissionPreparationType> AllowedPreparationTypes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Dispatch")
	FText DefaultPreviewReactionText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lead")
	TArray<FCommissionLeadDefinition> Leads;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Outcome")
	FName DefaultOutcomeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Outcome")
	TArray<FCommissionBranchRule> Branches;

	UFUNCTION(BlueprintPure, Category = "Commission|Validation")
	bool ValidateDefinition(FString& OutError) const;

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const override;
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;

	FCommissionRuleSetRow BuildRuleSet() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
