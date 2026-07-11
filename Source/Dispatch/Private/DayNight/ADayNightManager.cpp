// Fill out your copyright notice in the Description page of Project Settings.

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

void ADayNightManager::SetDayNight(bool bNewIsDay)
{
	bIsDay = bNewIsDay;

	SetActorGroupVisible(DayActors, bIsDay);
	SetActorGroupVisible(NightActors, !bIsDay);

	OnDayNightChanged.Broadcast(CurrentDay, bIsDay);

	UE_LOG(LogDayNightManager, Log, TEXT("Switched to %s. CurrentDay=%d"), bIsDay ? TEXT("Day") : TEXT("Night"), CurrentDay);
}

void ADayNightManager::EndCurrentDay()
{
	SetDayNight(false);
}

void ADayNightManager::StartNextDay()
{
	++CurrentDay;
	SetDayNight(true);
}

FText ADayNightManager::GetCurrentDayText() const
{
	return FText::AsNumber(CurrentDay);
}

FText ADayNightManager::GetTimeOfDayText() const
{
	return bIsDay
		? NSLOCTEXT("DispatchDayNight", "Day", "白天")
		: NSLOCTEXT("DispatchDayNight", "Night", "黑夜");
}

void ADayNightManager::SetActorGroupVisible(const TArray<TObjectPtr<AActor>>& Actors, bool bVisible) const
{
	for (AActor* Actor : Actors)
	{
		SetActorVisible(Actor, bVisible);
	}
}

void ADayNightManager::SetActorVisible(AActor* Actor, bool bVisible)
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
		if (!SceneComponent)
		{
			continue;
		}

		SceneComponent->SetVisibility(bVisible, true);
		SceneComponent->SetHiddenInGame(!bVisible, true);
	}
}
