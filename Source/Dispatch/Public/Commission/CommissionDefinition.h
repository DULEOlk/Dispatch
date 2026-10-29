#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "Engine/DataAsset.h"
#include "Quest/QuestTypes.h"
#include "Story/Content/StoryContentDefinition.h"
#include "CommissionDefinition.generated.h"

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionPresentation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation", meta = (MultiLine = "true"))
	FText Summary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation", meta = (MultiLine = "true"))
	FText Meta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation")
	FText Location;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation", meta = (DisplayName = "委托人"))
	FText Requester;

	/** Promised reward text for display; does not determine settlement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation", meta = (DisplayName = "报酬"))
	FText Reward;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation")
	TSoftObjectPtr<UTexture2D> ListIcon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation")
	TSoftObjectPtr<UTexture2D> DetailImage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Presentation")
	TSoftObjectPtr<UTexture2D> MapImage;

	bool HasAuthoredContent() const;
};

UCLASS(BlueprintType)
class DISPATCH_API UCommissionDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission")
	FName CommissionID = NAME_None;

	/** Authoritative authored display data. Runtime quest state is intentionally excluded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Presentation")
	FCommissionPresentation Presentation;

	/** Serialized migration fallback for existing assets. New authored content uses Presentation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Use Presentation. Runtime quest state does not belong in CommissionDefinition."))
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

	UFUNCTION(BlueprintPure, Category = "Commission|Presentation")
	FCommissionPresentation GetResolvedPresentation() const;

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const override;
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const override;
	virtual void GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;

	FCommissionRuleSetRow BuildRuleSet() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
