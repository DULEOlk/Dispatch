#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ReadableContentTypes.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct DISPATCH_API FClueDefinitionRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FName SubjectID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clue")
	FName CategoryID;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FReadableTextSegment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readable Text", meta = (MultiLine = "true"))
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readable Text|Clue")
	bool bIsClue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readable Text|Clue", meta = (EditCondition = "bIsClue"))
	FName ClueID;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FReadableDocumentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Readable Text")
	TArray<FReadableTextSegment> Segments;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FQuestContentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Notebook", meta = (MultiLine = "true"))
	FText QuestSummary;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText QuestMeta;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName DocumentID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Notebook")
	FText QuestLocation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestListIcon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestDetailImage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestMapImage;


	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Future")
	FName WritingRuleID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Future")
	FName DispatchRuleID;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FResolvedQuestContent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FName QuestID;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notebook", meta = (MultiLine = "true"))
	FText QuestSummary;

	UPROPERTY(BlueprintReadOnly, Category = "Quest", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText QuestMeta;

	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notebook")
	FText QuestLocation;

	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestListIcon;

	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestDetailImage;

	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestMapImage;

};

// ---- Report Writing DataTable Row Types ----

USTRUCT(BlueprintType)
struct DISPATCH_API FReportOptionRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report", meta = (MultiLine = "true"))
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report")
	TArray<FName> RequiredClueIDs;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FReportSectionRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report")
	FText Heading;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report")
	TArray<FName> OptionIDs;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FReportTemplateRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report")
	FName QuestID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report")
	FName ResultLetterID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Report")
	TArray<FName> SectionOrder;
};

