#pragma once

#include "CoreMinimal.h"
#include "StateTreeConditionBase.h"
#include "StateTreeTaskBase.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryStateTreeNodes.generated.h"

class AActor;
class USoundBase;

UENUM(BlueprintType)
enum class EStoryNumberComparison : uint8
{
	Equal,
	NotEqual,
	Less,
	LessOrEqual,
	Greater,
	GreaterOrEqual
};

UENUM(BlueprintType)
enum class EStorySoundLocationMode : uint8
{
	TwoDimensional UMETA(DisplayName = "2D / Global"),
	StoryDirector UMETA(DisplayName = "Story Director Location"),
	TargetActor UMETA(DisplayName = "Target Actor Location"),
	WorldLocation UMETA(DisplayName = "World Location")
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetTagTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter") FGameplayTag Tag;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bAdd = true;
};

USTRUCT(DisplayName = "Story: Set World Tag")
struct DISPATCH_API FStoryStateTreeSetTagTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetTagTaskInstanceData;
	FStoryStateTreeSetTagTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetValueTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter") FName Key = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Parameter") int32 Value = 0;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bAddToExisting = false;
};

USTRUCT(DisplayName = "Story: Set World Value")
struct DISPATCH_API FStoryStateTreeSetValueTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetValueTaskInstanceData;
	FStoryStateTreeSetValueTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSendSignalTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter") FStorySignal Signal;
};

USTRUCT(DisplayName = "Story: Send Signal")
struct DISPATCH_API FStoryStateTreeSendSignalTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSendSignalTaskInstanceData;
	FStoryStateTreeSendSignalTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeStartDayTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "1")) int32 Day = 1;
};

USTRUCT(DisplayName = "Story: Start Day")
struct DISPATCH_API FStoryStateTreeStartDayTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeStartDayTaskInstanceData;
	FStoryStateTreeStartDayTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(DisplayName = "Story: Request End Day")
struct DISPATCH_API FStoryStateTreeTryEndDayTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	FStoryStateTreeTryEndDayTask() { bShouldCallTick = false; }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(DisplayName = "Story: Complete Day Transition")
struct DISPATCH_API FStoryStateTreeCompleteDayTransitionTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	FStoryStateTreeCompleteDayTransitionTask() { bShouldCallTick = false; }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreePlaySoundTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter") TObjectPtr<USoundBase> Sound = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") EStorySoundLocationMode LocationMode = EStorySoundLocationMode::TwoDimensional;
	UPROPERTY(EditAnywhere, Category = "Input", meta = (Optional)) TObjectPtr<AActor> TargetActor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") FVector WorldLocation = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0")) float Volume = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.01")) float Pitch = 1.0f;
};

USTRUCT(DisplayName = "Story: Play Sound")
struct DISPATCH_API FStoryStateTreePlaySoundTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreePlaySoundTaskInstanceData;
	FStoryStateTreePlaySoundTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetActorEnabledTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Input") TObjectPtr<AActor> TargetActor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bVisible = true;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bCollisionEnabled = true;
	UPROPERTY(EditAnywhere, Category = "Parameter") bool bTickEnabled = true;
};

USTRUCT(DisplayName = "Story: Set Actor Enabled")
struct DISPATCH_API FStoryStateTreeSetActorEnabledTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetActorEnabledTaskInstanceData;
	FStoryStateTreeSetActorEnabledTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT(DisplayName = "Story: Current Day")
struct DISPATCH_API FStoryStateTreeDayCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition", meta = (ClampMin = "1")) int32 ExpectedDay = 1;
	UPROPERTY(EditAnywhere, Category = "Condition") EStoryNumberComparison Comparison = EStoryNumberComparison::Equal;
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
	bool Evaluate(int32 CurrentDay) const;
};

USTRUCT(DisplayName = "Story: World Tag")
struct DISPATCH_API FStoryStateTreeTagCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition") FGameplayTag Tag;
	UPROPERTY(EditAnywhere, Category = "Condition") bool bMustBePresent = true;
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT(DisplayName = "Story: World Value")
struct DISPATCH_API FStoryStateTreeValueCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition") FName Key = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Condition") int32 ExpectedValue = 0;
	UPROPERTY(EditAnywhere, Category = "Condition") EStoryNumberComparison Comparison = EStoryNumberComparison::Equal;
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT(DisplayName = "Story: Named Result")
struct DISPATCH_API FStoryStateTreeNamedResultCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition") FName Key = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Condition") FName ExpectedResult = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Condition") bool bInvert = false;
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
