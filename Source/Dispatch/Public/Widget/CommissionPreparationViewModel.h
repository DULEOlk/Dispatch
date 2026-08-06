#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "UObject/Object.h"
#include "CommissionPreparationViewModel.generated.h"

UCLASS(BlueprintType)
class DISPATCH_API UCommissionPreparationViewModel : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Preparation")
	FCommissionPreparationRef Preparation;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Preparation")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Preparation")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Preparation")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Preparation")
	int32 AvailableCount = 0;

	void Initialize(const FCommissionPreparationViewData& ViewData);
};
