// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DispatchPlayerController.generated.h"

class AActor;
class UPlayerHUDWidget;

UCLASS()
class DISPATCH_API ADispatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Guide")
	void NotifyGuideEventFromActor(AActor* SourceActor);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UPlayerHUDWidget> PlayerHUDWidgetClass;

	UFUNCTION(BlueprintPure, Category = "HUD")
	UPlayerHUDWidget* GetPlayerHUDWidget() const { return PlayerHUDWidget; }

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetPlayerHUDVisible(bool bVisible);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UPlayerHUDWidget> PlayerHUDWidget = nullptr;

	bool bPlayerHUDRequestedVisible = true;
};
