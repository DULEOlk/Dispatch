// Fill out your copyright notice in the Description page of Project Settings.

#include "Component/GuideEventSourceComponent.h"

#include "Component/GuideCommentSystemComponent.h"
#include "GameFramework/PlayerController.h"

UGuideEventSourceComponent::UGuideEventSourceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UGuideEventSourceComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UGuideEventSourceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UGuideEventSourceComponent::TriggerGuideEvent(APlayerController* PlayerController)
{
	if (EventID.IsNone())
	{
		return;
	}

	if (bTriggerOnlyOnce && bHasTriggered)
	{
		return;
	}

	if (!PlayerController)
	{
		return;
	}

	if (UGuideCommentSystemComponent* GuideCommentSystem = PlayerController->FindComponentByClass<UGuideCommentSystemComponent>())
	{
		GuideCommentSystem->HandleGuideEvent(EventID);
	}

	bHasTriggered = true;
}