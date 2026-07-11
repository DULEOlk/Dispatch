// Fill out your copyright notice in the Description page of Project Settings.

#include "Widget/PlayerHUDWidget.h"

#include "Components/TextBlock.h"
#include "DayNight/ADayNightManager.h"
#include "Kismet/GameplayStatics.h"

void UPlayerHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	HideInteractPrompt();
	BindToDayNightManager();
}

void UPlayerHUDWidget::NativeDestruct()
{
	UnbindFromDayNightManager();
	Super::NativeDestruct();
}

void UPlayerHUDWidget::ShowInteractPrompt(const FText& PromptText)
{
	if (!Text_InteractPrompt)
	{
		return;
	}

	Text_InteractPrompt->SetText(PromptText);
	Text_InteractPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPlayerHUDWidget::HideInteractPrompt()
{
	if (!Text_InteractPrompt)
	{
		return;
	}

	Text_InteractPrompt->SetVisibility(ESlateVisibility::Collapsed);
}

void UPlayerHUDWidget::UpdateDayNightDisplay(int32 NewCurrentDay, bool bNewIsDay)
{
	if (Text_Day)
	{
		Text_Day->SetText(FText::AsNumber(NewCurrentDay));
	}

	if (Text_Time)
	{
		Text_Time->SetText(bNewIsDay
			? NSLOCTEXT("DispatchPlayerHUD", "Day", "白天")
			: NSLOCTEXT("DispatchPlayerHUD", "Night", "黑夜"));
	}
}

void UPlayerHUDWidget::BindToDayNightManager()
{
	UnbindFromDayNightManager();

	ADayNightManager* DayNightManager = Cast<ADayNightManager>(
		UGameplayStatics::GetActorOfClass(GetWorld(), ADayNightManager::StaticClass()));
	if (!DayNightManager)
	{
		return;
	}

	BoundDayNightManager = DayNightManager;
	DayNightManager->OnDayNightChanged.AddUniqueDynamic(this, &UPlayerHUDWidget::UpdateDayNightDisplay);
	UpdateDayNightDisplay(DayNightManager->CurrentDay, DayNightManager->bIsDay);
}

void UPlayerHUDWidget::UnbindFromDayNightManager()
{
	if (ADayNightManager* DayNightManager = BoundDayNightManager.Get())
	{
		DayNightManager->OnDayNightChanged.RemoveDynamic(this, &UPlayerHUDWidget::UpdateDayNightDisplay);
	}

	BoundDayNightManager.Reset();
}
