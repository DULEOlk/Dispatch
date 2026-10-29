#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "CommissionDispatchPageBase.generated.h"

struct FCommissionDispatchPresentation;
class UTextBlock;
class UImage;
class UButton;
class UScrollBox;
class UVerticalBox;
class URelatedObservationRowBase;

/** Independently editable right page; contains presentation only, never dispatch state. */
UCLASS()
class DISPATCH_API UCommissionDispatchPageBase : public UUserWidget
{
    GENERATED_BODY()
public:
    UCommissionDispatchPageBase(const FObjectInitializer& ObjectInitializer);
    virtual void SynchronizeProperties() override;
    void ApplyNPCPresentation(const FCommissionDispatchPresentation& Data);
    UFUNCTION(BlueprintCallable, Category="Commission|Presentation")
    void ApplyPresentation(const FCommissionDispatchPresentation& Data);
    UFUNCTION(BlueprintPure, Category="Commission|Page")
    UWidget* FindPageWidget(FName Name) const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Commission|Page")
    bool bAutoAlignObservationArrows = true;
    UPROPERTY(EditDefaultsOnly, Category="Commission|Presentation")
    TSubclassOf<URelatedObservationRowBase> RelatedObservationRowClass;
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UScrollBox> Scroll_RelatedObservations;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UVerticalBox> Box_RelatedObservationEntries;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Button_ObservationScrollUp;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Button_ObservationScrollDown;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_NPCName;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> Image_NPCPortrait;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_NPCDescription;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_NPCStatus;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_NPCReaction;
private:
    UFUNCTION() void HandleObservationScrollUp();
    UFUNCTION() void HandleObservationScrollDown();
    void UpdateObservationScrollbar();
    void ScrollObservations(float Delta);
    void AlignObservationArrows();
    void RefreshObservationRows();
    void RefreshObservationEmptyState();
    void RefreshConditionColors();
    void RefreshCarriedItems();
    UPROPERTY(Transient) FCommissionDispatchPresentation PageData;
    bool bHasPageData = false;
    int32 AuthoredReportFontSize = 0;
    int32 AuthoredNPCDescriptionFontSize = 0;
    int32 AuthoredNPCReactionFontSize = 0;
};
