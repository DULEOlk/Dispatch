#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Commission/CommissionTypes.h"
#include "StoryCommissionPreviewSession.generated.h"

class UCommissionDefinition;
class UNPCDefinition;
class UCommissionDispatchUIBase;

/** Authoring references only; never carries preview runtime state. */
USTRUCT()
struct DISPATCHEDITOR_API FStoryCommissionPreviewAssetEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, meta=(DisplayName="委托 DA"))
	TSoftObjectPtr<UCommissionDefinition> Commission;
	UPROPERTY(EditAnywhere, meta=(DisplayName="执行 NPC DA"))
	TSoftObjectPtr<UNPCDefinition> NPC;
	/** Editor-only preview preparations. Never derived from hidden Commission branches. */
	UPROPERTY(EditAnywhere, meta=(DisplayName="预览交付物"))
	TArray<FCommissionPreparationViewData> PreviewPreparations;
	UPROPERTY(EditAnywhere, meta=(DisplayName="模拟身体评估（不计算结果）"))
	bool bPreviewAssessmentEnabled = false;
	UPROPERTY(EditAnywhere, meta=(DisplayName="模拟身体评估", EditCondition="bPreviewAssessmentEnabled", EditConditionHides))
	ENPCCommissionAssessment PreviewAssessment = ENPCCommissionAssessment::Capable;
	/** Empty preserves the source DA reaction; nonempty overrides only this transient preview. */
	UPROPERTY(EditAnywhere, meta=(DisplayName="模拟出发反应", MultiLine="true"))
	FText PreviewReactionText;
};

USTRUCT()
struct FStoryCommissionPreviewSnapshot
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UCommissionDefinition> Commission;
	UPROPERTY(Transient) TObjectPtr<UNPCDefinition> NPC;
	UPROPERTY(Transient) TArray<FCommissionPreparationViewData> PreviewPreparations;
	UPROPERTY(Transient) bool bPreviewAssessmentEnabled = false;
	UPROPERTY(Transient) ENPCCommissionAssessment PreviewAssessment = ENPCCommissionAssessment::Capable;
};

/** One run's transient copies. Rebuilding reads the latest loaded authoring assets. */
UCLASS(Transient)
class DISPATCHEDITOR_API UStoryCommissionPreviewSession : public UObject
{
	GENERATED_BODY()
public:
	static bool ValidateAssets(const TArray<FStoryCommissionPreviewAssetEntry>& Entries, TArray<FText>& Errors);
	bool Initialize(bool bUseAssets, const TArray<FStoryCommissionPreviewAssetEntry>& Entries, FText& Error);
	TArray<UCommissionDefinition*> GetCommissions() const;
	bool Present(UCommissionDefinition* Selected, UCommissionDispatchUIBase* Widget) const;
	/** Finds the exact snapshot and initializes the Widget's UI-only preview draft. */
	bool InitializeDraft(UCommissionDefinition* Selected, UCommissionDispatchUIBase* Widget) const;
	void Reset();
private:
	UPROPERTY(Transient) TArray<FStoryCommissionPreviewSnapshot> Snapshots;
};
