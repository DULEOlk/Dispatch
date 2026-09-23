#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Story/Content/StoryContentDefinition.h"
#include "Story/State/StoryStateTypes.h"
#include "Writing/DailyWritingTypes.h"
#include "StoryRuleTypes.generated.h"

class AStoryEventBase;
class UCommissionDefinition;
class UTexture2D;

UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced)
class DISPATCH_API UStoryConditionBase : public UObject
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintNativeEvent, Category = "Story") bool Matches(const FStoryEvaluationContext& Context) const;
	virtual bool Matches_Implementation(const FStoryEvaluationContext& Context) const { return true; }
};

UCLASS(BlueprintType, EditInlineNew)
class DISPATCH_API UStoryDayCondition : public UStoryConditionBase
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story") int32 ExpectedDay = 1;
	virtual bool Matches_Implementation(const FStoryEvaluationContext& Context) const override { return Context.CurrentDay == ExpectedDay; }
};

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryConditionList
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story") EStoryConditionMatchMode MatchMode = EStoryConditionMatchMode::MatchAll;
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite, Category = "Story") TArray<TObjectPtr<UStoryConditionBase>> Conditions;
	bool Matches(const FStoryEvaluationContext& Context) const;
};

UCLASS(BlueprintType)
class DISPATCH_API UStoryEventRuleAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") FName EventID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") FGameplayTag Trigger;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") FName SourceID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") int32 Priority = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") bool bRunOnce = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") bool bBlocking = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") FStoryConditionList Conditions;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story") TSoftClassPtr<AStoryEventBase> EventClass;
	bool Matches(const FStoryEvaluationContext& Context) const;
};

UCLASS(BlueprintType)
class DISPATCH_API UDayDefinition : public UDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day") int32 DayNumber = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day") FText DayTitle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day") int32 RequiredWorkCount = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day") TArray<TSoftObjectPtr<UStoryEventRuleAsset>> AvailableEvents;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Notebook") FText NotebookLocation;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Notebook") TObjectPtr<UTexture2D> NotebookImage = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Notebook", meta = (MultiLine = "true")) FText NotebookMarginNote;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Notebook") TArray<TSoftObjectPtr<UCommissionDefinition>> NotebookCommissionReferences;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Use NotebookCommissionReferences. Kept as a serialized fallback until migration is complete."))
	TArray<TObjectPtr<UCommissionDefinition>> NotebookCommissions;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Writing") FDailyWritingTemplate DailyWriting;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Day|Writing|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Temporary migration escape hatch. Configure exactly three writing sections, then disable this."))
	bool bAllowLegacyDayWithoutWriting = true;
	bool ValidateDefinition(TArray<FText>& OutErrors) const;
	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const override;
	void GetResolvedNotebookCommissions(TArray<UCommissionDefinition*>& OutCommissions) const;
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const override;
	virtual void GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
