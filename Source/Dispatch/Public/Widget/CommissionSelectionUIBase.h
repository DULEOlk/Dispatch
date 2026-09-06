#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommissionSelectionUIBase.generated.h"

class UCommissionCardWidgetBase;
class UCommissionDefinition;
class UHorizontalBox;

DECLARE_MULTICAST_DELEGATE_OneParam(
	FOnCommissionSelectedNative,
	UCommissionDefinition*);

UCLASS()
class DISPATCH_API UCommissionSelectionUIBase : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 MaximumVisibleCommissions = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Selection")
	TSubclassOf<UCommissionCardWidgetBase> CardWidgetClass;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "Commission|Selection")
	TArray<TObjectPtr<UCommissionDefinition>> AvailableCommissions;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "Commission|Selection")
	TObjectPtr<UCommissionDefinition> SelectedCommission;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Selection")
	int32 SelectedCommissionIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "Commission|Selection")
	int32 HoveredCommissionIndex = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Selection|Appearance", meta = (ClampMin = "0.0"))
	float CardSpacing = 40.0f;

	/** When enabled, all cards are dim until one is hovered. Uses the authored Anim_Dim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Selection|Appearance",
		meta = (DisplayName = "无悬浮时全部压暗"))
	bool bDimCardsWhenIdle = false;

	FOnCommissionSelectedNative OnCommissionSelectedNative;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool InitializeCommissionSelection(
		const TArray<UCommissionDefinition*>& InCommissions);

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool SelectCommissionByIndex(int32 InIndex);

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection")
	void OnCommissionChoicesUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection")
	void OnCommissionSelected(UCommissionDefinition* Definition);

protected:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UHorizontalBox> Box_CommissionCards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCommissionCardWidgetBase>> SpawnedCommissionCards;

private:
	void RebuildCards();
	void ClearCards();
	void RefreshCardDimming(bool bInstant = false);

	void HandleCardSelected(int32 InIndex);
	void HandleCardHovered(UCommissionCardWidgetBase* Card, bool bHovered);
	TWeakObjectPtr<UCommissionCardWidgetBase> HoveredCard;
};
