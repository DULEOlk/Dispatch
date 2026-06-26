#pragma once

#include "CoreMinimal.h"
#include "Characters/BaseCharacter.h"
#include "NPCCharacter.generated.h"

UCLASS()
class DISPATCH_API ANPCCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	ANPCCharacter();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	FName NPCID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Interaction")
	bool bCanInteract;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	FText DialogueText;

public:
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	FText GetDialogueText() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Interaction")
	bool CanInteract() const;
};
