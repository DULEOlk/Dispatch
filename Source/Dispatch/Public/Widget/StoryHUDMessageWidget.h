#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "StoryHUDMessageWidget.generated.h"

class UTextBlock;

/**
 * Common fixed-layout widget for a tutorial sentence or a story banner.
 * Blueprint subclasses own the artwork; C++ owns text, visibility, and opacity fades.
 */
UCLASS(Blueprintable)
class DISPATCH_API UStoryHUDMessageWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Story|HUD Message")
	void ShowMessage(const FText& Message, float FadeInDuration = 0.2f);

	UFUNCTION(BlueprintCallable, Category = "Story|HUD Message")
	void BeginHideMessage(float FadeOutDuration = 0.35f);

	UFUNCTION(BlueprintCallable, Category = "Story|HUD Message")
	void FinishHideMessage();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Story|HUD Message")
	TObjectPtr<UTextBlock> Text_Message;

	UFUNCTION(BlueprintImplementableEvent, Category = "Story|HUD Message", meta = (DisplayName = "Play Show Animation"))
	void BP_PlayShowAnimation();

	UFUNCTION(BlueprintImplementableEvent, Category = "Story|HUD Message", meta = (DisplayName = "Play Hide Animation"))
	void BP_PlayHideAnimation();

private:
	void StartOpacityFade(float TargetOpacity, float Duration);
	float FadeStartOpacity = 0.0f;
	float FadeTargetOpacity = 0.0f;
	float FadeElapsed = 0.0f;
	float FadeDuration = 0.0f;
	bool bIsFading = false;
};
