#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "Engine/DataAsset.h"
#include "Quest/QuestTypes.h"
#include "CommissionDefinition.generated.h"

UCLASS(BlueprintType)
class DISPATCH_API UCommissionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission")
	FName CommissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Display")
	FQuestInfo Display;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Dispatch", meta = (ClampMin = "3", ClampMax = "3"))
	int32 MaxPreparationSlots = 3;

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

	FCommissionRuleSetRow BuildRuleSet() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
