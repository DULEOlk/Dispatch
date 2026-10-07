#pragma once

#include "CoreMinimal.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Quest/ReadableContentTypes.h"
#include "CommissionTypes.generated.h"

class ANPCCharacter;
class UTexture2D;
class UCommissionDefinition;
class UDialogueDefinition;
class ULetterDefinition;
class UClueDefinition;

UENUM(BlueprintType)
enum class ENPCCommissionState : uint8
{
	Available,
	Busy,
	OnCommission,
	Resting,
	Injured
};

UENUM(BlueprintType)
enum class ECommissionPreparationType : uint8
{
	Item,
	Clue,
	Evidence
};

UENUM(BlueprintType)
enum class ECommissionResultGrade : uint8
{
	Excellent,
	Success,
	Partial,
	Failure
};

UENUM(BlueprintType)
enum class ECommissionFinalDayPolicy : uint8
{
	RejectDispatch,
	KeepUnresolved
};

UENUM(BlueprintType)
enum class ECommissionInstanceState : uint8
{
	Draft,
	Active,
	ReadyToResolve,
	Resolved,
	Cancelled,
	Reporting
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionLeadDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lead")
	FName LeadID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lead")
	FName FirstClueID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lead")
	FName SecondClueID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lead", meta = (MultiLine = "true"))
	FText MarginNote;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Lead", meta = (MultiLine = "true"))
	FText InvestigationText;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionPreparationRef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Preparation")
	ECommissionPreparationType Type = ECommissionPreparationType::Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Preparation")
	FName ContentID = NAME_None;

	bool IsValid() const { return !ContentID.IsNone(); }

	bool operator==(const FCommissionPreparationRef& Other) const
	{
		return Type == Other.Type && ContentID == Other.ContentID;
	}
};

FORCEINLINE uint32 GetTypeHash(const FCommissionPreparationRef& Ref)
{
	return HashCombine(GetTypeHash(static_cast<uint8>(Ref.Type)), GetTypeHash(Ref.ContentID));
}

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionItemAmount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Item")
	FName ItemID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Item", meta = (ClampMin = "1"))
	int32 Count = 1;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionNamedResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Story")
	FName Key = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Story")
	FName Value = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionBranchConditions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC")
	TArray<FName> AllowedNPCIDs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC")
	TArray<FName> ForbiddenNPCIDs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC")
	FGameplayTagContainer RequiredNPCTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC")
	FGameplayTagContainer ForbiddenNPCTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|Preparation")
	TArray<FCommissionPreparationRef> RequiredPreparations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|Preparation")
	TArray<FCommissionPreparationRef> AnyPreparations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|Preparation")
	TArray<FCommissionPreparationRef> ForbiddenPreparations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|World")
	TArray<FName> RequiredClueIDs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|World")
	TArray<FName> RequiredLeadIDs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|World")
	FGameplayTagContainer RequiredWorldTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|World")
	FGameplayTagContainer ForbiddenWorldTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC")
	bool bUseMinimumTrustLevel = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC", meta = (EditCondition = "bUseMinimumTrustLevel"))
	ENPCTrustLevel MinimumTrustLevel = ENPCTrustLevel::Stranger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC")
	bool bUseRequiredBodyState = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Conditions|NPC", meta = (EditCondition = "bUseRequiredBodyState"))
	ENPCBodyState RequiredBodyState = ENPCBodyState::Healthy;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionOutcome
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome")
	FName OutcomeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome")
	ECommissionResultGrade ResultGrade = ECommissionResultGrade::Failure;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome")
	FText ResultTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome", meta = (MultiLine = "true"))
	FText ResultSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Presentation")
	TSoftObjectPtr<UDialogueDefinition> ReturnDialogueReference;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Use ReturnDialogueReference. Kept as a serialized fallback until migration is complete."))
	TObjectPtr<UDialogueDefinition> ReturnDialogue = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Presentation")
	TSoftObjectPtr<ULetterDefinition> ResultLetterReference;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Use ResultLetterReference. Kept as a serialized fallback until migration is complete."))
	TObjectPtr<ULetterDefinition> ResultLetter = nullptr;

	UDialogueDefinition* LoadResolvedReturnDialogue() const;
	ULetterDefinition* LoadResolvedResultLetter() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Presentation",
		meta = (DeprecatedProperty, DeprecationMessage = "Legacy dialogue DataTable ID. Use ReturnDialogue."))
	FName ReturnDialogueTreeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Presentation",
		meta = (DeprecatedProperty, DeprecationMessage = "Legacy letter ID. Use ResultLetter."))
	FName ResultLetterID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Presentation")
	FName FollowUpSceneID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Inventory")
	TArray<FCommissionItemAmount> GrantedItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Inventory")
	TArray<FCommissionItemAmount> ConsumedItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Clue")
	TArray<TSoftObjectPtr<UClueDefinition>> GrantedClues;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Migration",
		meta = (DeprecatedProperty, DeprecationMessage = "Use GrantedClues. Kept as a serialized fallback until migration is complete."))
	TArray<FName> GrantedClueIDs;

	void GetResolvedGrantedClueIDs(TArray<FName>& OutClueIDs) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Story")
	TArray<FCommissionNamedResult> NamedResults;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|Story")
	FGameplayTagContainer StorySignalTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|NPC")
	bool bSetNPCBodyState = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|NPC", meta = (EditCondition = "bSetNPCBodyState"))
	ENPCBodyState ResultNPCBodyState = ENPCBodyState::Healthy;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|NPC")
	bool bSetNPCCommissionState = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome|NPC", meta = (EditCondition = "bSetNPCCommissionState"))
	ENPCCommissionState ResultNPCCommissionState = ENPCCommissionState::Available;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionBranchRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Branch")
	FName OutcomeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Branch")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Branch")
	FCommissionBranchConditions Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Branch", meta = (MultiLine = "true"))
	FText PreviewReactionText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Branch")
	FCommissionOutcome Outcome;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionRuleSetRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission")
	FName QuestID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Lifecycle", meta = (ClampMin = "1"))
	int32 ExecutionDays = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Lifecycle", meta = (ClampMin = "1"))
	int32 EarliestDispatchDay = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Lifecycle")
	ECommissionFinalDayPolicy FinalDayPolicy = ECommissionFinalDayPolicy::RejectDispatch;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission", meta = (ClampMin = "3", ClampMax = "3"))
	int32 MaxPreparationSlots = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Preparation")
	TArray<ECommissionPreparationType> AllowedPreparationTypes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Outcome")
	FName DefaultOutcomeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Preview", meta = (MultiLine = "true"))
	FText DefaultPreviewReactionText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Branches")
	TArray<FCommissionBranchRule> Branches;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FResolvedCommissionDefinition
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	FName CommissionID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	FName RuleSetID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	TObjectPtr<UCommissionDefinition> Definition = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	FResolvedQuestContent QuestContent;

	UPROPERTY(BlueprintReadOnly, Category = "Commission")
	FCommissionRuleSetRow RuleSet;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionEvaluationContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") FName CommissionID = NAME_None;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") FName NPCID = NAME_None;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") FGameplayTagContainer NPCTags;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") ENPCTrustLevel TrustLevel = ENPCTrustLevel::Stranger;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") ENPCBodyState BodyState = ENPCBodyState::Healthy;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") TArray<FCommissionPreparationRef> Preparations;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") TSet<FName> ClueIDs;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") TSet<FName> LeadIDs;
	UPROPERTY(BlueprintReadWrite, Category = "Commission|Evaluation") FGameplayTagContainer WorldTags;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionEvaluation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Evaluation") bool bSuccess = false;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Evaluation") FName OutcomeID = NAME_None;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Evaluation") int32 MatchedBranchIndex = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Evaluation") FText PreviewReactionText;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Evaluation") FCommissionOutcome Outcome;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Evaluation") FText ErrorText;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionPreparationViewData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Preparation", meta = (DisplayName = "类型与内容 ID"))
	FCommissionPreparationRef Preparation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Preparation", meta = (DisplayName = "显示名称"))
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Preparation", meta = (DisplayName = "说明", MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Preparation", meta = (DisplayName = "图标（可选）"))
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Preparation", meta = (DisplayName = "可用数量"))
	int32 AvailableCount = 0;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionDraft
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Draft") FName CommissionID = NAME_None;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Draft") TObjectPtr<UCommissionDefinition> Definition = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Draft") FName NPCID = NAME_None;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Commission|Draft") TWeakObjectPtr<ANPCCharacter> TargetNPC;
	UPROPERTY(BlueprintReadOnly, Category = "Commission|Draft") TArray<FCommissionPreparationRef> Preparations;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionInstance
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FGuid InstanceID;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FName CommissionID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FName RuleSetID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") TObjectPtr<UCommissionDefinition> Definition = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FName NPCID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") TArray<FCommissionPreparationRef> Preparations;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") int32 DispatchDay = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") int32 DueDay = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") int32 ExecutionDays = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") bool bRemainUnresolvedAtCampaignEnd = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FName ResolvedOutcomeID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") int32 MatchedBranchIndex = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FCommissionEvaluationContext DepartureContext;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") FCommissionOutcome LockedOutcome;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") ECommissionInstanceState State = ECommissionInstanceState::Draft;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") bool bPhysicalReturnApplied = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") bool bOutcomeEffectsApplied = false;
	/** Runtime ordering only; not elapsed time or an authored property. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission|Instance") int64 StateChangeSerial = 0;
};
