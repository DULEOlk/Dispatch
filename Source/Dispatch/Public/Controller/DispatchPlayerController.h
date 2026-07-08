// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DispatchPlayerController.generated.h"

class AActor;

UCLASS()
class DISPATCH_API ADispatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Guide")
	void NotifyGuideEventFromActor(AActor* SourceActor);
};