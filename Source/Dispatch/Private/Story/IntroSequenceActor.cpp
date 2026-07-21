#include "Story/IntroSequenceActor.h"

#include "Blueprint/UserWidget.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Story/IntroSlideshowWidget.h"
#include "Story/StoryDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogIntroSequence, Log, All);

AIntroSequenceActor::AIntroSequenceActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	MusicComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicComponent"));
	MusicComponent->SetupAttachment(SceneRoot);
	MusicComponent->bAutoActivate = false;
	MusicComponent->bAllowSpatialization = false;
	MusicComponent->SetUISound(true);
}

void AIntroSequenceActor::BeginPlay()
{
	Super::BeginPlay();

	SetActorTickEnabled(false);
	if (const AStoryDirector* StoryDirector = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(this, AStoryDirector::StaticClass()));
		IsValid(StoryDirector) && StoryDirector->ShouldSkipOpeningForDebug())
	{
		UE_LOG(LogIntroSequence, Log, TEXT("Intro auto-start skipped by the active story debug preset."));
		return;
	}

	if (bAutoStart)
	{
		StartIntro();
	}
}

void AIntroSequenceActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsPlaying)
	{
		return;
	}

	if (!Slides.IsValidIndex(CurrentSlideIndex))
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("Tick failed: slide index %d is out of bounds for %d slides."), CurrentSlideIndex, Slides.Num());
		EndIntro();
		return;
	}

	if (!IsValid(SlideshowWidget))
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("Tick failed: slideshow widget became invalid."));
		EndIntro();
		return;
	}

	float RemainingTime = FMath::Max(0.0f, DeltaSeconds);
	int32 CameraBeatCount = 0;
	for (const FIntroSlideData& Slide : Slides)
	{
		CameraBeatCount += Slide.CameraBeats.Num();
	}
	const int32 TransitionLimit = FMath::Max(4, Slides.Num() * 3 + CameraBeatCount * 2 + 4);
	for (int32 TransitionCount = 0; TransitionCount < TransitionLimit && bIsPlaying; ++TransitionCount)
	{
		bool bPhaseCompleted = false;

		switch (CurrentState)
		{
		case EIntroSequenceState::FadeIn:
		{
			const float Duration = FMath::Max(0.0f, FadeInDuration);
			bPhaseCompleted = ConsumePhaseTime(Duration, RemainingTime);
			const float Opacity = Duration <= 0.0f ? 1.0f : PhaseElapsedTime / Duration;
			SlideshowWidget->SetVisualOpacity(Opacity);
			if (bPhaseCompleted)
			{
				SlideshowWidget->SetVisualOpacity(1.0f);
				ChangePhase(EIntroSequenceState::Hold);
			}
			break;
		}

		case EIntroSequenceState::Hold:
		{
			const float Duration = GetHoldDuration();
			bPhaseCompleted = ConsumePhaseTime(Duration, RemainingTime);
			if (bPhaseCompleted)
			{
				if (SlideshowWidget->IsTypewriterActive())
				{
					bPhaseCompleted = false;
					break;
				}

				const bool bHasNextBeat = HasCameraBeats()
					&& Slides[CurrentSlideIndex].CameraBeats.IsValidIndex(CurrentCameraBeatIndex + 1);
				ChangePhase(bHasNextBeat ? EIntroSequenceState::CameraMove : EIntroSequenceState::FadeOut);
			}
			break;
		}

		case EIntroSequenceState::CameraMove:
		{
			const FIntroSlideData& Slide = Slides[CurrentSlideIndex];
			const int32 TargetBeatIndex = CurrentCameraBeatIndex + 1;
			if (!Slide.CameraBeats.IsValidIndex(CurrentCameraBeatIndex) || !Slide.CameraBeats.IsValidIndex(TargetBeatIndex))
			{
				UE_LOG(LogIntroSequence, Warning, TEXT("CameraMove failed: camera beat indices %d -> %d are invalid."), CurrentCameraBeatIndex, TargetBeatIndex);
				EndIntro();
				return;
			}

			const FIntroCameraBeat& SourceBeat = Slide.CameraBeats[CurrentCameraBeatIndex];
			const FIntroCameraBeat& TargetBeat = Slide.CameraBeats[TargetBeatIndex];
			const float Duration = FMath::Max(0.0f, TargetBeat.MoveDuration);
			bPhaseCompleted = ConsumePhaseTime(Duration, RemainingTime);
			const float Progress = Duration <= 0.0f ? 1.0f : PhaseElapsedTime / Duration;
			const float EasedProgress = FMath::InterpEaseInOut(0.0f, 1.0f, Progress, 2.0f);
			SlideshowWidget->SetIllustrationTransform(
				FMath::Lerp(SourceBeat.TargetOffset, TargetBeat.TargetOffset, EasedProgress),
				FMath::Lerp(SourceBeat.TargetScale, TargetBeat.TargetScale, EasedProgress));

			if (bPhaseCompleted)
			{
				CurrentCameraBeatIndex = TargetBeatIndex;
				ActivateCameraBeat(CurrentCameraBeatIndex);
				ChangePhase(EIntroSequenceState::Hold);
			}
			break;
		}

		case EIntroSequenceState::FadeOut:
		{
			const float Duration = FMath::Max(0.0f, FadeOutDuration);
			bPhaseCompleted = ConsumePhaseTime(Duration, RemainingTime);
			const float Opacity = Duration <= 0.0f ? 0.0f : 1.0f - (PhaseElapsedTime / Duration);
			SlideshowWidget->SetVisualOpacity(Opacity);
			if (bPhaseCompleted)
			{
				SlideshowWidget->SetVisualOpacity(0.0f);
				AdvanceSlide();
			}
			break;
		}

		case EIntroSequenceState::None:
		case EIntroSequenceState::Finished:
		default:
			return;
		}

		if (!bPhaseCompleted)
		{
			return;
		}
	}

	if (bIsPlaying)
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("Tick stopped after exceeding the phase transition safety limit."));
		EndIntro();
	}
}

void AIntroSequenceActor::StartIntro()
{
	if (bIsPlaying)
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("StartIntro ignored: an intro is already playing."));
		return;
	}

	if (Slides.IsEmpty())
	{
		FinishFailedStart(TEXT("no slides are configured"));
		return;
	}

	if (!IsValid(WidgetClass.Get()))
	{
		FinishFailedStart(TEXT("WidgetClass is invalid"));
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (!IsValid(PlayerController))
	{
		FinishFailedStart(TEXT("PlayerController 0 is invalid"));
		return;
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		FinishFailedStart(TEXT("World is invalid"));
		return;
	}

	UIntroSlideshowWidget* NewWidget = CreateWidget<UIntroSlideshowWidget>(World, WidgetClass);
	if (!IsValid(NewWidget))
	{
		FinishFailedStart(TEXT("WidgetClass could not create an intro widget"));
		return;
	}

	if (IsValid(SlideshowWidget))
	{
		SlideshowWidget->RemoveFromParent();
	}

	SlideshowWidget = NewWidget;
	SlideshowWidget->AddToViewport(100);
	CachedPlayerController = PlayerController;
	CurrentSlideIndex = 0;
	PhaseElapsedTime = 0.0f;
	bIsPlaying = true;

	PlayerController->SetCinematicMode(true, false, false, true, true);

	if (IsValid(MusicComponent))
	{
		USoundBase* Music = IsValid(IntroMusic.Get()) ? IntroMusic.Get() : nullptr;
		MusicComponent->SetSound(Music);
		if (IsValid(Music))
		{
			MusicComponent->FadeIn(FMath::Max(0.0f, FadeInDuration), 1.0f);
		}
	}

	SetActorTickEnabled(true);
	ShowCurrentSlide();
	UE_LOG(LogIntroSequence, Log, TEXT("Intro started with %d slide(s)."), Slides.Num());
}

void AIntroSequenceActor::EndIntro()
{
	if (!bIsPlaying)
	{
		UE_LOG(LogIntroSequence, Verbose, TEXT("EndIntro ignored: no intro is playing."));
		return;
	}

	bIsPlaying = false;
	SetActorTickEnabled(false);

	if (IsValid(MusicComponent) && IsValid(MusicComponent->Sound))
	{
		MusicComponent->FadeOut(FMath::Max(0.0f, FadeOutDuration), 0.0f);
	}

	if (IsValid(SlideshowWidget))
	{
		SlideshowWidget->ClearSlide();
		SlideshowWidget->RemoveFromParent();
	}
	SlideshowWidget = nullptr;

	if (APlayerController* PlayerController = CachedPlayerController.Get(); IsValid(PlayerController))
	{
		PlayerController->SetCinematicMode(false, false, false, true, true);
	}
	CachedPlayerController.Reset();

	CurrentSlideIndex = INDEX_NONE;
	CurrentCameraBeatIndex = INDEX_NONE;
	ChangePhase(EIntroSequenceState::Finished);
	UE_LOG(LogIntroSequence, Log, TEXT("Intro finished."));
	OnIntroFinished.Broadcast();
}

void AIntroSequenceActor::ShowCurrentSlide()
{
	if (!bIsPlaying)
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("ShowCurrentSlide ignored: no intro is playing."));
		return;
	}

	if (!Slides.IsValidIndex(CurrentSlideIndex))
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("ShowCurrentSlide failed: slide index %d is out of bounds for %d slides."), CurrentSlideIndex, Slides.Num());
		EndIntro();
		return;
	}

	if (!IsValid(SlideshowWidget))
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("ShowCurrentSlide failed: slideshow widget is invalid."));
		EndIntro();
		return;
	}

	const FIntroSlideData& Slide = Slides[CurrentSlideIndex];
	CurrentCameraBeatIndex = INDEX_NONE;
	if (!Slide.CameraBeats.IsEmpty())
	{
		FIntroSlideData DisplaySlide = Slide;
		DisplaySlide.Caption = FText::GetEmpty();
		SlideshowWidget->SetSlide(DisplaySlide);
	}
	else
	{
		SlideshowWidget->SetSlide(Slide);
	}
	SlideshowWidget->SetVisualOpacity(0.0f);

	if (!Slide.CameraBeats.IsEmpty())
	{
		CurrentCameraBeatIndex = 0;
		const FIntroCameraBeat& FirstBeat = Slide.CameraBeats[0];
		SlideshowWidget->SetIllustrationTransform(FirstBeat.TargetOffset, FirstBeat.TargetScale);
		ActivateCameraBeat(CurrentCameraBeatIndex);
	}
	else if (IsValid(Slide.SlideSound.Get()))
	{
		UGameplayStatics::PlaySound2D(this, Slide.SlideSound.Get());
	}

	ChangePhase(EIntroSequenceState::FadeIn);
	UE_LOG(LogIntroSequence, Log, TEXT("Showing intro slide %d of %d."), CurrentSlideIndex + 1, Slides.Num());
}

void AIntroSequenceActor::AdvanceSlide()
{
	if (!bIsPlaying)
	{
		return;
	}

	if (!Slides.IsValidIndex(CurrentSlideIndex))
	{
		UE_LOG(LogIntroSequence, Warning, TEXT("AdvanceSlide failed: slide index %d is out of bounds for %d slides."), CurrentSlideIndex, Slides.Num());
		EndIntro();
		return;
	}

	++CurrentSlideIndex;
	if (Slides.IsValidIndex(CurrentSlideIndex))
	{
		ShowCurrentSlide();
		return;
	}

	EndIntro();
}

bool AIntroSequenceActor::HasCameraBeats() const
{
	return Slides.IsValidIndex(CurrentSlideIndex) && !Slides[CurrentSlideIndex].CameraBeats.IsEmpty();
}

float AIntroSequenceActor::GetHoldDuration() const
{
	if (HasCameraBeats() && Slides[CurrentSlideIndex].CameraBeats.IsValidIndex(CurrentCameraBeatIndex))
	{
		return FMath::Max(0.0f, Slides[CurrentSlideIndex].CameraBeats[CurrentCameraBeatIndex].HoldDuration);
	}

	return Slides.IsValidIndex(CurrentSlideIndex)
		? FMath::Max(0.0f, Slides[CurrentSlideIndex].HoldDuration)
		: 0.0f;
}

void AIntroSequenceActor::ActivateCameraBeat(const int32 BeatIndex)
{
	if (!IsValid(SlideshowWidget) || !Slides.IsValidIndex(CurrentSlideIndex)
		|| !Slides[CurrentSlideIndex].CameraBeats.IsValidIndex(BeatIndex))
	{
		return;
	}

	const FIntroCameraBeat& Beat = Slides[CurrentSlideIndex].CameraBeats[BeatIndex];
	SlideshowWidget->SetCaption(Beat.Caption);
	if (IsValid(Beat.BeatSound.Get()))
	{
		UGameplayStatics::PlaySound2D(this, Beat.BeatSound.Get());
	}
}

void AIntroSequenceActor::ChangePhase(const EIntroSequenceState NewState)
{
	CurrentState = NewState;
	PhaseElapsedTime = 0.0f;
}

bool AIntroSequenceActor::ConsumePhaseTime(const float Duration, float& RemainingTime)
{
	const float SafeDuration = FMath::Max(0.0f, Duration);
	if (SafeDuration <= 0.0f)
	{
		PhaseElapsedTime = 0.0f;
		return true;
	}

	const float TimeUntilPhaseEnd = FMath::Max(0.0f, SafeDuration - PhaseElapsedTime);
	const float ConsumedTime = FMath::Min(FMath::Max(0.0f, RemainingTime), TimeUntilPhaseEnd);
	PhaseElapsedTime += ConsumedTime;
	RemainingTime -= ConsumedTime;

	if (PhaseElapsedTime + KINDA_SMALL_NUMBER >= SafeDuration)
	{
		PhaseElapsedTime = SafeDuration;
		return true;
	}

	return false;
}

void AIntroSequenceActor::FinishFailedStart(const TCHAR* Reason)
{
	bIsPlaying = false;
	SetActorTickEnabled(false);
	CurrentSlideIndex = INDEX_NONE;
	CurrentCameraBeatIndex = INDEX_NONE;
	ChangePhase(EIntroSequenceState::Finished);
	UE_LOG(LogIntroSequence, Warning, TEXT("StartIntro failed: %s."), Reason);
	OnIntroFinished.Broadcast();
}
