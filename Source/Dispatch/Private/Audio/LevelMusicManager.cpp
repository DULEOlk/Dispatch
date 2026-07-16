#include "Audio/LevelMusicManager.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogLevelMusic, Log, All);

ALevelMusicManager::ALevelMusicManager()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	MusicComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicComponent"));
	MusicComponent->SetupAttachment(SceneRoot);
	MusicComponent->bAutoActivate = false;
	MusicComponent->bAllowSpatialization = false;
	MusicComponent->SetUISound(true);
}

void ALevelMusicManager::BeginPlay()
{
	Super::BeginPlay();

	if (IsValid(MusicComponent))
	{
		MusicComponent->OnAudioFinished.AddUniqueDynamic(this, &ALevelMusicManager::HandleTrackFinished);
	}

	if (bAutoStart)
	{
		SetMusicEnabled(true);
	}
}

void ALevelMusicManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearPlaybackTimer();
	if (IsValid(MusicComponent))
	{
		MusicComponent->OnAudioFinished.RemoveDynamic(this, &ALevelMusicManager::HandleTrackFinished);
		MusicComponent->Stop();
	}
	bMusicEnabled = false;
	PlaybackState = ELevelMusicPlaybackState::Disabled;

	Super::EndPlay(EndPlayReason);
}

void ALevelMusicManager::SetMusicEnabled(const bool bEnabled)
{
	if (bEnabled == bMusicEnabled)
	{
		return;
	}

	ClearPlaybackTimer();
	bMusicEnabled = bEnabled;

	if (!bMusicEnabled)
	{
		PlaybackState = ELevelMusicPlaybackState::Disabled;
		if (IsValid(MusicComponent) && MusicComponent->IsPlaying())
		{
			const float Duration = FMath::Max(0.0f, FadeOutDuration);
			if (Duration > 0.0f)
			{
				MusicComponent->FadeOut(Duration, 0.0f);
			}
			else
			{
				MusicComponent->Stop();
			}
		}
		return;
	}

	// A previous disable may still be fading. Enabling is a fresh session, never a resume.
	if (IsValid(MusicComponent))
	{
		MusicComponent->Stop();
	}
	ScheduleNextTrack(FMath::Max(0.0f, InitialDelay));
}

int32 ALevelMusicManager::ChooseTrackIndex(const int32 TrackCount, const int32 LastIndex, const bool bAvoidRepeat)
{
	if (TrackCount <= 0)
	{
		return INDEX_NONE;
	}

	if (TrackCount == 1)
	{
		return 0;
	}

	if (!bAvoidRepeat || LastIndex < 0 || LastIndex >= TrackCount)
	{
		return FMath::RandRange(0, TrackCount - 1);
	}

	int32 SelectedIndex = FMath::RandRange(0, TrackCount - 2);
	if (SelectedIndex >= LastIndex)
	{
		++SelectedIndex;
	}
	return SelectedIndex;
}

void ALevelMusicManager::HandleTrackFinished()
{
	if (!bMusicEnabled || PlaybackState != ELevelMusicPlaybackState::Playing)
	{
		return;
	}

	ScheduleNextTrack(FMath::Max(0.0f, TimeBetweenTracks));
}

void ALevelMusicManager::ScheduleNextTrack(const float Delay)
{
	if (!bMusicEnabled)
	{
		return;
	}

	PlaybackState = ELevelMusicPlaybackState::Waiting;
	if (Delay <= 0.0f)
	{
		PlayNextTrack();
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PlaybackTimerHandle,
			this,
			&ALevelMusicManager::PlayNextTrack,
			Delay,
			false);
	}
	else
	{
		UE_LOG(LogLevelMusic, Warning, TEXT("Cannot schedule level music without a valid world."));
		bMusicEnabled = false;
		PlaybackState = ELevelMusicPlaybackState::Disabled;
	}
}

void ALevelMusicManager::PlayNextTrack()
{
	ClearPlaybackTimer();
	if (!bMusicEnabled || !IsValid(MusicComponent))
	{
		return;
	}

	TArray<int32> ValidTrackIndices;
	ValidTrackIndices.Reserve(Tracks.Num());
	for (int32 TrackIndex = 0; TrackIndex < Tracks.Num(); ++TrackIndex)
	{
		if (IsValid(Tracks[TrackIndex]))
		{
			ValidTrackIndices.Add(TrackIndex);
		}
	}

	if (ValidTrackIndices.IsEmpty())
	{
		UE_LOG(LogLevelMusic, Warning, TEXT("Level music was enabled, but no valid tracks are configured."));
		bMusicEnabled = false;
		PlaybackState = ELevelMusicPlaybackState::Disabled;
		return;
	}

	const int32 PreviousCandidateIndex = ValidTrackIndices.IndexOfByKey(LastTrackIndex);
	const int32 CandidateIndex = ChooseTrackIndex(
		ValidTrackIndices.Num(), PreviousCandidateIndex, bAvoidImmediateRepeat);
	if (!ValidTrackIndices.IsValidIndex(CandidateIndex))
	{
		bMusicEnabled = false;
		PlaybackState = ELevelMusicPlaybackState::Disabled;
		return;
	}

	LastTrackIndex = ValidTrackIndices[CandidateIndex];
	USoundBase* SelectedTrack = Tracks[LastTrackIndex].Get();
	MusicComponent->Stop();
	MusicComponent->SetSound(SelectedTrack);
	PlaybackState = ELevelMusicPlaybackState::Playing;
	MusicComponent->FadeIn(
		FMath::Max(0.0f, FadeInDuration),
		FMath::Max(0.0f, Volume));
}

void ALevelMusicManager::ClearPlaybackTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PlaybackTimerHandle);
	}
}

