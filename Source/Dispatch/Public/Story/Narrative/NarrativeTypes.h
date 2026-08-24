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
	EpisodeExit
};

inline bool IsKnownStoryFactType(const EStoryFactType Type)
{
	return static_cast<uint8>(Type) <= static_cast<uint8>(EStoryFactType::EpisodeExit);
}

inline bool IsRuntimeOwnedStoryFactType(const EStoryFactType Type)
{
	return Type == EStoryFactType::NodeCompleted || Type == EStoryFactType::EpisodeExit;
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bInvert = false;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeConditionSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bDefault = false;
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FailureNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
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
