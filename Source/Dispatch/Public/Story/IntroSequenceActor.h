a#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/IntroTypes.h"
#include "IntroSequenceActor.generated.h"

class APlayerController;
class UAudioComponent;
class USceneComponent;
class USoundBase;
class UIntroSlideshowWidget;

UENUM(BlueprintType)
enum class EIntroSequenceState : uint8
{
	None,
	FadeIn,
	Hold,
	CameraMove,
	FadeOut,
	Finished
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIntroFinishedSignature);

UCLASS(Blueprintable)
class DISPATCH_API AIntroSequenceActor : public AActor
{
	GENERATED_BODY()

public:
	AIntroSequenceActor();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Intro|Components")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story|Intro|Components")
	TObjectPtr<UAudioComponent> MusicComponent = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro")
	TArray<FIntroSlideData> Slides;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro")
	TSubclassOf<UIntroSlideshowWidget> WidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro")
	TObjectPtr<USoundBase> IntroMusic = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FadeInDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float FadeOutDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Intro")
	bool bAutoStart = true;

	UPROPERTY(BlueprintAssignable, Category = "Story|Intro")
	FIntroFinishedSignature OnIntroFinished;

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void StartIntro();

	UFUNCTION(BlueprintCallable, Category = "Story|Intro")
	void EndIntro();

protected:
	virtual void BeginPlay() override;

private:
	void ShowCurrentSlide();
	void AdvanceSlide();
	void ChangePhase(EIntroSequenceState NewState);
	bool HasCameraBeats() const;
	float GetHoldDuration() const;
	void ActivateCameraBeat(int32 BeatIndex);
	bool ConsumePhaseTime(float Duration, float& RemainingTime);
	void FinishFailedStart(const TCHAR* Reason);

	UPROPERTY(Transient)
	TObjectPtr<UIntroSlideshowWidget> SlideshowWidget = nullptr;

	TWeakObjectPtr<APlayerController> CachedPlayerController;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Story|Intro", meta = (AllowPrivateAccess = "true"))
	EIntroSequenceState CurrentState = EIntroSequenceState::None;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Story|Intro", meta = (AllowPrivateAccess = "true"))
	int32 CurrentSlideIndex = INDEX_NONE;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Story|Intro", meta = (AllowPrivateAccess = "true"))
	int32 CurrentCameraBeatIndex = INDEX_NONE;

	float PhaseElapsedTime = 0.0f;
	bool bIsPlaying = false;
};
