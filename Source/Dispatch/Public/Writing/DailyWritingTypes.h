#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "DailyWritingTypes.generated.h"

class UDayDefinition;
class UClueDefinition;

UENUM(BlueprintType)
enum class EWritingCredibilityGrade : uint8
{
	Unformed,
	Doubtful,
	Plausible,
	Strong
};

UENUM(BlueprintType)
enum class EWritingStance : uint8
{
	Neutral,
	Truthful,
	Cautious,
	Concealing,
	Official
};

USTRUCT(BlueprintType)
struct DISPATCH_API FWritingLeadRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FName CommissionID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FName LeadID = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FWritingCommissionOutcomeRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FName CommissionID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FName OutcomeID = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FWritingNamedResultRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FName Key = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FName Value = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDailyWritingCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") TArray<TSoftObjectPtr<UClueDefinition>> RequiredClues;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Use RequiredClues. Kept as a serialized fallback until migration is complete."))
	TArray<FName> RequiredClueIDs;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") TArray<FWritingLeadRequirement> RequiredLeads;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") TArray<FWritingCommissionOutcomeRequirement> RequiredCommissionOutcomes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") FGameplayTagContainer RequiredStoryTags;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing|Condition") TArray<FWritingNamedResultRequirement> RequiredNamedResults;

	bool HasRequirements() const
	{
		return !RequiredClues.IsEmpty() || !RequiredClueIDs.IsEmpty() || !RequiredLeads.IsEmpty()
			|| !RequiredCommissionOutcomes.IsEmpty() || !RequiredStoryTags.IsEmpty()
			|| !RequiredNamedResults.IsEmpty();
	}

	void GetResolvedRequiredClueIDs(TArray<FName>& OutClueIDs) const;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDailyWritingOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") FName OptionID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing", meta = (MultiLine = "true")) FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") bool bDefaultOption = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") FDailyWritingCondition Conditions;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") EWritingCredibilityGrade CredibilityGrade = EWritingCredibilityGrade::Unformed;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") EWritingStance HiddenStance = EWritingStance::Neutral;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") FGameplayTagContainer KeyEndingTags;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDailyWritingSection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") FName SectionID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") FText Heading;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") TArray<FDailyWritingOption> Options;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDailyWritingTemplate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Writing") TArray<FDailyWritingSection> Sections;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDailyWritingEndingContributions
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") int32 Truthful = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") int32 Cautious = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") int32 Concealing = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") int32 Official = 0;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FSubmittedDailyRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") TSoftObjectPtr<UDayDefinition> SourceDay;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") int32 Day = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") TMap<FName, FName> SelectedOptionIDs;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") EWritingCredibilityGrade CredibilityGrade = EWritingCredibilityGrade::Unformed;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") FDailyWritingEndingContributions Contributions;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") FGameplayTagContainer KeyEndingTags;
};
