// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GuideEventSourceComponent.generated.h"

class APlayerController;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UGuideEventSourceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGuideEventSourceComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	FName EventID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide")
	bool bTriggerOnlyOnce = true;

	UPROPERTY(BlueprintReadOnly, Category = "Guide")
	bool bHasTriggered = false;

	UFUNCTION(BlueprintCallable, Category = "Guide")
	void TriggerGuideEvent(APlayerController* PlayerController);

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
};