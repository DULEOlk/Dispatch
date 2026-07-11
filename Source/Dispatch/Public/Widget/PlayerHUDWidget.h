// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerHUDWidget.generated.h"

class ADayNightManager;
class UTextBlock;

/**
 * 
 */
UCLASS()
class DISPATCH_API UPlayerHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD|Interaction")
	void ShowInteractPrompt(const FText& PromptText);

	UFUNCTION(BlueprintCallable, Category = "HUD|Interaction")
	void HideInteractPrompt();

	UFUNCTION(BlueprintCallable, Category = "HUD|Day Night")
	void UpdateDayNightDisplay(int32 NewCurrentDay, bool bNewIsDay);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Interaction")
	TObjectPtr<UTextBlock> Text_InteractPrompt;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Day Night")
	TObjectPtr<UTextBlock> Text_Day;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Day Night")
	TObjectPtr<UTextBlock> Text_Time;

private:
	void BindToDayNightManager();
	void UnbindFromDayNightManager();

	TWeakObjectPtr<ADayNightManager> BoundDayNightManager;
};
