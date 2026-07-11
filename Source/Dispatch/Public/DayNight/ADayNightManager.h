// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADayNightManager.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDayNightChanged, int32, NewCurrentDay, bool, bNewIsDay);

UCLASS()
class DISPATCH_API ADayNightManager : public AActor
{
	GENERATED_BODY()

public:
	ADayNightManager();

	UPROPERTY(BlueprintAssignable, Category = "Day Night")
	FOnDayNightChanged OnDayNightChanged;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	int32 CurrentDay = 1;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	bool bIsDay = true;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	TArray<TObjectPtr<AActor>> DayActors;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	TArray<TObjectPtr<AActor>> NightActors;

	UFUNCTION(BlueprintCallable, Category = "Day Night")
	void SetDayNight(bool bNewIsDay);

	UFUNCTION(BlueprintCallable, Category = "Day Night")
	void EndCurrentDay();

	UFUNCTION(BlueprintCallable, Category = "Day Night")
	void StartNextDay();

	UFUNCTION(BlueprintPure, Category = "Day Night|HUD")
	FText GetCurrentDayText() const;

	UFUNCTION(BlueprintPure, Category = "Day Night|HUD")
	FText GetTimeOfDayText() const;

protected:
	virtual void BeginPlay() override;

private:
	void SetActorGroupVisible(const TArray<TObjectPtr<AActor>>& Actors, bool bVisible) const;
	static void SetActorVisible(AActor* Actor, bool bVisible);
};
