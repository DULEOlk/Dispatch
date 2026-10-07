#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Commission/CommissionTypes.h"
#include "PreparationEntryRowWidgetBase.generated.h"

class UButton;
class UBorder;
class UImage;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPreparationEntrySelected, int32, EntryIndex);

/** One designer-editable row in the commission preparation list. */
UCLASS()
class DISPATCH_API UPreparationEntryRowWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetEntryData(const FCommissionPreparationViewData& InData, int32 InEntryIndex,
		bool bInAvailable, bool bInSelected);
	void SetSelected(bool bInSelected);

	UPROPERTY(BlueprintAssignable, Category="Commission")
	FOnPreparationEntrySelected OnEntrySelected;

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> Button_Entry;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_SelectionTint;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_MarkerIdle;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_MarkerSelected;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_IconFrame;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_IconPaper;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> Image_Icon;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_IconPlaceholder;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Name;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Summary;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<UBorder> Border_Divider;

private:
	UFUNCTION() void HandleEntryClicked();
	int32 EntryIndex = INDEX_NONE;
};
