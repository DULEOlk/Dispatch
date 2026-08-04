#pragma once

#include "CoreMinimal.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Engine/DataTable.h"
#include "NPCInteractionTypes.generated.h"

UENUM(BlueprintType)
enum class ENPCInteractionActionType : uint8
{
	StartDialogue,
	OpenNPCInfo,
	OpenCommission,
	Exit
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCInteractionOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	FName OptionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	FText OptionText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	ENPCInteractionActionType ActionType = ENPCInteractionActionType::StartDialogue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (EditCondition = "ActionType == ENPCInteractionActionType::StartDialogue"))
	FName DialogueTreeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	TArray<FDialogueCondition> Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	bool bReturnToMenu = true;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCInteractionSetRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	TArray<FNPCInteractionOption> Options;
};
