#include "Story/Navigation/StoryNavigationTargetComponent.h"

#include "Story/Navigation/StoryNavigationSubsystem.h"

UStoryNavigationTargetComponent::UStoryNavigationTargetComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UStoryNavigationTargetComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UWorld* World = GetWorld())
	{
		World->GetSubsystem<UStoryNavigationSubsystem>()->RegisterTarget(this);
	}
}

void UStoryNavigationTargetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetSubsystem<UStoryNavigationSubsystem>()->UnregisterTarget(this);
	}
	Super::EndPlay(EndPlayReason);
}
