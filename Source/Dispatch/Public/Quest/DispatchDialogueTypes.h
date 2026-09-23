#pragma once

#include "CoreMinimal.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCInfoComponent.h"
#include "GameplayTagContainer.h"
#include "DispatchDialogueTypes.generated.h"

class UCommissionDefinition;

UENUM(BlueprintType)
enum class EDialogueNodeType : uint8
{
	LineNode	UMETA(DisplayName = "Line (auto-advance)"),
	ClueNode	UMETA(DisplayName = "Clue (pause on clue)"),
	ChoiceNode	UMETA(DisplayName = "Choice (player picks)"),
	ExitNode	UMETA(DisplayName = "Exit (end dialogue)")
};

UENUM(BlueprintType)
enum class EConditionType : uint8
{
	HasClue,
	HasLead,
	HasWorldTag,
	CommissionState,
	TrustLevel,
	HasItem,
	NamedResult
};

UENUM(BlueprintType)
enum class EDialogueEffectType : uint8
{
	GrantClue,
	UnlockLead,
	SetStoryTag,
	SetNamedResult,
	OpenCommission,
	FinishDialogue
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDialogueEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	EDialogueEffectType Type = EDialogueEffectType::GrantClue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	FName TargetID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	FName ValueID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	FName CommissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	FGameplayTag StoryTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Effect")
	TObjectPtr<UCommissionDefinition> Commission = nullptr;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDialogueCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	EConditionType Type = EConditionType::HasClue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	FName TargetID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (EditCondition = "Type == EConditionType::HasLead"))
	FName CommissionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	int32 Threshold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	bool bInvert = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (EditCondition = "Type == EConditionType::TrustLevel"))
	ENPCTrustLevel RequiredTrust = ENPCTrustLevel::Stranger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (EditCondition = "Type == EConditionType::CommissionState"))
	ENPCCommissionState RequiredCommissionState = ENPCCommissionState::Available;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (EditCondition = "Type == EConditionType::NamedResult"))
	FName ExpectedResult = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDialogueChoiceOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	FName ChoiceID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice", meta = (MultiLine = "true"))
	FText ChoiceText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	FName NextNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice|Conditions")
	TArray<FDialogueCondition> Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice|Effects")
	TArray<FDialogueEffect> Effects;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FDialogueNodeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	EDialogueNodeType NodeType = EDialogueNodeType::LineNode;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FText SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (MultiLine = "true"))
	FText LineText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName NextNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Clue")
	TArray<FName> ClueIDs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice")
	TArray<FDialogueChoiceOption> Choices;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Exit")
	FGameplayTag ExitSignalTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Conditions")
	TArray<FDialogueCondition> EntryConditions;
};
