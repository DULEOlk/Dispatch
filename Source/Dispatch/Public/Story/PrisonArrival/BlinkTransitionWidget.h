#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BlinkTransitionWidget.generated.h"

class UBackgroundBlur;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBlinkTransitionSignature);

UCLASS()
class DISPATCH_API UBlinkTransitionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBlinkTransitionWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "Story|Prison Arrival|Blink")
	FBlinkTransitionSignature OnEyesOpened;

	UPROPERTY(BlueprintAssignable, Category = "Story|Prison Arrival|Blink")
	FBlinkTransitionSignature OnEyesClosed;

	UFUNCTION(BlueprintCallable, Category = "Story|Prison Arrival|Blink")
	void OpenEyes(float Duration, float TargetOpenAmount = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Story|Prison Arrival|Blink")
	void CloseEyes(float Duration);

	UFUNCTION(BlueprintCallable, Category = "Story|Prison Arrival|Blink")
	void SetEyesOpenAmount(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Story|Prison Arrival|Blink")
	void SetBlurStrength(float Strength);

	UFUNCTION(BlueprintPure, Category = "Story|Prison Arrival|Blink")
	bool IsFullyClosed() const;

	UFUNCTION(BlueprintPure, Category = "Story|Prison Arrival|Blink")
	bool IsFullyOpen() const;

	UFUNCTION(BlueprintPure, Category = "Story|Prison Arrival|Blink")
	float GetEyesOpenAmount() const { return EyesOpenAmount; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Prison Arrival|Blink|Visual", meta = (ClampMin = "0.0", ClampMax = "0.35"))
	float EyelidCurveDepth = 0.16f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	void StartTransition(float Duration, float TargetOpenAmount);
	void CompleteTransition();

	UPROPERTY(Transient)
	TObjectPtr<UBackgroundBlur> BackgroundBlur = nullptr;

	UPROPERTY(Transient)
	float EyesOpenAmount = 0.0f;

	float TransitionStartAmount = 0.0f;
	float TransitionTargetAmount = 0.0f;
	float TransitionDuration = 0.0f;
	float TransitionElapsed = 0.0f;
	float CurrentBlurStrength = 0.0f;
	bool bTransitionActive = false;

	FSlateBrush EyelidBrush;
};

