#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PrisonArrivalSubtitleWidget.generated.h"
class UTextBlock;
UCLASS()
class DISPATCH_API UPrisonArrivalSubtitleWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable) void ShowSubtitle(const FText& SpeakerName, const FText& Line);
	UFUNCTION(BlueprintCallable) void HideSubtitle();
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Subtitle") TObjectPtr<UTextBlock> SubtitleText = nullptr;
};
