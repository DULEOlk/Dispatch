#include "Story/StoryEventBase.h"

#include "Story/StoryDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryEvent, Log, All);

AStoryEventBase::AStoryEventBase()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);
}

void AStoryEventBase::InitializeStoryEvent(AStoryDirector* InStoryDirector, const FName InEventID)
{
	StoryDirector = InStoryDirector;
	StoryEventID = InEventID;
}

bool AStoryEventBase::CanStartStoryEvent_Implementation() const
{
	return true;
}

void AStoryEventBase::StartStoryEvent_Implementation()
{
	UE_LOG(LogStoryEvent, Warning, TEXT("Story event '%s' has no StartStoryEvent implementation."), *GetNameSafe(this));
}

void AStoryEventBase::CompleteStoryEvent()
{
	if (IsValid(StoryDirector))
	{
		StoryDirector->NotifyStoryEventCompleted(this);
	}

	Destroy();
}

FName AStoryEventBase::GetStoryEventID() const
{
	return StoryEventID;
}

AStoryDirector* AStoryEventBase::GetStoryDirector() const
{
	return StoryDirector;
}
