#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Quest/QuestTypes.h"
#include "Styling/SlateBrush.h"
#include "QuestListItemWidget.generated.h"

class UButton;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UTexture2D;
class UQuestListItemWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnQuestItemClicked,
	UQuestListItemWidget*,
	QuestItem);

UCLASS()
class DISPATCH_API UQuestListItemWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ConfigureQuestItem(const FQuestInfo& InQuestData);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void SetQuestSelected(bool bSelected);

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	bool IsQuestSelected() const { return bQuestSelected; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	FQuestInfo GetQuestData() const { return QuestData; }

	// Includes the authored decoration and its maximum outward animation travel.
	float GetNotebookContentRightExtent() const;

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	static FText GetQuestStateDisplayText(EQuestRuntimeState State);

	UPROPERTY(BlueprintAssignable, Category = "Quest|Notebook")
	FOnQuestItemClicked OnQuestItemClicked;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Notebook")
	FOnQuestItemClicked OnQuestStatusTagClicked;

	UPROPERTY(EditDefaultsOnly, Category="Quest|Notebook|Status Tag", meta=(DisplayName="派遣中独立黄铜扣装饰"))
	FSlateBrush ActiveStatusTagBrush;

	UPROPERTY(EditDefaultsOnly, Category="Quest|Notebook|Stamp") FSlateBrush PendingStampBrush;
	UPROPERTY(EditDefaultsOnly, Category="Quest|Notebook|Stamp") FSlateBrush ActiveStampBrush;
	UPROPERTY(EditDefaultsOnly, Category="Quest|Notebook|Stamp") FSlateBrush CompletedStampBrush;
    UPROPERTY(EditDefaultsOnly, Category="Quest|Notebook|Stamp") FSlateBrush AwaitingReportStampBrush;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> Lift_QuestSurface;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> Shadow_QuestPaper;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCanvasPanel> Shadow_StatusTag;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCanvasPanel> Group_StatusTag;
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UButton> Button_StatusTag;
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> Image_2;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UButton> Button_Quest;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> Image_Selected;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> Image_QuestIcon;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Summary;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Location;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Status;

private:
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_StatusStamp;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_StampDate;
	void ConfigureStatusStamp();
	UFUNCTION() void HandleStatusTagHovered();
	UFUNCTION() void HandleStatusTagUnhovered();
	UFUNCTION() void HandleStatusTagPressed();
	UFUNCTION() void HandleStatusTagReleased();
	UFUNCTION() void HandleStatusTagClicked();
	bool IsStatusTagActive() const;
    bool IsAwaitingReport() const;
	bool IsStatusTagClickable() const;
	bool IsStatusTagLocked() const;
	void ConfigureStatusTagAppearance();
	FBox2D GetStatusTagBounds(bool bIncludeClasp) const;
	void SynchronizeStatusTagSupportGeometry();
	float StatusHoverAmount = 0.f;
	float StatusSpringPosition = 0.f;
	float StatusSpringVelocity = 0.f;
	float StatusPressHoldRemaining = 0.f;
	bool bStatusHovered = false;
	bool bStatusPressed = false;
	UPROPERTY(Transient) FSlateBrush DefaultStatusTagBrush;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_StatusClasp;
	TMap<TWeakObjectPtr<UImage>, FBox2D> DefaultStatusImageLayouts;
	FVector2D DefaultStatusTextSize = FVector2D(30.f, 96.f);
	FVector2D DefaultStatusTextPosition = FVector2D::ZeroVector;
	FSlateColor DefaultStatusTextColor;
	UFUNCTION()
	void HandleQuestButtonHovered();
	UFUNCTION()
	void HandleQuestButtonUnhovered();
	UFUNCTION()
	void HandleQuestButtonPressed();
	UFUNCTION()
	void HandleQuestButtonReleased();
	void UpdateInteractionVisuals();
	void ResetInteraction();
	TMap<TWeakObjectPtr<UImage>, FLinearColor> ShadowBaseColors;
	float HoverAmount = 0.f;
	float PressAmount = 0.f;
	float PressHoldRemaining = 0.f;
	bool bButtonHovered = false;
	bool bRowHovered = false;
	bool bButtonPressed = false;

	UFUNCTION()
	void HandleQuestButtonClicked();

	void ApplyQuestTexture(
		UImage* TargetImage,
		const TSoftObjectPtr<UTexture2D>& Texture,
		const TCHAR* FieldName) const;

	UPROPERTY(Transient)
	FQuestInfo QuestData;

	UPROPERTY(Transient)
	bool bQuestSelected = false;
    float AuthoredLocationFontSize = 0.f;
    float AuthoredCardTitleFontSize = 0.f;
    float AuthoredSummaryFontSize = 0.f;
};
