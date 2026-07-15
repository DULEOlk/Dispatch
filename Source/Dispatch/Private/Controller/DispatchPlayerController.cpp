// Fill out your copyright notice in the Description page of Project Settings.

#include "Controller/DispatchPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Component/GuideEventSourceComponent.h"
#include "Widget/PlayerHUDWidget.h"

void ADispatchPlayerController::BeginPlay()
{
	if (IsLocalController() && PlayerHUDWidgetClass && !IsValid(PlayerHUDWidget))
	{
		PlayerHUDWidget = CreateWidget<UPlayerHUDWidget>(this, PlayerHUDWidgetClass);
		if (IsValid(PlayerHUDWidget))
		{
			PlayerHUDWidget->AddToViewport();
			PlayerHUDWidget->SetVisibility(
				bPlayerHUDRequestedVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	}

	// Super triggers the Blueprint BeginPlay event, which can now safely read the managed HUD.
	Super::BeginPlay();
}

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

void ADispatchPlayerController::SetPlayerHUDVisible(const bool bVisible)
{
	bPlayerHUDRequestedVisible = bVisible;
	if (IsValid(PlayerHUDWidget))
	{
		PlayerHUDWidget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}
