#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "PrisonArrivalSequenceActor.generated.h"

class ADayNightManager;
class ACameraActor;
class AIntroSequenceActor;
class ANPCCharacter;
class APlayerCharacter;
class APlayerController;
class UBlinkTransitionWidget;
class UPrisonArrivalSubtitleWidget;
class UPlayerHUDWidget;
class UAnimSequence;
class USoundBase;

UENUM(BlueprintType)
enum class EPrisonArrivalState : uint8
{
	WaitingForIntro,
	OpeningForEscort,
	EscortWalk,
	ClosingForCage,
	CageBlackout,
	OpeningInCage,
	GuardSubtitle,
	ClosingForMorning,
	MorningBlackout,
	FinalOpening,
	Finished,
	Aborted
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPrisonArrivalSequenceSignature);

UCLASS(Blueprintable)
class DISPATCH_API APrisonArrivalSequenceActor : public AActor
{
	GENERATED_BODY()

public:
	APrisonArrivalSequenceActor();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<AIntroSequenceActor> IntroSequence = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<ANPCCharacter> GuardNPC = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard")
	TObjectPtr<AActor> GuardWalkStartMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard")
	TObjectPtr<AActor> GuardWalkEndMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard")
	TObjectPtr<AActor> GuardCageMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<AActor> WalkStartMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<AActor> WalkEndMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<AActor> CageMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<AActor> CageCameraMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<AActor> GuardAfterSequenceMarker = nullptr;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival|References")
	TObjectPtr<ADayNightManager> DayNightManager = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Day Night")
	bool bStartArrivalAtNight = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Audio")
	TObjectPtr<USoundBase> CageCloseSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Audio")
	TObjectPtr<USoundBase> FootstepSound = nullptr;

	/** Starts the level-local music manager after the sequence restores player control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Audio")
	bool bStartLevelMusicOnFinish = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Audio", meta = (ClampMin = "0.0"))
	float FootstepVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Animation")
	TObjectPtr<UAnimSequence> GuardWalkAnimation = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Animation")
	TObjectPtr<UAnimSequence> GuardIdleAnimation = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Audio")
	TObjectPtr<USoundBase> GuardFootstepSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Audio", meta = (ClampMin = "0.0"))
	float GuardFootstepVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Audio", meta = (ClampMin = "1.0"))
	float GuardStepDistance = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Audio")
	TObjectPtr<USoundBase> EscortGuardDialogueSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Guard|Audio")
	TObjectPtr<USoundBase> GuardDialogueSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Camera", meta = (ClampMin = "1.0"))
	float StepDistance = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Camera", meta = (ClampMin = "0.0"))
	float WalkBobHeight = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Camera", meta = (ClampMin = "0.0"))
	float WalkBobSideAmount = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Camera", meta = (ClampMin = "0.0"))
	float WalkBobRollAmount = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Dialogue", meta = (MultiLine = "true"))
	FText EscortGuardSubtitle = NSLOCTEXT("PrisonArrival", "DefaultEscortGuardSubtitle", "Keep moving.");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Dialogue")
	TSubclassOf<UPrisonArrivalSubtitleWidget> SubtitleWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Dialogue", meta = (MultiLine = "true"))
	FText GuardSubtitle = NSLOCTEXT("PrisonArrival", "DefaultGuardSubtitle", "Get some sleep. Work starts at first light.");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float FirstOpenDuration = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float EscortWalkDuration = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float CageCloseDuration = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float CageBlackoutHoldDuration = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float CageOpenDuration = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float GuardSubtitleDuration = 2.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float MorningCloseDuration = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float MorningBlackoutHoldDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Timing", meta = (ClampMin = "0.0"))
	float FinalOpenDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Visual", meta = (ClampMin = "0.0"))
	float FirstAwakeningBlurStrength = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Visual", meta = (ClampMin = "0.0"))
	float CageAwakeningBlurStrength = 8.0f;

	UPROPERTY(BlueprintAssignable, Category = "Story|Prison Arrival")
	FPrisonArrivalSequenceSignature OnSequenceFinished;

	/** Generic signal sent to the root story tree after this sequence finishes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Flow")
	FGameplayTag CompletionSignal;

	/** Generic signal sent when the final morning blackout begins, before its hold duration elapses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story|Prison Arrival|Flow")
	FGameplayTag MorningBlackoutSignal;

	UFUNCTION(BlueprintCallable, Category = "Story|Prison Arrival")
	bool StartSequence();

	UFUNCTION(BlueprintCallable, Category = "Story|Prison Arrival")
	void AbortSequence();

	UFUNCTION(BlueprintPure, Category = "Story|Prison Arrival")
	EPrisonArrivalState GetCurrentState() const { return CurrentState; }

	UFUNCTION(BlueprintPure, Category = "Story|Prison Arrival")
	bool IsSequencePlaying() const { return bSequencePlaying; }

	UFUNCTION(BlueprintPure, Category = "Story|Prison Arrival")
	float GetEscortMotionDuration() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleIntroFinished();

	UFUNCTION()
	void HandleEyesOpened();

	UFUNCTION()
	void HandleEyesClosed();

	void ChangeState(EPrisonArrivalState NewState);
	void BeginClosingForCage();
	void EnterCageBlackout();
	void BeginOpeningInCage();
	void BeginGuardEscort();
	void UpdateGuardEscort(float Alpha);
	void PlaceGuardAtMarker(AActor* Marker);
	void PlayGuardAnimation(UAnimSequence* Animation);
	void PlayGuardDialogueSound(USoundBase* Sound);
	void ShowEscortGuardSubtitle();
	FText GetGuardSpeakerName() const;
	void ShowGuardSubtitle();
	void BeginClosingForMorning();
	void EnterMorningBlackout();
	void BeginFinalOpening();
	void FinishSequence();
	void CleanupSequence();
	void PlacePlayerAtMarker(AActor* Marker);
	void CacheAndHideHUD();
	void RestoreHUD();
	ADayNightManager* ResolveDayNightManager() const;
	bool CreateSequenceCamera();
	void UpdateEscortMotion(float DeltaSeconds);
	void UpdateWalkCamera(float Alpha);
	void MoveSequenceCameraToMarker(AActor* Marker);
	void RestorePlayerViewTarget();
	void DestroySequenceCamera();

	UPROPERTY(Transient)
	TObjectPtr<UBlinkTransitionWidget> BlinkWidget = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UPrisonArrivalSubtitleWidget> SubtitleWidget = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> SequenceCamera = nullptr;

	TWeakObjectPtr<APlayerController> CachedPlayerController;
	TWeakObjectPtr<APlayerCharacter> CachedPlayerCharacter;
	TWeakObjectPtr<UPlayerHUDWidget> CachedPlayerHUD;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Story|Prison Arrival", meta = (AllowPrivateAccess = "true"))
	EPrisonArrivalState CurrentState = EPrisonArrivalState::WaitingForIntro;

	ESlateVisibility SavedHUDVisibility = ESlateVisibility::Visible;
	float StateElapsedTime = 0.0f;
	bool bSequencePlaying = false;
	bool bOwnsCinematicMode = false;
	bool bPlayerInputWasBlocked = false;
	bool bHUDVisibilityCaptured = false;
	bool bCompletionBroadcast = false;
	bool bHasPreviousWalkBaseLocation = false;
	FVector PreviousWalkBaseLocation = FVector::ZeroVector;
	float WalkDistanceTravelled = 0.0f;
	float DistanceSinceLastFootstep = 0.0f;
	float EscortMotionElapsed = 0.0f;
	FVector PreviousGuardBaseLocation = FVector::ZeroVector;
	float DistanceSinceLastGuardFootstep = 0.0f;
	bool bHasPreviousGuardBaseLocation = false;
};
