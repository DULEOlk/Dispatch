#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPCRoutineComponent.generated.h"

UENUM(BlueprintType)
enum class ENPCRoutineState : uint8
{
	Idle,
	Sitting,
	Wandering,
	Working,
	Talking,
	GoingToPoint,
	OnCommission
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCRoutineComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCRoutineComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Routine")
	ENPCRoutineState RoutineState = ENPCRoutineState::Idle;

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	ENPCRoutineState GetRoutineState() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Routine")
	void SetRoutineState(ENPCRoutineState NewState);
};
