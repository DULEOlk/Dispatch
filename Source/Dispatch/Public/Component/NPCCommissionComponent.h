#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Quest/QuestTypes.h"
#include "NPCCommissionComponent.generated.h"

UENUM(BlueprintType)
enum class ENPCCommissionState : uint8
{
	Available,
	Busy,
	OnCommission,
	Resting,
	Injured
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCCommissionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCCommissionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Commission")
	ENPCCommissionState CommissionState = ENPCCommissionState::Available;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Commission")
	FName CurrentCommissionID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission")
	bool bHasActiveCommission = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission")
	FQuestInfo ActiveCommission;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool CanAcceptCommission(const FQuestInfo& QuestInfo) const;

	bool CanAcceptCommission(FName CommissionID) const;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool AssignCommission(const FQuestInfo& QuestInfo);

	bool AssignCommission(FName CommissionID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	void ClearCommission();

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	ENPCCommissionState GetCommissionState() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	void SetCommissionState(ENPCCommissionState NewState);

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	bool IsAvailable() const;
};
