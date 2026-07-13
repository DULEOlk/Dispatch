#include "Story/IntroSlideshowWidget.h"

#include "Components/AudioComponent.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Containers/StringConv.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void UIntroSlideshowWidget::SetSlide(const FIntroSlideData& Slide)
{
	SetIllustrationTransform(FVector2D::ZeroVector, 1.0f);
	if (IsValid(Image_Illustration))
	{
		UTexture2D* Illustration = IsValid(Slide.Illustration.Get()) ? Slide.Illustration.Get() : nullptr;
		Image_Illustration->SetBrushFromTexture(Illustration);
	}

	SetCaption(Slide.Caption);
}

void UIntroSlideshowWidget::SetCaption(const FText& Caption)
{
	StopTypewriter();
	FullCaptionString = Caption.ToString();
	CurrentCaptionIndex = 0;

	if (!IsValid(Text_Caption))
	{
		return;
	}

	if (FullCaptionString.IsEmpty())
	{
		Text_Caption->SetText(FText::GetEmpty());
		Text_Caption->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	Text_Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (!bEnableTypewriter || TypewriterInterval <= 0.0f || !IsValid(GetWorld()))
	{
		ShowCaptionImmediately();
		return;
	}

	Text_Caption->SetText(FText::GetEmpty());
	PlayTypewriterSound();
	UpdateTypewriterText();
	if (CurrentCaptionIndex < FullCaptionString.Len())
	{
		GetWorld()->GetTimerManager().SetTimer(
			TypewriterTimerHandle,
			this,
			&UIntroSlideshowWidget::UpdateTypewriterText,
			FMath::Max(0.001f, TypewriterInterval),
			true);
	}
}

void UIntroSlideshowWidget::UpdateTypewriterText()
{
	if (!IsValid(Text_Caption) || CurrentCaptionIndex >= FullCaptionString.Len())
	{
		StopTypewriter();
		return;
	}

	const int32 CharacterStart = CurrentCaptionIndex;
	++CurrentCaptionIndex;
	if (StringConv::IsHighSurrogate(FullCaptionString[CharacterStart])
		&& CurrentCaptionIndex < FullCaptionString.Len()
		&& StringConv::IsLowSurrogate(FullCaptionString[CurrentCaptionIndex]))
	{
		++CurrentCaptionIndex;
	}

	Text_Caption->SetText(FText::FromString(FullCaptionString.Left(CurrentCaptionIndex)));
	if (CurrentCaptionIndex >= FullCaptionString.Len())
	{
		StopTypewriter();
	}
}

void UIntroSlideshowWidget::PlayTypewriterSound()
{
	if (!IsValid(TypewriterSound.Get()))
	{
		return;
	}

	if (IsValid(TypewriterAudioComponent) && TypewriterAudioComponent->IsPlaying())
	{
		return;
	}

	TypewriterAudioComponent = UGameplayStatics::SpawnSound2D(
		this,
		TypewriterSound.Get(),
		1.0f,
		1.0f,
		0.0f,
		nullptr,
		false,
		true);
}

bool UIntroSlideshowWidget::IsTypewriterActive() const
{
	if (const UWorld* World = GetWorld(); IsValid(World))
	{
		return World->GetTimerManager().IsTimerActive(TypewriterTimerHandle);
	}
	return false;
}

void UIntroSlideshowWidget::StopTypewriter()
{
	if (UWorld* World = GetWorld(); IsValid(World))
	{
		World->GetTimerManager().ClearTimer(TypewriterTimerHandle);
	}
	else
	{
		TypewriterTimerHandle.Invalidate();
	}
}

void UIntroSlideshowWidget::ShowCaptionImmediately()
{
	if (IsValid(Text_Caption))
	{
		Text_Caption->SetText(FText::FromString(FullCaptionString));
	}
	CurrentCaptionIndex = FullCaptionString.Len();
}

void UIntroSlideshowWidget::NativeDestruct()
{
	StopTypewriter();
	TypewriterAudioComponent = nullptr;
	Super::NativeDestruct();
}

void UIntroSlideshowWidget::SetIllustrationTransform(const FVector2D Offset, const float Scale)
{
	if (IsValid(Image_Illustration))
	{
		const float SafeScale = FMath::Max(1.0f, Scale);
		Image_Illustration->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Image_Illustration->SetRenderTranslation(Offset);
		Image_Illustration->SetRenderScale(FVector2D(SafeScale, SafeScale));
	}
}

void UIntroSlideshowWidget::SetVisualOpacity(const float Opacity)
{
	const float ClampedOpacity = FMath::Clamp(Opacity, 0.0f, 1.0f);
	if (IsValid(Image_Illustration))
	{
		Image_Illustration->SetRenderOpacity(ClampedOpacity);
	}

	if (IsValid(Text_Caption))
	{
		Text_Caption->SetRenderOpacity(ClampedOpacity);
	}
}

void UIntroSlideshowWidget::ClearSlide()
{
	StopTypewriter();
	FullCaptionString.Reset();
	CurrentCaptionIndex = 0;

	if (IsValid(Image_Illustration))
	{
		Image_Illustration->SetBrushFromTexture(nullptr);
	}

	SetCaption(FText::GetEmpty());
	SetIllustrationTransform(FVector2D::ZeroVector, 1.0f);
	SetVisualOpacity(0.0f);
}
