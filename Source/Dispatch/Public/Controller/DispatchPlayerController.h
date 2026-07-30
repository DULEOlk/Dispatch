// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DispatchPlayerController.generated.h"

class AActor;
class UGuideCommentSystemComponent;
class UPlayerHUDWidget;
class UStoryHUDMessageComponent;

UCLASS()
class DISPATCH_API ADispatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADispatchPlayerController();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|HUD Message")
	TObjectPtr<UStoryHUDMessageComponent> StoryHUDMessageComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guide Comment")
	TObjectPtr<UGuideCommentSystemComponent> GuideCommentSystemComponent;

	UFUNCTION(BlueprintCallable, Category = "Guide")
	void NotifyGuideEventFromActor(AActor* SourceActor);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD")
	TSubclassOf<UPlayerHUDWidget> PlayerHUDWidgetClass;

	UFUNCTION(BlueprintPure, Category = "HUD")
	UPlayerHUDWidget* GetPlayerHUDWidget() const { return PlayerHUDWidget; }

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetPlayerHUDVisible(bool bVisible);

	UFUNCTION(BlueprintPure, Category = "HUD")
	bool IsPlayerHUDRequestedVisible() const { return bPlayerHUDRequestedVisible; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UPlayerHUDWidget> PlayerHUDWidget = nullptr;

	bool bPlayerHUDRequestedVisible = true;
};
