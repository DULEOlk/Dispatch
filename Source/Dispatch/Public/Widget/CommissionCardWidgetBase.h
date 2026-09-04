#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommissionCardWidgetBase.generated.h"

class UButton;
class UCommissionDefinition;
class UImage;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCommissionCardSelectedNative, int32);

UCLASS()
class DISPATCH_API UCommissionCardWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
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
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UButton> Button_Select;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UTextBlock> Text_Summary;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Commission|Selection|Widgets")
	TObjectPtr<UImage> Image_Commission;

private:
	void BindSelectionButton();
	void RefreshBoundWidgets();

	UFUNCTION()
	void HandleSelectClicked();
};
