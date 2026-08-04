#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NPCSceneAnchor.generated.h"

UCLASS(BlueprintType, Blueprintable)
class DISPATCH_API ANPCSceneAnchor : public AActor
{
	GENERATED_BODY()

public:
	ANPCSceneAnchor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene")
	FName AnchorID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene", meta = (ClampMin = "0.0"))
	float IdleRadiusOverride = 0.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
