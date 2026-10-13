#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommissionSelectionUIBase.generated.h"

class UCommissionCardWidgetBase;
class UCommissionDefinition;
class UHorizontalBox;
class UButton;

DECLARE_MULTICAST_DELEGATE_OneParam(
	FOnCommissionSelectedNative,
	UCommissionDefinition*);
DECLARE_MULTICAST_DELEGATE(FOnCommissionSelectionReturnRequestedNative);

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

	/** Separation between the three paper widgets, leaving room around the wax seals. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Selection|Appearance")
	float CardSpacing = 20.0f;

	/** Small optical correction for the three-sheet group on the angled desk board. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission|Selection|Appearance")
	float CardRowOffsetX = 0.0f;

	/** When enabled, all cards are dim until one is hovered. Uses the authored Anim_Dim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Commission|Selection|Appearance",
		meta = (DisplayName = "无悬浮时全部压暗"))
	bool bDimCardsWhenIdle = false;

	FOnCommissionSelectedNative OnCommissionSelectedNative;
	FOnCommissionSelectionReturnRequestedNative OnSelectionReturnRequestedNative;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool InitializeCommissionSelection(
		const TArray<UCommissionDefinition*>& InCommissions);

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool SelectCommissionByIndex(int32 InIndex);

	/** Opening the dossier is an explicit second step after selecting a card. */
	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool RequestOpenSelectedCommission();

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	void RequestReturnToEntry();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection")
	void OnCommissionChoicesUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection")
	void OnCommissionSelected(UCommissionDefinition* Definition);

protected:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UHorizontalBox> Box_CommissionCards;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Selection|Widgets")
	TObjectPtr<UButton> Button_ViewDossier;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Selection|Widgets")
	TObjectPtr<UButton> Button_ReturnFromSelection;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Selection|Widgets")
	TObjectPtr<UButton> Button_ViewArrow;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Selection|Widgets")
	TObjectPtr<UButton> Button_ReturnArrow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCommissionCardWidgetBase>> SpawnedCommissionCards;

private:
	void RebuildCards();
	void ClearCards();
	void RefreshCardDimming(bool bInstant = false);
	void BindNavigationButtons();
	void RefreshProceedAvailability();

	UFUNCTION()
	void HandleViewDossierClicked();

	UFUNCTION()
	void HandleReturnClicked();

	UFUNCTION()
	void HandleReturnHovered();

	UFUNCTION()
	void HandleReturnUnhovered();

	UFUNCTION()
	void HandleDossierHovered();

	UFUNCTION()
	void HandleDossierUnhovered();
	UFUNCTION()
	void HandleReturnPressed();
	UFUNCTION()
	void HandleReturnReleased();
	UFUNCTION()
	void HandleDossierPressed();
	UFUNCTION()
	void HandleDossierReleased();

	void SetNavigationHover(UButton* Button, bool bHovered);
	struct FNavigationFeedback
	{
		float HoverProgress = 0.f;
		float PressProgress = 0.f;
		bool bHovered = false;
		bool bPressed = false;
	};
	void TickNavigationHover(UButton* Button, FNavigationFeedback& Feedback, float DeltaTime);
	FNavigationFeedback ReturnFeedback;
	FNavigationFeedback DossierFeedback;

	void HandleCardSelected(int32 InIndex);
	void HandleCardHovered(UCommissionCardWidgetBase* Card, bool bHovered);
	TWeakObjectPtr<UCommissionCardWidgetBase> HoveredCard;
};
