#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommissionCardWidgetBase.generated.h"

class UButton;
class UCommissionDefinition;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidgetAnimation;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCommissionCardSelectedNative, int32);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCommissionCardHoveredNative, class UCommissionCardWidgetBase*, bool);

UCLASS()
class DISPATCH_API UCommissionCardWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
	UCommissionCardWidgetBase(const FObjectInitializer& ObjectInitializer);

	/** Art variants share one content layout; the selection index only changes the paper silhouette. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Commission|Selection|Appearance")
	TArray<TSoftObjectPtr<UTexture2D>> CardPaperVariants;
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Commission|Selection")
	TObjectPtr<UCommissionDefinition> CommissionDefinition;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Selection")
	int32 CommissionIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Selection")
	FText CommissionTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Selection")
	FText CommissionSummary;

	UPROPERTY(BlueprintReadOnly, Category = "Commission|Selection")
	TObjectPtr<UTexture2D> CommissionImage = nullptr;

	FOnCommissionCardSelectedNative OnCommissionCardSelectedNative;
	FOnCommissionCardHoveredNative OnCommissionCardHoveredNative;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "Commission|Selection|Appearance")
	bool bIsDimmed = false;

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection|Appearance")
	void SetCardDimmed(bool bDimmed, bool bInstant = false);

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection|Appearance")
	void OnCardDimmedChanged(bool bDimmed, bool bInstant);

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool InitializeCommissionCard(UCommissionDefinition* InDefinition, int32 InIndex);

	UFUNCTION(BlueprintCallable, Category = "Commission|Selection")
	bool RequestSelection();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection")
	void OnCommissionCardUpdated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Commission|Selection")
	void OnCommissionCardSelected();

protected:
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

	UPROPERTY(Transient, BlueprintReadOnly, meta = (BindWidgetAnimOptional), Category = "Commission|Selection|Animation")
	TObjectPtr<UWidgetAnimation> Anim_Hover;

	// Optional Blueprint animation: normal at its start, dimmed at its end.
	UPROPERTY(Transient, BlueprintReadOnly, meta = (BindWidgetAnimOptional), Category = "Commission|Selection|Animation")
	TObjectPtr<UWidgetAnimation> Anim_Dim;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UButton> Button_Select;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UTextBlock> Text_Summary;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UImage> Image_Commission;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Commission|Selection|Widgets")
	TObjectPtr<UImage> Image_CardPaper;

private:
	int32 AuthoredTitleFontSize = 0;
	void BindSelectionButton();
	void RefreshBoundWidgets();

	UFUNCTION()
	void HandleSelectClicked();
};
