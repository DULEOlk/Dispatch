#include "Story/PrisonArrival/BlinkTransitionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Rendering/DrawElements.h"

UBlinkTransitionWidget::UBlinkTransitionWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	EyelidBrush.DrawAs = ESlateBrushDrawType::Box;
	EyelidBrush.TintColor = FSlateColor(FLinearColor::Black);
}

void UBlinkTransitionWidget::OpenEyes(const float Duration, const float TargetOpenAmount)
{
	StartTransition(Duration, FMath::Clamp(TargetOpenAmount, 0.0f, 1.0f));
}

void UBlinkTransitionWidget::CloseEyes(const float Duration)
{
	StartTransition(Duration, 0.0f);
}

void UBlinkTransitionWidget::SetEyesOpenAmount(const float Amount)
{
	EyesOpenAmount = FMath::Clamp(Amount, 0.0f, 1.0f);
	InvalidateLayoutAndVolatility();
}

void UBlinkTransitionWidget::SetBlurStrength(const float Strength)
{
	CurrentBlurStrength = FMath::Max(0.0f, Strength);
	if (IsValid(BackgroundBlur))
	{
		BackgroundBlur->SetBlurStrength(CurrentBlurStrength);
	}
}

bool UBlinkTransitionWidget::IsFullyClosed() const
{
	return FMath::IsNearlyZero(EyesOpenAmount, KINDA_SMALL_NUMBER);
}

bool UBlinkTransitionWidget::IsFullyOpen() const
{
	return FMath::IsNearlyEqual(EyesOpenAmount, 1.0f, KINDA_SMALL_NUMBER);
}

TSharedRef<SWidget> UBlinkTransitionWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BackgroundBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(
			UBackgroundBlur::StaticClass(), TEXT("PrisonArrivalBackgroundBlur"));
		BackgroundBlur->SetApplyAlphaToBlur(false);
		BackgroundBlur->SetBlurStrength(CurrentBlurStrength);
		WidgetTree->RootWidget = BackgroundBlur;
	}

	return Super::RebuildWidget();
}

void UBlinkTransitionWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bTransitionActive)
	{
		return;
	}

	TransitionElapsed += FMath::Max(0.0f, InDeltaTime);
	const float Alpha = FMath::Clamp(TransitionElapsed / TransitionDuration, 0.0f, 1.0f);
	const float EasedAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
	SetEyesOpenAmount(FMath::Lerp(TransitionStartAmount, TransitionTargetAmount, EasedAlpha));

	if (Alpha >= 1.0f)
	{
		CompleteTransition();
	}
}

int32 UBlinkTransitionWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	const int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	const bool bParentEnabled) const
{
	const int32 BaseLayer = Super::NativePaint(
		Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	const float EyelidHeight = LocalSize.Y * 0.5f * (1.0f - EyesOpenAmount);
	if (EyelidHeight <= KINDA_SMALL_NUMBER)
	{
		return BaseLayer;
	}

	constexpr int32 CurveSegments = 48;
	const float SegmentWidth = LocalSize.X / CurveSegments;
	const float CurveDepth = FMath::Min(
		LocalSize.Y * FMath::Max(0.0f, EyelidCurveDepth) * (1.0f - EyesOpenAmount),
		LocalSize.Y * 0.5f - EyelidHeight);

	for (int32 SegmentIndex = 0; SegmentIndex < CurveSegments; ++SegmentIndex)
	{
		const float SegmentCenterAlpha = (static_cast<float>(SegmentIndex) + 0.5f) / CurveSegments;
		const float NormalizedX = SegmentCenterAlpha * 2.0f - 1.0f;
		const float SegmentHeight = EyelidHeight + CurveDepth * NormalizedX * NormalizedX;
		const FVector2D SegmentSize(SegmentWidth + 1.0f, SegmentHeight);
		const float SegmentX = SegmentIndex * SegmentWidth;

		FSlateDrawElement::MakeBox(
			OutDrawElements,
			BaseLayer + 1,
			AllottedGeometry.ToPaintGeometry(SegmentSize, FSlateLayoutTransform(FVector2D(SegmentX, 0.0f))),
			&EyelidBrush,
			ESlateDrawEffect::None,
			FLinearColor::Black);

		FSlateDrawElement::MakeBox(
			OutDrawElements,
			BaseLayer + 1,
			AllottedGeometry.ToPaintGeometry(
				SegmentSize,
				FSlateLayoutTransform(FVector2D(SegmentX, LocalSize.Y - SegmentHeight))),
			&EyelidBrush,
			ESlateDrawEffect::None,
			FLinearColor::Black);
	}

	return BaseLayer + 1;
}

void UBlinkTransitionWidget::StartTransition(const float Duration, const float TargetOpenAmount)
{
	TransitionStartAmount = EyesOpenAmount;
	TransitionTargetAmount = FMath::Clamp(TargetOpenAmount, 0.0f, 1.0f);
	TransitionDuration = FMath::Max(0.0f, Duration);
	TransitionElapsed = 0.0f;
	bTransitionActive = TransitionDuration > 0.0f
		&& !FMath::IsNearlyEqual(TransitionStartAmount, TransitionTargetAmount, KINDA_SMALL_NUMBER);

	if (!bTransitionActive)
	{
		SetEyesOpenAmount(TransitionTargetAmount);
		CompleteTransition();
	}
}

void UBlinkTransitionWidget::CompleteTransition()
{
	bTransitionActive = false;
	SetEyesOpenAmount(TransitionTargetAmount);

	if (IsFullyClosed())
	{
		OnEyesClosed.Broadcast();
	}
	else
	{
		OnEyesOpened.Broadcast();
	}
}
