#include "Widget/StoryHUDMessageWidget.h"

#include "Components/TextBlock.h"

void UStoryHUDMessageWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Collapsed);
	SetRenderOpacity(0.0f);
	bIsFading = false;
}

void UStoryHUDMessageWidget::ShowMessage(const FText& Message, const float FadeInDuration)
{
	if (Text_Message)
	{
		Text_Message->SetText(Message);
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);
	StartOpacityFade(1.0f, FadeInDuration);
}

void UStoryHUDMessageWidget::BeginHideMessage(const float FadeOutDuration)
{
	if (GetVisibility() != ESlateVisibility::Collapsed)
	{
		StartOpacityFade(0.0f, FadeOutDuration);
	}
}

void UStoryHUDMessageWidget::FinishHideMessage()
{
	bIsFading = false;
	SetRenderOpacity(0.0f);
	SetVisibility(ESlateVisibility::Collapsed);
}

void UStoryHUDMessageWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bIsFading)
	{
		return;
	}

	FadeElapsed += InDeltaTime;
	const float Alpha = FadeDuration > 0.0f
		? FMath::Clamp(FadeElapsed / FadeDuration, 0.0f, 1.0f)
		: 1.0f;
	SetRenderOpacity(FMath::Lerp(FadeStartOpacity, FadeTargetOpacity, Alpha));
	if (Alpha >= 1.0f)
	{
		bIsFading = false;
	}
}

void UStoryHUDMessageWidget::StartOpacityFade(const float TargetOpacity, const float Duration)
{
	FadeStartOpacity = GetRenderOpacity();
	FadeTargetOpacity = FMath::Clamp(TargetOpacity, 0.0f, 1.0f);
	FadeElapsed = 0.0f;
	FadeDuration = FMath::Max(0.0f, Duration);

	if (FadeDuration <= 0.0f)
	{
		SetRenderOpacity(FadeTargetOpacity);
		bIsFading = false;
		return;
	}

	bIsFading = true;
}
