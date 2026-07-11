#pragma once

#include "CoreMinimal.h"
#include "Story/StoryEventBase.h"
#include "StoryEventTestActor.generated.h"

UCLASS()
class DISPATCH_API AStoryEventTestActor : public AStoryEventBase
{
	GENERATED_BODY()

public:
	static int32 StartCallCount;
	static TWeakObjectPtr<AStoryEventTestActor> LastStartedEvent;

	static void ResetTestState();

	virtual void StartStoryEvent_Implementation() override;
};

UCLASS()
class DISPATCH_API AStoryEventRejectingTestActor : public AStoryEventBase
{
	GENERATED_BODY()

public:
	static TWeakObjectPtr<AStoryEventRejectingTestActor> LastCheckedEvent;

	static void ResetTestState();

	virtual bool CanStartStoryEvent_Implementation() const override;
};

UCLASS()
class DISPATCH_API AStoryEventDefaultTestActor : public AStoryEventBase
{
	GENERATED_BODY()
};
