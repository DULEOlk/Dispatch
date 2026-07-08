// Fill out your copyright notice in the Description page of Project Settings.

#include "Controller/DispatchPlayerController.h"

#include "Component/GuideEventSourceComponent.h"

void ADispatchPlayerController::NotifyGuideEventFromActor(AActor* SourceActor)
{
	if (!SourceActor)
	{
		return;
	}

	if (UGuideEventSourceComponent* GuideEventSource = SourceActor->FindComponentByClass<UGuideEventSourceComponent>())
	{
		GuideEventSource->TriggerGuideEvent(this);
	}
}