#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"

#include "NarrativeTypes.generated.h"

UENUM(BlueprintType)
enum class EStoryFactType : uint8
{
	LetterState,
	DialogueChoice,
	DialogueResult,
	ClueCollected,
	LeadUnlocked,
	CommissionState,
	CommissionOutcome,
	ItemDelivered,
	NPCState,
	NPCTrust,
	WritingOption,
	WritingCredibility,
	StoryTag,
	StoryValue,
	NodeCompleted,
	EpisodeExit,
	TriggerFired,
	TriggerEventReceived,
	/** Per-day sealed hidden-stance contribution; appended to preserve existing serialized values. */
	WritingStance
};

inline bool IsKnownStoryFactType(const EStoryFactType Type)
{
	return static_cast<uint8>(Type) <= static_cast<uint8>(EStoryFactType::WritingStance);
}

inline bool IsRuntimeOwnedStoryFactType(const EStoryFactType Type)
{
	return Type == EStoryFactType::NodeCompleted || Type == EStoryFactType::EpisodeExit
		|| Type == EStoryFactType::TriggerFired || Type == EStoryFactType::TriggerEventReceived;
}

UENUM(BlueprintType)
enum class EStoryFactValueType : uint8
{
	None,
	Boolean,
	Name,
	Integer
};

inline bool IsKnownStoryFactValueType(const EStoryFactValueType Type)
{
	return static_cast<uint8>(Type) <= static_cast<uint8>(EStoryFactValueType::Integer);
}

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryFactKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EStoryFactType Type = EStoryFactType::StoryTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ToolTip = "事实所属的内容 DA。配置 Catalog 的 Campaign 会检查类型和登记；不要填写旧数据表。"))
	TSoftObjectPtr<UObject> SourceAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UObject> SubjectAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName SubID = NAME_None;

	bool IsValid() const;
	bool operator==(const FStoryFactKey& Other) const;
	friend uint32 GetTypeHash(const FStoryFactKey& Key);
};

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryFactValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EStoryFactValueType ValueType = EStoryFactValueType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool BoolValue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName NameValue = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 IntegerValue = 0;

	static FStoryFactValue MakeBool(const bool Value)
	{
		FStoryFactValue FactValue;
		FactValue.ValueType = EStoryFactValueType::Boolean;
		FactValue.BoolValue = Value;
		return FactValue;
	}

	static FStoryFactValue MakeName(const FName Value)
	{
		FStoryFactValue FactValue;
		FactValue.ValueType = EStoryFactValueType::Name;
		FactValue.NameValue = Value;
		return FactValue;
	}

	static FStoryFactValue MakeInteger(const int32 Value)
	{
		FStoryFactValue FactValue;
		FactValue.ValueType = EStoryFactValueType::Integer;
		FactValue.IntegerValue = Value;
		return FactValue;
	}

	bool IsValid() const
	{
		return IsKnownStoryFactValueType(ValueType) && ValueType != EStoryFactValueType::None;
	}

	bool operator==(const FStoryFactValue& Other) const
	{
		if (ValueType != Other.ValueType)
		{
			return false;
		}

		switch (ValueType)
		{
		case EStoryFactValueType::Boolean:
			return BoolValue == Other.BoolValue;
		case EStoryFactValueType::Name:
			return NameValue == Other.NameValue;
		case EStoryFactValueType::Integer:
			return IntegerValue == Other.IntegerValue;
		case EStoryFactValueType::None:
		default:
			return true;
		}
	}
};

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryFactRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FStoryFactKey Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FStoryFactValue Value;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 DayNumber = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName SourceEpisodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName SourceNodeID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int64 Sequence = 0;

	bool IsValid() const
	{
		return Key.IsValid() && Value.IsValid();
	}
};

UENUM(BlueprintType)
enum class ENarrativeComparison : uint8
{
	Exists,
	NotExists,
	BoolEquals,
	NameEquals,
	IntegerEquals,
	IntegerGreater,
	IntegerGreaterOrEqual,
	IntegerLess,
	IntegerLessOrEqual
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FStoryFactKey Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ENarrativeComparison Comparison = ENarrativeComparison::Exists;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FStoryFactValue ExpectedValue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ToolTip = "反转有效比较。缺失或类型不匹配的值不会因取反而满足；判断未获得请使用 NotExists。"))
	bool bInvert = false;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeConditionSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ToolTip = "组内全部满足；多个组之间任一组满足。空组无条件满足。"))
	TArray<FNarrativeCondition> AllConditions;
};

UENUM(BlueprintType)
enum class ENarrativeEffectType : uint8
{
	SetFact,
	AddIntegerFact
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ENarrativeEffectType EffectType = ENarrativeEffectType::SetFact;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FStoryFactKey Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FStoryFactValue Value;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeTransitionDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName TransitionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText DisplayLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FNarrativeConditionSet> ConditionAlternatives;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName NextNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ToolTip = "数值越大越优先。同优先级按数组先后选择；建议为竞争分支设置不同优先级。"))
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ToolTip = "其他分支都不满足时选择。每个节点最多一个默认分支；默认分支不得填写条件。"))
	bool bDefault = false;
};

UENUM(BlueprintType)
enum class ENarrativeTriggerRepeat : uint8
{
	EveryEvent,
	OncePerDay,
	OncePerCampaign,
	OncePerInstance
};

/** An independent fact-triggered rule. Effects do not take over the active story node. */
USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeTriggerDefinition
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName RuleID;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "精确匹配事件事实的类型、来源 DA、关联 DA 与 SubID。")) FStoryFactKey EventKey;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ToolTip = "0 不限制；使用事件发生日，不消耗时间。")) int32 DayNumber = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FNarrativeConditionSet> ConditionAlternatives;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FNarrativeEffect> Effects;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) ENarrativeTriggerRepeat Repeat = ENarrativeTriggerRepeat::OncePerCampaign;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "同组只执行最高优先级规则；最高优先级并列时报错。不填组名则独立执行。")) FName ExclusiveGroup;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Priority = 0;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeTriggerEvent
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGuid EventID;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGuid InstanceID;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FStoryFactRecord Fact;
};

UENUM(BlueprintType)
enum class ENarrativeActionType : uint8
{
	None,
	PresentLetter,
	StartDialogue,
	OpenCommission,
	WaitForClue,
	OpenWriting,
	RequestScene,
	CompleteEpisode
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeActionDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ENarrativeActionType Type = ENarrativeActionType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "按动作选择正式 DA：信件、对话、委托、线索或日期。等待线索不等于发放线索。"))
	TSoftObjectPtr<UObject> ContentAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UObject> TargetAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ContextID = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeActionRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FGuid RequestID;

	UPROPERTY(BlueprintReadOnly)
	FName EpisodeID = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	FName NodeID = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	FNarrativeActionDefinition Action;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeActionResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	FGuid RequestID;

	UPROPERTY(BlueprintReadWrite)
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadWrite)
	TArray<FStoryFactRecord> ProducedFacts;

	UPROPERTY(BlueprintReadWrite)
	FName ErrorCode = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeNodeDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FNarrativeConditionSet> EntryConditionAlternatives;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FNarrativeEffect> EntryEffects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FNarrativeActionDefinition Action;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FNarrativeEffect> CompletionEffects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FNarrativeTransitionDefinition> Transitions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "入口条件不满足、动作失败或无匹配分支时进入的节点。留空会停止并报错。"))
	FName FailureNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "当前 Campaign 会话内成功完成一次后跳过动作和效果，重新判断后续分支。失败不算完成；不是每天一次。重新 StartCampaign 会重置会话。"))
	bool bRunOnce = false;
};

inline bool FStoryFactKey::IsValid() const
{
	return IsKnownStoryFactType(Type) && !SourceAsset.IsNull();
}

inline bool FStoryFactKey::operator==(const FStoryFactKey& Other) const
{
	return Type == Other.Type
		&& SourceAsset.ToSoftObjectPath() == Other.SourceAsset.ToSoftObjectPath()
		&& SubjectAsset.ToSoftObjectPath() == Other.SubjectAsset.ToSoftObjectPath()
		&& SubID == Other.SubID;
}

inline uint32 GetTypeHash(const FStoryFactKey& Key)
{
	uint32 Hash = GetTypeHash(Key.Type);
	Hash = HashCombine(Hash, GetTypeHash(Key.SourceAsset.ToSoftObjectPath()));
	Hash = HashCombine(Hash, GetTypeHash(Key.SubjectAsset.ToSoftObjectPath()));
	return HashCombine(Hash, GetTypeHash(Key.SubID));
}
