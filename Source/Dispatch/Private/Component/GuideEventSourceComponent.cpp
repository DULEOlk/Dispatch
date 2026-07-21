#include "Component/GuideEventSourceComponent.h"

#include "Kismet/GameplayStatics.h"
#include "Story/StoryDirector.h"

UGuideEventSourceComponent::UGuideEventSourceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UGuideEventSourceComponent::TriggerGuideEvent(APlayerController* PlayerController)
{
	(void)PlayerController;
	if (bTriggerOnlyOnce && bHasTriggered)
	{
		return;
	}

	FGameplayTag EffectiveTrigger = Trigger;
	FName EffectiveSourceID = SourceID;
	if (!EffectiveTrigger.IsValid() && !EventID.IsNone())
	{
		EffectiveTrigger =
			FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.Comment"), false);
		if (EffectiveSourceID.IsNone())
		{
			EffectiveSourceID = EventID;
		}
	}
	if (!EffectiveTrigger.IsValid() || EffectiveSourceID.IsNone())
	{
		return;
	}

	AStoryDirector* Director = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(GetWorld(), AStoryDirector::StaticClass()));
	if (!Director)
	{
		return;
	}

	FStorySignal Signal;
	Signal.Trigger = EffectiveTrigger;
	Signal.SourceID = EffectiveSourceID;
	bHasTriggered = Director->SubmitStorySignal(Signal);
}
