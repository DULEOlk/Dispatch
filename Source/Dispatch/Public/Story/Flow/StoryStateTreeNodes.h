#pragma once

#include "CoreMinimal.h"
#include "StateTreeConditionBase.h"
#include "StateTreeTaskBase.h"
#include "Items/NoticeBoard.h"
#include "Characters/NPCCharacter.h"
#include "NPC/NPCSceneTypes.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryStateTreeNodes.generated.h"

class AActor;
class UCommissionDefinition;
class UDialogueDefinition;
class UDayDefinition;
class USoundBase;
class ULetterDefinition;
class UStoryObjectiveDefinition;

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

USTRUCT()
struct DISPATCH_API FStoryStateTreeWaitTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0")) float Duration = 0.5f;
	float ElapsedTime = 0.0f;
};

USTRUCT(DisplayName = "Story: Wait")
struct DISPATCH_API FStoryStateTreeWaitTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeWaitTaskInstanceData;
	FStoryStateTreeWaitTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeWaitForSignalTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter") FGameplayTag Trigger;
	UPROPERTY(EditAnywhere, Category = "Filter") FName SourceID = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Filter") FName ContextName = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Filter") bool bMatchContextValue = false;
	UPROPERTY(EditAnywhere, Category = "Filter", meta = (EditCondition = "bMatchContextValue")) int32 ContextValue = 0;
	uint64 StartingSignalSerial = 0;
};

USTRUCT(DisplayName = "Story: Wait For Signal")
struct DISPATCH_API FStoryStateTreeWaitForSignalTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeWaitForSignalTaskInstanceData;
	FStoryStateTreeWaitForSignalTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;

	static bool Matches(const FStorySignal& Signal, const FInstanceDataType& Filter);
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
struct DISPATCH_API FStoryStateTreeRunObjectiveTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UStoryObjectiveDefinition> Objective = nullptr;

	uint64 StartingSignalSerial = 0;
	FName StartedObjectiveID = NAME_None;
};

USTRUCT(DisplayName = "Story: Run Objective")
struct DISPATCH_API FStoryStateTreeRunObjectiveTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeRunObjectiveTaskInstanceData;
	FStoryStateTreeRunObjectiveTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetObjectiveTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (MultiLine = "true"))
	FText Objective;
};

USTRUCT(DisplayName = "Story: Set Objective")
struct DISPATCH_API FStoryStateTreeSetObjectiveTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetObjectiveTaskInstanceData;
	FStoryStateTreeSetObjectiveTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeClearObjectiveTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(DisplayName = "Story: Clear Objective")
struct DISPATCH_API FStoryStateTreeClearObjectiveTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeClearObjectiveTaskInstanceData;
	FStoryStateTreeClearObjectiveTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeShowObjectiveMarkerTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter") FName TargetID = NAME_None;
};

USTRUCT(DisplayName = "Story: Show Objective Marker")
struct DISPATCH_API FStoryStateTreeShowObjectiveMarkerTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeShowObjectiveMarkerTaskInstanceData;
	FStoryStateTreeShowObjectiveMarkerTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeHideObjectiveMarkerTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(DisplayName = "Story: Hide Objective Marker")
struct DISPATCH_API FStoryStateTreeHideObjectiveMarkerTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeHideObjectiveMarkerTaskInstanceData;
	FStoryStateTreeHideObjectiveMarkerTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeShowDayCountdownTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(DisplayName = "Story: Show Day Countdown")
struct DISPATCH_API FStoryStateTreeShowDayCountdownTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeShowDayCountdownTaskInstanceData;
	FStoryStateTreeShowDayCountdownTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeHideDayCountdownTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(DisplayName = "Story: Hide Day Countdown")
struct DISPATCH_API FStoryStateTreeHideDayCountdownTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeHideDayCountdownTaskInstanceData;
	FStoryStateTreeHideDayCountdownTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetDayNightTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bIsDay = true;
};

USTRUCT(DisplayName = "Story: Set Day/Night")
struct DISPATCH_API FStoryStateTreeSetDayNightTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetDayNightTaskInstanceData;
	FStoryStateTreeSetDayNightTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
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
struct DISPATCH_API FStoryStateTreeShowTutorialTextTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (MultiLine = "true")) FText Text;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", AdvancedDisplay)) float DurationOverride = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (AdvancedDisplay)) bool bWaitForCompletion = true;
	int32 RequestHandle = INDEX_NONE;
};

USTRUCT(DisplayName = "Story: Show Tutorial Text")
struct DISPATCH_API FStoryStateTreeShowTutorialTextTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeShowTutorialTextTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeShowEventBannerTaskInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (MultiLine = "true")) FText Text;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Optional)) TObjectPtr<USoundBase> Sound = nullptr;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", AdvancedDisplay)) float DurationOverride = 0.0f;
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (AdvancedDisplay)) bool bWaitForCompletion = true;
	int32 RequestHandle = INDEX_NONE;
};

USTRUCT(DisplayName = "Story: Show Event Banner")
struct DISPATCH_API FStoryStateTreeShowEventBannerTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeShowEventBannerTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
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

USTRUCT()
struct DISPATCH_API FStoryStateTreeDeliverLetterTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<ULetterDefinition> Letter = nullptr;
};

USTRUCT(DisplayName = "Story: Deliver Letter")
struct DISPATCH_API FStoryStateTreeDeliverLetterTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeDeliverLetterTaskInstanceData;
	FStoryStateTreeDeliverLetterTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetNoticeQuestTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0", ClampMax = "2"))
	int32 SlotIndex = 0;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UCommissionDefinition> Commission = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	EQuestState State = EQuestState::Available;
};

USTRUCT(DisplayName = "Story: Set Notice Quest")
struct DISPATCH_API FStoryStateTreeSetNoticeQuestTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetNoticeQuestTaskInstanceData;
	FStoryStateTreeSetNoticeQuestTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreePublishWritingTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UDayDefinition> DayDefinition = nullptr;
};

USTRUCT(DisplayName = "Story: Begin Daily Writing")
struct DISPATCH_API FStoryStateTreePublishWritingTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreePublishWritingTaskInstanceData;
	FStoryStateTreePublishWritingTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeStartDialogueTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> TargetNPC = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UDialogueDefinition> Dialogue = nullptr;
};

USTRUCT(DisplayName = "Story: Start Dialogue")
struct DISPATCH_API FStoryStateTreeStartDialogueTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeStartDialogueTaskInstanceData;
	FStoryStateTreeStartDialogueTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeSetNPCBehaviorTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<AActor> TargetNPC = nullptr;

	UPROPERTY(EditAnywhere, Category = "Parameter")
	ENPCBehaviorMode BehaviorMode = ENPCBehaviorMode::FreeRoam;
};

USTRUCT(DisplayName = "Story: Set NPC Behavior")
struct DISPATCH_API FStoryStateTreeSetNPCBehaviorTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeSetNPCBehaviorTaskInstanceData;
	FStoryStateTreeSetNPCBehaviorTask() { bShouldCallTick = false; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreePlayNPCSceneTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parameter")
	FName SceneID = NAME_None;

	UPROPERTY(Transient)
	FName ActiveNPCID = NAME_None;
};

USTRUCT(DisplayName = "Story: Play NPC Scene")
struct DISPATCH_API FStoryStateTreePlayNPCSceneTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreePlayNPCSceneTaskInstanceData;
	FStoryStateTreePlayNPCSceneTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	EStateTreeRunStatus MapSceneStatus(ENPCSceneStatus Status) const;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeWaitForDialogueEndTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(DisplayName = "Story: Wait For Dialogue End")
struct DISPATCH_API FStoryStateTreeWaitForDialogueEndTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeWaitForDialogueEndTaskInstanceData;
	FStoryStateTreeWaitForDialogueEndTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeDayConditionInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition", meta = (ClampMin = "0")) int32 ExpectedDay = 1;
	UPROPERTY(EditAnywhere, Category = "Condition") EStoryNumberComparison Comparison = EStoryNumberComparison::Equal;
};

USTRUCT(DisplayName = "Story: Current Day")
struct DISPATCH_API FStoryStateTreeDayCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeDayConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
	bool Evaluate(int32 CurrentDay, const FInstanceDataType& Data) const;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeTagConditionInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition") FGameplayTag Tag;
	UPROPERTY(EditAnywhere, Category = "Condition") bool bMustBePresent = true;
};

USTRUCT(DisplayName = "Story: World Tag")
struct DISPATCH_API FStoryStateTreeTagCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeTagConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeValueConditionInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition") FName Key = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Condition") int32 ExpectedValue = 0;
	UPROPERTY(EditAnywhere, Category = "Condition") EStoryNumberComparison Comparison = EStoryNumberComparison::Equal;
};

USTRUCT(DisplayName = "Story: World Value")
struct DISPATCH_API FStoryStateTreeValueCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeValueConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

USTRUCT()
struct DISPATCH_API FStoryStateTreeNamedResultConditionInstanceData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Condition") FName Key = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Condition") FName ExpectedResult = NAME_None;
	UPROPERTY(EditAnywhere, Category = "Condition") bool bInvert = false;
};

USTRUCT(DisplayName = "Story: Named Result")
struct DISPATCH_API FStoryStateTreeNamedResultCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStoryStateTreeNamedResultConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
