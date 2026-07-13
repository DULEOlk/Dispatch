#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "Blueprint/UserWidget.h"
#include "Story/IntroTypes.h"
#include "IntroSlideshowWidget.generated.h"

class UImage;
class UAudioComponent;
class USoundBase;
class UTextBlock;
class UWidget;

UCLASS()
class DISPATCH_API UIntroSlideshowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro|Typewriter")
	bool bEnableTypewriter = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro|Typewriter", meta = (ClampMin = "0.001", UIMin = "0.01"))
	float TypewriterInterval = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro|Typewriter")
	TObjectPtr<USoundBase> TypewriterSound = nullptr;

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void SetSlide(const FIntroSlideData& Slide);

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void SetCaption(const FText& Caption);

	UFUNCTION(BlueprintCallable, Category = "Story|Intro|Typewriter")
	void UpdateTypewriterText();

	UFUNCTION(BlueprintPure, Category = "Story|Intro|Typewriter")
	bool IsTypewriterActive() const;

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void SetIllustrationTransform(FVector2D Offset, float Scale);

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void SetVisualOpacity(float Opacity);

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void ClearSlide();

protected:
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "Story|Intro", meta = (BindWidget))
	TObjectPtr<UWidget> Root_Intro = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Story|Intro", meta = (BindWidget))
	TObjectPtr<UImage> Image_Illustration = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Story|Intro", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Caption = nullptr;

private:
	void PlayTypewriterSound();
	void StopTypewriter();
	void ShowCaptionImmediately();

	FString FullCaptionString;
	FTimerHandle TypewriterTimerHandle;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TypewriterAudioComponent = nullptr;

	UPROPERTY(Transient)
	int32 CurrentCaptionIndex = 0;

};
