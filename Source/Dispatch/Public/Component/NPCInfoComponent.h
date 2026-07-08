#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPCInfoComponent.generated.h"

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FName NPCID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FText JobTitle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FText Personality;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	int32 Trust = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	int32 Energy = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	TArray<FName> Skills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	TArray<FName> Weaknesses;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCInfoComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCInfoComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FNPCInfo NPCInfo;

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	FNPCInfo GetNPCInfo() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	void SetTrust(int32 NewTrust);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	void AddTrust(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	void SetEnergy(int32 NewEnergy);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	bool HasSkill(FName SkillName) const;
};
