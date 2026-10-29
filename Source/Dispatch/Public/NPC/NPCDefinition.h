#pragma once

#include "CoreMinimal.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Story/Content/StoryContentDefinition.h"
#include "NPCDefinition.generated.h"

class ANPCCharacter;
class UTexture2D;

UCLASS(BlueprintType)
class DISPATCH_API UNPCDefinition : public UPrimaryDataAsset, public IStoryContentDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	FName NPCID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC", meta=(DisplayName="职业"))
	FText Profession;

	/** Optional authored display block; does not override gameplay state or dispatch eligibility. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Display", meta=(MultiLine="true", DisplayName="派发界面状态说明", ToolTip="可填写健康、身体、状态、信任等多行文字；留空时显示已有初始状态枚举。仅用于展示，不改变派发规则。"))
	FText DispatchStatusText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	TSoftObjectPtr<UTexture2D> Portrait;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Initial State")
	ENPCBodyState InitialBodyState = ENPCBodyState::Healthy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Initial State")
	ENPCCurrentState InitialCurrentState = ENPCCurrentState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Initial State", meta = (DisplayName = "初始状态"))
	ENPCMoodState InitialMoodState = ENPCMoodState::Calm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Initial State")
	ENPCTrustLevel InitialTrustLevel = ENPCTrustLevel::Stranger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	FGameplayTagContainer ContentTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
	TSoftClassPtr<ANPCCharacter> CharacterClass;

	UFUNCTION(BlueprintPure, Category = "NPC")
	FNPCInfo MakeInitialInfo() const;

	virtual FName GetStoryContentID() const override;
	virtual FText GetStoryContentDisplayName() const override;
	virtual EStoryContentType GetStoryContentType() const override;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const override;
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const override;
};
