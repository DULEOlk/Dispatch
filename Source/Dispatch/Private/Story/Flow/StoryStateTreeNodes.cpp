#include "Story/Flow/StoryStateTreeNodes.h"

#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "StateTreeExecutionContext.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"

namespace
{
AStoryDirector* GetDirector(FStateTreeExecutionContext& Context)
{
	return Cast<AStoryDirector>(Context.GetOwner());
}

bool CompareNumber(const int32 Left, const int32 Right, const EStoryNumberComparison Comparison)
{
	switch (Comparison)
	{
	case EStoryNumberComparison::Equal: return Left == Right;
	case EStoryNumberComparison::NotEqual: return Left != Right;
	case EStoryNumberComparison::Less: return Left < Right;
	case EStoryNumberComparison::LessOrEqual: return Left <= Right;
	case EStoryNumberComparison::Greater: return Left > Right;
	case EStoryNumberComparison::GreaterOrEqual: return Left >= Right;
	default: return false;
	}
}
}

EStateTreeRunStatus FStoryStateTreeSetTagTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!State || !Data.Tag.IsValid()) return EStateTreeRunStatus::Failed;
	if (Data.bAdd) State->AddTag(Data.Tag); else State->RemoveTag(Data.Tag);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSetValueTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!State || Data.Key.IsNone()) return EStateTreeRunStatus::Failed;
	if (Data.bAddToExisting) State->AddValue(Data.Key, Data.Value); else State->SetValue(Data.Key, Data.Value);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSendSignalTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	return Director && Director->SubmitStorySignal(Data.Signal) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeStartDayTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	return Director && Director->StartStoryDay(Data.Day) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeTryEndDayTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	return Director && Director->TryEndStoryDay() ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeCompleteDayTransitionTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	return Director && Director->CompleteStoryDayTransition() ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreePlaySoundTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || !Data.Sound) return EStateTreeRunStatus::Failed;

	switch (Data.LocationMode)
	{
	case EStorySoundLocationMode::TwoDimensional:
		UGameplayStatics::PlaySound2D(Director, Data.Sound, Data.Volume, Data.Pitch);
		break;
	case EStorySoundLocationMode::StoryDirector:
		UGameplayStatics::PlaySoundAtLocation(Director, Data.Sound, Director->GetActorLocation(), Data.Volume, Data.Pitch);
		break;
	case EStorySoundLocationMode::TargetActor:
		if (!Data.TargetActor) return EStateTreeRunStatus::Failed;
		UGameplayStatics::PlaySoundAtLocation(Director, Data.Sound, Data.TargetActor->GetActorLocation(), Data.Volume, Data.Pitch);
		break;
	case EStorySoundLocationMode::WorldLocation:
		UGameplayStatics::PlaySoundAtLocation(Director, Data.Sound, Data.WorldLocation, Data.Volume, Data.Pitch);
		break;
	default:
		return EStateTreeRunStatus::Failed;
	}
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSetActorEnabledTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Data.TargetActor) return EStateTreeRunStatus::Failed;
	Data.TargetActor->SetActorHiddenInGame(!Data.bVisible);
	Data.TargetActor->SetActorEnableCollision(Data.bCollisionEnabled);
	Data.TargetActor->SetActorTickEnabled(Data.bTickEnabled);
	return EStateTreeRunStatus::Succeeded;
}

bool FStoryStateTreeDayCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	return Director && Evaluate(Director->GetCurrentStoryDay());
}

bool FStoryStateTreeDayCondition::Evaluate(const int32 CurrentDay) const
{
	return CompareNumber(CurrentDay, ExpectedDay, Comparison);
}

bool FStoryStateTreeTagCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const bool bHasTag = State && State->HasTag(Tag);
	return bMustBePresent ? bHasTag : !bHasTag;
}

bool FStoryStateTreeValueCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	return State && !Key.IsNone() && CompareNumber(State->GetValue(Key), ExpectedValue, Comparison);
}

bool FStoryStateTreeNamedResultCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const bool bMatches = State && !Key.IsNone() && State->GetNamedResult(Key) == ExpectedResult;
	return bInvert ? !bMatches : bMatches;
}
