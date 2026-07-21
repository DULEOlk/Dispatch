#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ADayNightManager.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDayNightChanged, bool, bNewIsDay);

/** Controls environment presentation only. Story-day progress belongs to ADayFlowManager. */
UCLASS()
class DISPATCH_API ADayNightManager : public AActor
{
	GENERATED_BODY()

public:
	ADayNightManager();

	UPROPERTY(BlueprintAssignable, Category = "Day Night")
	FOnDayNightChanged OnDayNightChanged;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	bool bIsDay = true;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	TArray<TObjectPtr<AActor>> DayActors;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Day Night")
	TArray<TObjectPtr<AActor>> NightActors;

	UFUNCTION(BlueprintCallable, Category = "Day Night")
	void SetDayNight(bool bNewIsDay);

protected:
	virtual void BeginPlay() override;

private:
	void SetActorGroupVisible(const TArray<TObjectPtr<AActor>>& Actors, bool bVisible) const;
	static void SetActorVisible(AActor* Actor, bool bVisible);
};
