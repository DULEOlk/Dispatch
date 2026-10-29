#pragma once

#include "CoreMinimal.h"
#include "QuestTypes.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EQuestRuntimeState : uint8
{
	None,
	Available,
	Accepted,
	Sealed
};

UENUM(BlueprintType)
enum class EQuestNotebookStage : uint8
{
	Unspecified,
	Pending,
	Active,
	Completed
};

USTRUCT(BlueprintType)
struct DISPATCH_API FQuestWritingOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	FName OptionID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing", meta = (MultiLine = "true"))
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	TArray<FName> RequiredClueIDs;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FQuestWritingSection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	FName SectionID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	FText Heading;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	TArray<FQuestWritingOption> Options;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FQuestDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName QuestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText QuestTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	FName ResultLetterID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Writing")
	TArray<FQuestWritingSection> WritingSections;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FWrittenLetter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter")
	FName LetterID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter")
	FName SourceQuestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter", meta = (MultiLine = "true"))
	FText Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Letter")
	TArray<FName> UsedClueIDs;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FQuestInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName QuestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText QuestTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook", meta = (MultiLine = "true"))
	FText QuestSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest", meta = (MultiLine = "true"))
	FText QuestDescription;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest", meta = (MultiLine = "true"))
	FText QuestMeta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	FText QuestLocation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText QuestRequester;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText QuestReward;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	FText QuestSpecialRequirements;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	EQuestRuntimeState QuestState = EQuestRuntimeState::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	EQuestNotebookStage NotebookStage = EQuestNotebookStage::Unspecified;

    /** Display-only substate of Active; opening it never starts or settles a report. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest|Notebook", meta=(DisplayName="待听报告（进行中提示）"))
    bool bAwaitingReport = false;

	/** Display dates supplied by the caller; zero means not recorded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook", meta=(ClampMin="0"))
	int32 DispatchDay = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook", meta=(ClampMin="0"))
	int32 CompletedDay = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestListIcon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestDetailImage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestMapImage;

};
