#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPCInfoComponent.generated.h"

class UNPCDefinition;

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
enum class ENPCMoodState : uint8
{
	Calm UMETA(DisplayName = "平静"),
	Alert UMETA(DisplayName = "警惕"),
	Uplifted UMETA(DisplayName = "振奋"),
	Uneasy UMETA(DisplayName = "不安"),
	Downcast UMETA(DisplayName = "低落"),
	Unstable UMETA(DisplayName = "失控")
};

UENUM(BlueprintType)
enum class ENPCCommissionAssessment : uint8
{
	Capable UMETA(DisplayName = "足以胜任"),
	Strained UMETA(DisplayName = "恐怕吃力"),
	Unsuitable UMETA(DisplayName = "难以胜任")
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info", meta = (DisplayName = "状态"))
	ENPCMoodState MoodState = ENPCMoodState::Calm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	ENPCTrustLevel TrustLevel = ENPCTrustLevel::Stranger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info", meta = (MultiLine = "true"))
	FText Description;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCInfoChanged, FNPCInfo, PreviousInfo, FNPCInfo, NewInfo);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnNPCInfoChangedNative, const FNPCInfo&, const FNPCInfo&);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCInfoComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCInfoComponent();

	/** Optional authored profile. Runtime state remains stored in NPCInfo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Definition")
	TObjectPtr<UNPCDefinition> NPCDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Info")
	FNPCInfo NPCInfo;

	/** Binds an authored profile and initializes the runtime state exactly when called. */
	UFUNCTION(BlueprintCallable, Category = "NPC|Definition")
	bool InitializeFromDefinition(UNPCDefinition* Definition);

	UFUNCTION(BlueprintPure, Category = "NPC|Definition")
	UNPCDefinition* GetNPCDefinition() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	bool SetBodyState(ENPCBodyState NewState);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	bool SetCurrentState(ENPCCurrentState NewState);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	bool SetMoodState(ENPCMoodState NewState);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	bool SetTrustLevel(ENPCTrustLevel NewLevel);

	UPROPERTY(BlueprintAssignable, Category = "NPC|Info")
	FOnNPCInfoChanged OnNPCInfoChanged;

	FOnNPCInfoChangedNative OnNPCInfoChangedNative;

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	FNPCInfo GetNPCInfo() const;
};
