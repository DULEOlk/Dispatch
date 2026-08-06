#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "Components/ActorComponent.h"
#include "Quest/QuestTypes.h"
#include "NPCCommissionComponent.generated.h"

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCCommissionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCCommissionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Commission")
	FGameplayTagContainer CommissionTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Commission")
	ENPCCommissionState CommissionState = ENPCCommissionState::Available;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Commission")
	FName CurrentCommissionID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission")
	bool bHasActiveCommission = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission")
	FQuestInfo ActiveCommission;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission")
	FGuid ActiveCommissionInstanceID;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Commission")
	FCommissionInstance ActiveCommissionInstance;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool CanAcceptCommission(const FQuestInfo& QuestInfo) const;

	bool CanAcceptCommission(FName CommissionID) const;

	bool CanAcceptCommission(const FCommissionInstance& Instance) const;

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool AssignCommission(const FQuestInfo& QuestInfo);

	bool AssignCommission(FName CommissionID);

	bool AssignCommission(const FCommissionInstance& Instance);

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	void ClearCommission();

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	ENPCCommissionState GetCommissionState() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	void SetCommissionState(ENPCCommissionState NewState);

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	bool IsAvailable() const;
};
