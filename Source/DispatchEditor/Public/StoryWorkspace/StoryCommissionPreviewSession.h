#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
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
};

USTRUCT()
struct FStoryCommissionPreviewSnapshot
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UCommissionDefinition> Commission;
	UPROPERTY(Transient) TObjectPtr<UNPCDefinition> NPC;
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
	void Reset();
private:
	UPROPERTY(Transient) TArray<FStoryCommissionPreviewSnapshot> Snapshots;
};
