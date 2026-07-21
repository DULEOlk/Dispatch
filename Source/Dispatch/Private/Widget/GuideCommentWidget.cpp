#include "Widget/GuideCommentWidget.h"

#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void UGuideCommentWidget::NativeConstruct()
{
	Super::NativeConstruct();
	DismissComment();
}

void UGuideCommentWidget::NativeDestruct()
{
	StopTypewriter();
	Super::NativeDestruct();
}

void UGuideCommentWidget::PresentComment(
	const FText& Comment,
	const float TypeSpeed,
	USoundBase* TypeSound,
	const int32 SoundEveryChars,
	const float TypeSoundVolume)
{
	StopTypewriter();
	FullCommentString = Comment.ToString();
	CurrentCharIndex = 0;
	ActiveTypeSound = TypeSound;
	ActiveSoundEveryChars = FMath::Max(1, SoundEveryChars);
	ActiveTypeSoundVolume = FMath::Max(0.0f, TypeSoundVolume);

	if (Text_Comment)
	{
		Text_Comment->SetText(FText::GetEmpty());
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Border_CommentBox)
	{
		Border_CommentBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	if (FullCommentString.IsEmpty())
	{
		DismissComment();
		return;
	}

	const float Interval = FMath::Max(0.0f, TypeSpeed);
	if (Interval <= 0.0f)
	{
		CurrentCharIndex = FullCommentString.Len();
		if (Text_Comment)
		{
			Text_Comment->SetText(FText::FromString(FullCommentString));
		}
		return;
	}

	bTypewriterActive = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			TypeTimerHandle,
			this,
			&UGuideCommentWidget::AdvanceTypewriter,
			Interval,
			true);
	}
}

void UGuideCommentWidget::DismissComment()
{
	StopTypewriter();
	FullCommentString.Reset();
	CurrentCharIndex = 0;
	ActiveTypeSound = nullptr;
	ActiveTypeSoundVolume = 0.45f;
	if (Text_Comment)
	{
		Text_Comment->SetText(FText::GetEmpty());
	}
	if (bKeepFrameVisibleWhenEmpty)
	{
		ShowEmptyFrame();
		return;
	}
	if (Border_CommentBox)
	{
		Border_CommentBox->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetVisibility(ESlateVisibility::Collapsed);
}

void UGuideCommentWidget::ShowEmptyFrame()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Border_CommentBox)
	{
		Border_CommentBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UGuideCommentWidget::AdvanceTypewriter()
{
	if (!bTypewriterActive)
	{
		return;
	}
	if (CurrentCharIndex >= FullCommentString.Len())
	{
		StopTypewriter();
		return;
	}

	++CurrentCharIndex;
	if (Text_Comment)
	{
		Text_Comment->SetText(FText::FromString(FullCommentString.Left(CurrentCharIndex)));
	}
	if (ActiveTypeSound && CurrentCharIndex % ActiveSoundEveryChars == 0)
	{
		UGameplayStatics::PlaySound2D(this, ActiveTypeSound, ActiveTypeSoundVolume);
	}
	if (CurrentCharIndex >= FullCommentString.Len())
	{
		StopTypewriter();
	}
}

void UGuideCommentWidget::StopTypewriter()
{
	bTypewriterActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TypeTimerHandle);
	}
	TypeTimerHandle.Invalidate();
}
