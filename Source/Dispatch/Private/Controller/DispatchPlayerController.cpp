// Fill out your copyright notice in the Description page of Project Settings.

#include "Controller/DispatchPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Component/GuideCommentSystemComponent.h"
#include "Component/GuideEventSourceComponent.h"
#include "Widget/PlayerHUDWidget.h"

#include "Component/StoryHUDMessageComponent.h"

ADispatchPlayerController::ADispatchPlayerController()
{
	StoryHUDMessageComponent = CreateDefaultSubobject<UStoryHUDMessageComponent>(
		GET_MEMBER_NAME_CHECKED(ADispatchPlayerController, StoryHUDMessageComponent));
	GuideCommentSystemComponent = CreateDefaultSubobject<UGuideCommentSystemComponent>(
		TEXT("GuideCommentSystemComponent"));
}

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

	if (GuideCommentSystemComponent)
	{
		GuideCommentSystemComponent->Initialize(PlayerHUDWidget);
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
