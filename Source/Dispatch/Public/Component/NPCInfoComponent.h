#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPCInfoComponent.generated.h"

UENUM(BlueprintType)
enum class ENPCBodyState : uint8
{
	Healthy UMETA(DisplayName = "健康"),
	Fatigued UMETA(DisplayName = "疲劳"),
	Injured UMETA(DisplayName = "受伤"),
	SeriouslyInjured UMETA(DisplayName = "重伤")
};

UENUM(BlueprintType)
enum class ENPCCurrentState : uint8
{
	Idle UMETA(DisplayName = "空闲"),
	Talking UMETA(DisplayName = "交谈中"),
	Working UMETA(DisplayName = "工作中"),
	OnCommission UMETA(DisplayName = "执行委托中"),
	Resting UMETA(DisplayName = "休息中"),
	Unavailable UMETA(DisplayName = "不可派遣")
};

UENUM(BlueprintType)
enum class ENPCTrustLevel : uint8
{
	Stranger UMETA(DisplayName = "陌生"),
	Neutral UMETA(DisplayName = "普通"),
	Friendly UMETA(DisplayName = "友好"),
	Trusted UMETA(DisplayName = "信任"),
	Close UMETA(DisplayName = "亲密")
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "NPC|Internal")
	FName NPCID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	ENPCBodyState BodyState = ENPCBodyState::Healthy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	ENPCCurrentState CurrentState = ENPCCurrentState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	ENPCTrustLevel TrustLevel = ENPCTrustLevel::Stranger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info", meta = (MultiLine = "true"))
	FText Description;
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
};
