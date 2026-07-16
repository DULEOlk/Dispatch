#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LevelMusicManager.generated.h"

class UAudioComponent;
class USceneComponent;
class USoundBase;

UENUM(BlueprintType)
enum class ELevelMusicPlaybackState : uint8
{
	Disabled,
	Waiting,
	Playing
};

/**
 * Level-local background music player. Each map owns and configures its own instance.
 * Disabling fades the current track out and stops it. Enabling always starts a newly
 * selected track from the beginning after InitialDelay; it never resumes old progress.
 */
UCLASS(Blueprintable)
class DISPATCH_API ALevelMusicManager : public AActor
{
	GENERATED_BODY()

public:
	ALevelMusicManager();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Audio|Level Music|Components")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Audio|Level Music|Components")
	TObjectPtr<UAudioComponent> MusicComponent = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music")
	TArray<TObjectPtr<USoundBase>> Tracks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music")
	bool bAutoStart = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music|Timing", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float InitialDelay = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music|Timing", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float TimeBetweenTracks = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float Volume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music|Fading", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FadeInDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music|Fading", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FadeOutDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Level Music")
	bool bAvoidImmediateRepeat = true;

	/** Enables a fresh random track or fades the current track out and stops it. */
	UFUNCTION(BlueprintCallable, Category = "Audio|Level Music")
	void SetMusicEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Audio|Level Music")
	bool IsMusicEnabled() const { return bMusicEnabled; }

	UFUNCTION(BlueprintPure, Category = "Audio|Level Music")
	ELevelMusicPlaybackState GetPlaybackState() const { return PlaybackState; }

	/** Chooses a valid playlist index and can exclude the previously selected index. */
	static int32 ChooseTrackIndex(int32 TrackCount, int32 LastIndex, bool bAvoidRepeat);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleTrackFinished();

	void ScheduleNextTrack(float Delay);
	void PlayNextTrack();
	void ClearPlaybackTimer();

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Audio|Level Music", meta = (AllowPrivateAccess = "true"))
	ELevelMusicPlaybackState PlaybackState = ELevelMusicPlaybackState::Disabled;

	FTimerHandle PlaybackTimerHandle;
	int32 LastTrackIndex = INDEX_NONE;
	bool bMusicEnabled = false;
};

