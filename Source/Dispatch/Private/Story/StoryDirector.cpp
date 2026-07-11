#include "Story/StoryDirector.h"

#include "Engine/World.h"
#include "Story/StoryEventBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryDirector, Log, All);

AStoryDirector::AStoryDirector()
{
	PrimaryActorTick.bCanEverTick = false;
}

bool AStoryDirector::TryStartStoryEvent(const FName EventID)
{
	if (EventID.IsNone())
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: EventID is None."));
		return false;
	}

	const FStoryEventDefinition* Definition = FindStoryEventDefinition(EventID);
	if (!Definition)
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: no definition for EventID '%s'."), *EventID.ToString());
		return false;
	}

	if (!Definition->EventClass)
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: EventID '%s' has no EventClass."), *EventID.ToString());
		return false;
	}

	if (Definition->bRunOnce && IsStoryEventCompleted(EventID))
	{
		return false;
	}

	if (TWeakObjectPtr<AStoryEventBase>* RunningEvent = RunningStoryEvents.Find(EventID))
	{
		if (RunningEvent->IsValid())
		{
			return false;
		}

		RunningStoryEvents.Remove(EventID);
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: no valid World for EventID '%s'."), *EventID.ToString());
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AStoryEventBase* StoryEvent = World->SpawnActor<AStoryEventBase>(
		Definition->EventClass,
		GetActorTransform(),
		SpawnParameters);
	if (!IsValid(StoryEvent))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: could not spawn EventID '%s'."), *EventID.ToString());
		return false;
	}

	StoryEvent->InitializeStoryEvent(this, EventID);
	if (!StoryEvent->CanStartStoryEvent())
	{
		StoryEvent->Destroy();
		return false;
	}

	// 蓝图条件检查可能主动销毁事件，避免继续操作失效实例。
	if (!IsValid(StoryEvent))
	{
		return false;
	}

	RunningStoryEvents.Add(EventID, StoryEvent);
	StoryEvent->StartStoryEvent();
	return true;
}

bool AStoryDirector::IsStoryEventCompleted(const FName EventID) const
{
	return CompletedStoryEventIDs.Contains(EventID);
}

void AStoryDirector::MarkStoryEventCompleted(const FName EventID)
{
	if (!EventID.IsNone())
	{
		CompletedStoryEventIDs.AddUnique(EventID);
	}
}

void AStoryDirector::NotifyStoryEventCompleted(AStoryEventBase* CompletedEvent)
{
	if (!IsValid(CompletedEvent))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("NotifyStoryEventCompleted ignored an invalid completed event."));
		return;
	}

	const FName EventID = CompletedEvent->GetStoryEventID();
	const FStoryEventDefinition* Definition = FindStoryEventDefinition(EventID);
	if (Definition && Definition->bRunOnce)
	{
		CompletedStoryEventIDs.AddUnique(EventID);
	}

	RunningStoryEvents.Remove(EventID);
	UE_LOG(LogStoryDirector, Log, TEXT("Story event '%s' completed."), *EventID.ToString());
}

const FStoryEventDefinition* AStoryDirector::FindStoryEventDefinition(const FName EventID) const
{
	return StoryEventDefinitions.FindByPredicate([EventID](const FStoryEventDefinition& Definition)
	{
		return Definition.EventID == EventID;
	});
}
