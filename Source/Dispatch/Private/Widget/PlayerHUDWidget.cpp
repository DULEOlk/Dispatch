// Fill out your copyright notice in the Description page of Project Settings.

#include "Widget/PlayerHUDWidget.h"

#include "Components/TextBlock.h"

void UPlayerHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	HideInteractPrompt();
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
