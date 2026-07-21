#include "DayNight/ADayNightManager.h"

#include "Components/SceneComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogDayNightManager, Log, All);

ADayNightManager::ADayNightManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ADayNightManager::BeginPlay()
{
	Super::BeginPlay();
	SetDayNight(bIsDay);
}

void ADayNightManager::SetDayNight(const bool bNewIsDay)
{
	bIsDay = bNewIsDay;
	SetActorGroupVisible(DayActors, bIsDay);
	SetActorGroupVisible(NightActors, !bIsDay);
	OnDayNightChanged.Broadcast(bIsDay);
	UE_LOG(
		LogDayNightManager,
		Log,
		TEXT("Environment switched to %s."),
		bIsDay ? TEXT("day") : TEXT("night"));
}

void ADayNightManager::SetActorGroupVisible(
	const TArray<TObjectPtr<AActor>>& Actors,
	const bool bVisible) const
{
	for (AActor* Actor : Actors)
	{
		SetActorVisible(Actor, bVisible);
	}
}

void ADayNightManager::SetActorVisible(AActor* Actor, const bool bVisible)
{
	if (!Actor)
	{
		return;
	}
	Actor->SetActorHiddenInGame(!bVisible);
	TArray<USceneComponent*> SceneComponents;
	Actor->GetComponents(SceneComponents);
	for (USceneComponent* SceneComponent : SceneComponents)
	{
		if (SceneComponent)
		{
			SceneComponent->SetVisibility(bVisible, true);
			SceneComponent->SetHiddenInGame(!bVisible, true);
		}
	}
}
