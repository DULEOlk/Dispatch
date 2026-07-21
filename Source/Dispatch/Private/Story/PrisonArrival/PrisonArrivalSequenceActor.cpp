#include "Story/PrisonArrival/PrisonArrivalSequenceActor.h"

#include "Blueprint/UserWidget.h"
#include "Audio/LevelMusicManager.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Component/NPCInfoComponent.h"
#include "Controller/DispatchPlayerController.h"
#include "DayNight/ADayNightManager.h"
#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Story/IntroSequenceActor.h"
#include "Story/Flow/StoryFlowBlueprintLibrary.h"
#include "Story/PrisonArrival/BlinkTransitionWidget.h"
#include "Story/PrisonArrival/PrisonArrivalSubtitleWidget.h"
#include "Story/StoryDirector.h"
#include "Widget/PlayerHUDWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogPrisonArrival, Log, All);

APrisonArrivalSequenceActor::APrisonArrivalSequenceActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	CompletionSignal = FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.OpeningFinished"), false);
	MorningBlackoutSignal = FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.MorningBlackout"), false);
}

void APrisonArrivalSequenceActor::BeginPlay()
{
	Super::BeginPlay();

	SetActorTickEnabled(false);
	if (const AStoryDirector* StoryDirector = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(this, AStoryDirector::StaticClass()));
		IsValid(StoryDirector) && StoryDirector->ShouldSkipOpeningForDebug())
	{
		UE_LOG(LogPrisonArrival, Log, TEXT("Prison arrival skipped by the active story debug preset."));
		return;
	}

	if (IsValid(IntroSequence))
	{
		IntroSequence->OnIntroFinished.AddUniqueDynamic(this, &APrisonArrivalSequenceActor::HandleIntroFinished);
	}
	else
	{
		UE_LOG(LogPrisonArrival, Warning, TEXT("Prison arrival is waiting, but IntroSequence is not assigned."));
	}
}

void APrisonArrivalSequenceActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(IntroSequence))
	{
		IntroSequence->OnIntroFinished.RemoveDynamic(this, &APrisonArrivalSequenceActor::HandleIntroFinished);
	}

	CleanupSequence();
	Super::EndPlay(EndPlayReason);
}

void APrisonArrivalSequenceActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bSequencePlaying)
	{
		return;
	}

	StateElapsedTime += FMath::Max(0.0f, DeltaSeconds);
	if (CurrentState == EPrisonArrivalState::OpeningForEscort
		|| CurrentState == EPrisonArrivalState::EscortWalk
		|| CurrentState == EPrisonArrivalState::ClosingForCage)
	{
		UpdateEscortMotion(DeltaSeconds);
	}

	switch (CurrentState)
	{
	case EPrisonArrivalState::EscortWalk:
	{
		if (!IsValid(SequenceCamera) || !IsValid(WalkStartMarker) || !IsValid(WalkEndMarker))
		{
			BeginClosingForCage();
			return;
		}

		const float Duration = FMath::Max(0.0f, EscortWalkDuration);
		const float Alpha = Duration <= 0.0f ? 1.0f : FMath::Clamp(StateElapsedTime / Duration, 0.0f, 1.0f);
		if (IsValid(BlinkWidget))
		{
			BlinkWidget->SetBlurStrength(FMath::Lerp(FirstAwakeningBlurStrength, 0.0f, Alpha));
		}

		if (Alpha >= 1.0f)
		{
			MoveSequenceCameraToMarker(WalkEndMarker);
			BeginClosingForCage();
		}
		break;
	}

	case EPrisonArrivalState::CageBlackout:
		if (StateElapsedTime >= FMath::Max(0.0f, CageBlackoutHoldDuration))
		{
			BeginOpeningInCage();
		}
		break;

	case EPrisonArrivalState::MorningBlackout:
		if (StateElapsedTime >= FMath::Max(0.0f, MorningBlackoutHoldDuration))
		{
			BeginFinalOpening();
		}
		break;

	case EPrisonArrivalState::GuardSubtitle:
		if (IsValid(BlinkWidget))
		{
			const float Duration = FMath::Max(KINDA_SMALL_NUMBER, GuardSubtitleDuration);
			const float Alpha = FMath::Clamp(StateElapsedTime / Duration, 0.0f, 1.0f);
			BlinkWidget->SetBlurStrength(FMath::Lerp(CageAwakeningBlurStrength, 0.0f, Alpha));
		}

		if (StateElapsedTime >= FMath::Max(0.0f, GuardSubtitleDuration))
		{
			BeginClosingForMorning();
		}
		break;

	default:
		break;
	}
}

bool APrisonArrivalSequenceActor::StartSequence()
{
	if (bSequencePlaying)
	{
		return false;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	APlayerCharacter* PlayerCharacter = IsValid(PlayerController)
		? Cast<APlayerCharacter>(PlayerController->GetPawn())
		: nullptr;
	if (!IsValid(PlayerController) || !IsValid(PlayerCharacter)
		|| !IsValid(WalkStartMarker) || !IsValid(WalkEndMarker)
		|| !IsValid(CageMarker) || !IsValid(CageCameraMarker))
	{
		UE_LOG(LogPrisonArrival, Warning,
			TEXT("Prison arrival could not start: player, walk markers, cage marker, and cage camera marker are required."));
		CurrentState = EPrisonArrivalState::Aborted;
		return false;
	}

	UBlinkTransitionWidget* NewBlinkWidget = CreateWidget<UBlinkTransitionWidget>(
		PlayerController, UBlinkTransitionWidget::StaticClass());
	if (!IsValid(NewBlinkWidget))
	{
		UE_LOG(LogPrisonArrival, Warning, TEXT("Prison arrival could not create its blink overlay."));
		CurrentState = EPrisonArrivalState::Aborted;
		return false;
	}

	CachedPlayerController = PlayerController;
	CachedPlayerCharacter = PlayerCharacter;
	if (bStartArrivalAtNight)
	{
		if (ADayNightManager* Manager = ResolveDayNightManager())
		{
			Manager->SetDayNight(false);
		}
		else
		{
			UE_LOG(LogPrisonArrival, Warning, TEXT("Night arrival skipped: DayNightManager was not found."));
		}
	}
	if (!CreateSequenceCamera())
	{
		CurrentState = EPrisonArrivalState::Aborted;
		CachedPlayerController.Reset();
		CachedPlayerCharacter.Reset();
		return false;
	}

	BlinkWidget = NewBlinkWidget;
	BlinkWidget->AddToViewport(10000);
	TSubclassOf<UPrisonArrivalSubtitleWidget> SubtitleClass = UPrisonArrivalSubtitleWidget::StaticClass();
	if (SubtitleWidgetClass)
	{
		SubtitleClass = SubtitleWidgetClass;
	}
	SubtitleWidget = CreateWidget<UPrisonArrivalSubtitleWidget>(PlayerController, SubtitleClass);
	if (IsValid(SubtitleWidget)) SubtitleWidget->AddToViewport(10001);
	BlinkWidget->SetEyesOpenAmount(0.0f);
	BlinkWidget->SetBlurStrength(FirstAwakeningBlurStrength);
	BlinkWidget->OnEyesOpened.AddUniqueDynamic(this, &APrisonArrivalSequenceActor::HandleEyesOpened);
	BlinkWidget->OnEyesClosed.AddUniqueDynamic(this, &APrisonArrivalSequenceActor::HandleEyesClosed);
	PlaceGuardAtMarker(GuardWalkStartMarker);
	PlayGuardAnimation(GuardWalkAnimation);
	EscortMotionElapsed = 0.0f;

	CacheAndHideHUD();
	bPlayerInputWasBlocked = PlayerCharacter->IsPlayerInputBlocked();
	PlayerCharacter->SetBlockPlayerInput(true);
	PlayerController->SetCinematicMode(true, false, false, true, true);
	bOwnsCinematicMode = true;
	bCompletionBroadcast = false;
	bSequencePlaying = true;
	SetActorTickEnabled(true);

	ChangeState(EPrisonArrivalState::OpeningForEscort);
	BlinkWidget->OpenEyes(FMath::Max(0.0f, FirstOpenDuration));
	UE_LOG(LogPrisonArrival, Log, TEXT("Prison arrival sequence started."));
	return true;
}

void APrisonArrivalSequenceActor::AbortSequence()
{
	if (!bSequencePlaying)
	{
		return;
	}

	bSequencePlaying = false;
	SetActorTickEnabled(false);
	ChangeState(EPrisonArrivalState::Aborted);
	CleanupSequence();
	UE_LOG(LogPrisonArrival, Warning, TEXT("Prison arrival sequence aborted."));
}

void APrisonArrivalSequenceActor::HandleIntroFinished()
{
	StartSequence();
}

void APrisonArrivalSequenceActor::HandleEyesOpened()
{
	if (!bSequencePlaying)
	{
		return;
	}

	switch (CurrentState)
	{
	case EPrisonArrivalState::OpeningForEscort:
		if (IsValid(WalkStartMarker) && IsValid(WalkEndMarker) && EscortWalkDuration > 0.0f)
		{
			ChangeState(EPrisonArrivalState::EscortWalk);
			BeginGuardEscort();
		}
		else
		{
			if (IsValid(WalkEndMarker))
			{
				PlacePlayerAtMarker(WalkEndMarker);
			}
			BeginClosingForCage();
		}
		break;

	case EPrisonArrivalState::OpeningInCage:
		ShowGuardSubtitle();
		ChangeState(EPrisonArrivalState::GuardSubtitle);
		if (GuardSubtitleDuration <= 0.0f)
		{
			BeginClosingForMorning();
		}
		break;

	case EPrisonArrivalState::FinalOpening:
		FinishSequence();
		break;

	default:
		break;
	}
}

void APrisonArrivalSequenceActor::HandleEyesClosed()
{
	if (!bSequencePlaying)
	{
		return;
	}

	if (CurrentState == EPrisonArrivalState::ClosingForCage)
	{
		EnterCageBlackout();
	}
	else if (CurrentState == EPrisonArrivalState::ClosingForMorning)
	{
		EnterMorningBlackout();
	}
}

void APrisonArrivalSequenceActor::ChangeState(const EPrisonArrivalState NewState)
{
	CurrentState = NewState;
	StateElapsedTime = 0.0f;
}

void APrisonArrivalSequenceActor::BeginClosingForCage()
{
	if (IsValid(SubtitleWidget)) SubtitleWidget->HideSubtitle();
	ChangeState(EPrisonArrivalState::ClosingForCage);
	if (IsValid(BlinkWidget))
	{
		BlinkWidget->CloseEyes(FMath::Max(0.0f, CageCloseDuration));
	}
	else
	{
		AbortSequence();
	}
}

void APrisonArrivalSequenceActor::EnterCageBlackout()
{
	ChangeState(EPrisonArrivalState::CageBlackout);
	PlacePlayerAtMarker(CageMarker);
	MoveSequenceCameraToMarker(CageCameraMarker);
	PlaceGuardAtMarker(GuardCageMarker);
	PlayGuardAnimation(GuardIdleAnimation);
	if (IsValid(CageCloseSound))
	{
		UGameplayStatics::PlaySound2D(this, CageCloseSound);
	}

	if (CageBlackoutHoldDuration <= 0.0f)
	{
		BeginOpeningInCage();
	}
}

void APrisonArrivalSequenceActor::BeginOpeningInCage()
{
	ChangeState(EPrisonArrivalState::OpeningInCage);
	if (IsValid(BlinkWidget))
	{
		BlinkWidget->SetBlurStrength(CageAwakeningBlurStrength);
		BlinkWidget->OpenEyes(FMath::Max(0.0f, CageOpenDuration));
	}
	else
	{
		AbortSequence();
	}
}

void APrisonArrivalSequenceActor::ShowGuardSubtitle()
{
	if (!IsValid(GuardNPC) || GuardSubtitle.IsEmpty())
	{
		return;
	}

	FText SpeakerName = NSLOCTEXT("PrisonArrival", "GuardSpeaker", "Guard");
	if (IsValid(GuardNPC->NPCInfoComponent))
	{
		const FText ConfiguredName = GuardNPC->NPCInfoComponent->GetNPCInfo().DisplayName;
		if (!ConfiguredName.IsEmpty())
		{
			SpeakerName = ConfiguredName;
		}
	}

	if (IsValid(SubtitleWidget)) SubtitleWidget->ShowSubtitle(SpeakerName, GuardSubtitle);
	PlayGuardDialogueSound(GuardDialogueSound);
}

void APrisonArrivalSequenceActor::BeginGuardEscort()
{
	ShowEscortGuardSubtitle();
}

void APrisonArrivalSequenceActor::UpdateGuardEscort(const float Alpha)
{
	if (!IsValid(GuardNPC) || !IsValid(GuardWalkStartMarker) || !IsValid(GuardWalkEndMarker))
	{
		return;
	}

	const float ClampedAlpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
	const FVector BaseLocation = FMath::Lerp(
		GuardWalkStartMarker->GetActorLocation(), GuardWalkEndMarker->GetActorLocation(), ClampedAlpha);
	const FRotator BaseRotation = FQuat::Slerp(
		GuardWalkStartMarker->GetActorQuat(), GuardWalkEndMarker->GetActorQuat(), ClampedAlpha).Rotator();
	GuardNPC->SetActorLocationAndRotation(
		BaseLocation, BaseRotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (bHasPreviousGuardBaseLocation)
	{
		DistanceSinceLastGuardFootstep += FVector::Distance(PreviousGuardBaseLocation, BaseLocation);
		const float SafeStepDistance = FMath::Max(1.0f, GuardStepDistance);
		while (DistanceSinceLastGuardFootstep >= SafeStepDistance)
		{
			DistanceSinceLastGuardFootstep -= SafeStepDistance;
			if (IsValid(GuardFootstepSound))
			{
				UGameplayStatics::PlaySoundAtLocation(
					this, GuardFootstepSound, GuardNPC->GetActorLocation(), FRotator::ZeroRotator,
					FMath::Max(0.0f, GuardFootstepVolume));
			}
		}
	}

	PreviousGuardBaseLocation = BaseLocation;
	bHasPreviousGuardBaseLocation = true;
}

void APrisonArrivalSequenceActor::PlaceGuardAtMarker(AActor* Marker)
{
	if (!IsValid(GuardNPC) || !IsValid(Marker))
	{
		return;
	}

	GuardNPC->SetActorLocationAndRotation(
		Marker->GetActorLocation(), Marker->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	PreviousGuardBaseLocation = Marker->GetActorLocation();
	DistanceSinceLastGuardFootstep = 0.0f;
	bHasPreviousGuardBaseLocation = true;
}

void APrisonArrivalSequenceActor::PlayGuardAnimation(UAnimSequence* Animation)
{
	if (IsValid(GuardNPC) && IsValid(Animation))
	{
		if (USkeletalMeshComponent* Mesh = GuardNPC->GetMesh())
		{
			Mesh->PlayAnimation(Animation, true);
		}
	}
}

void APrisonArrivalSequenceActor::PlayGuardDialogueSound(USoundBase* Sound)
{
	if (IsValid(GuardNPC) && IsValid(Sound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GuardNPC->GetActorLocation());
	}
}

void APrisonArrivalSequenceActor::ShowEscortGuardSubtitle()
{
	if (!IsValid(GuardNPC) || EscortGuardSubtitle.IsEmpty())
	{
		return;
	}

	FText SpeakerName = NSLOCTEXT("PrisonArrival", "GuardSpeaker", "Guard");
	if (IsValid(GuardNPC->NPCInfoComponent))
	{
		const FText ConfiguredName = GuardNPC->NPCInfoComponent->GetNPCInfo().DisplayName;
		if (!ConfiguredName.IsEmpty())
		{
			SpeakerName = ConfiguredName;
		}
	}

	if (IsValid(SubtitleWidget)) SubtitleWidget->ShowSubtitle(SpeakerName, EscortGuardSubtitle);
	PlayGuardDialogueSound(EscortGuardDialogueSound);
}

void APrisonArrivalSequenceActor::BeginClosingForMorning()
{
	if (IsValid(SubtitleWidget)) SubtitleWidget->HideSubtitle();
	ChangeState(EPrisonArrivalState::ClosingForMorning);
	if (IsValid(BlinkWidget))
	{
		BlinkWidget->CloseEyes(FMath::Max(0.0f, MorningCloseDuration));
	}
	else
	{
		AbortSequence();
	}
}

void APrisonArrivalSequenceActor::EnterMorningBlackout()
{
	ChangeState(EPrisonArrivalState::MorningBlackout);
	if (MorningBlackoutSignal.IsValid())
	{
		UStoryFlowBlueprintLibrary::SubmitStorySignal(
			this, MorningBlackoutSignal, TEXT("PrisonArrival.MorningBlackout"));
	}

	ADayNightManager* Manager = ResolveDayNightManager();
	if (IsValid(Manager))
	{
		Manager->SetDayNight(true);
	}
	else
	{
		UE_LOG(LogPrisonArrival, Warning, TEXT("Morning transition skipped: DayNightManager was not found."));
	}

	if (IsValid(GuardNPC))
	{
		PlayGuardAnimation(GuardIdleAnimation);
		if (IsValid(GuardAfterSequenceMarker))
		{
			GuardNPC->SetActorLocationAndRotation(
				GuardAfterSequenceMarker->GetActorLocation(),
				GuardAfterSequenceMarker->GetActorRotation(),
				false, nullptr, ETeleportType::TeleportPhysics);
		}
		else
		{
			GuardNPC->SetActorHiddenInGame(true);
			GuardNPC->SetActorEnableCollision(false);
		}
	}

	RestorePlayerViewTarget();
	if (MorningBlackoutHoldDuration <= 0.0f)
	{
		BeginFinalOpening();
	}
}

void APrisonArrivalSequenceActor::BeginFinalOpening()
{
	ChangeState(EPrisonArrivalState::FinalOpening);
	if (IsValid(BlinkWidget))
	{
		BlinkWidget->SetBlurStrength(0.0f);
		BlinkWidget->OpenEyes(FMath::Max(0.0f, FinalOpenDuration));
	}
	else
	{
		AbortSequence();
	}
}

void APrisonArrivalSequenceActor::FinishSequence()
{
	if (!bSequencePlaying)
	{
		return;
	}

	bSequencePlaying = false;
	SetActorTickEnabled(false);
	ChangeState(EPrisonArrivalState::Finished);
	CleanupSequence();
	if (bStartLevelMusicOnFinish)
	{
		if (ALevelMusicManager* LevelMusicManager = Cast<ALevelMusicManager>(
			UGameplayStatics::GetActorOfClass(this, ALevelMusicManager::StaticClass())))
		{
			LevelMusicManager->SetMusicEnabled(true);
		}
		else
		{
			UE_LOG(LogPrisonArrival, Verbose,
				TEXT("Opening finished without a level music manager in the current map."));
		}
	}
	if (CompletionSignal.IsValid())
	{
		UStoryFlowBlueprintLibrary::SubmitStorySignal(this, CompletionSignal, TEXT("PrisonArrival"));
	}

	if (!bCompletionBroadcast)
	{
		bCompletionBroadcast = true;
		OnSequenceFinished.Broadcast();
	}

	UE_LOG(LogPrisonArrival, Log, TEXT("Prison arrival sequence finished."));
}

void APrisonArrivalSequenceActor::CleanupSequence()
{
	if (IsValid(BlinkWidget))
	{
		BlinkWidget->OnEyesOpened.RemoveDynamic(this, &APrisonArrivalSequenceActor::HandleEyesOpened);
		BlinkWidget->OnEyesClosed.RemoveDynamic(this, &APrisonArrivalSequenceActor::HandleEyesClosed);
		BlinkWidget->RemoveFromParent();
	}
	BlinkWidget = nullptr;
	if (IsValid(SubtitleWidget)) SubtitleWidget->RemoveFromParent();
	SubtitleWidget = nullptr;

	RestoreHUD();
	RestorePlayerViewTarget();
	DestroySequenceCamera();

	if (APlayerCharacter* PlayerCharacter = CachedPlayerCharacter.Get(); IsValid(PlayerCharacter))
	{
		PlayerCharacter->SetBlockPlayerInput(bPlayerInputWasBlocked);
	}
	if (APlayerController* PlayerController = CachedPlayerController.Get(); IsValid(PlayerController) && bOwnsCinematicMode)
	{
		PlayerController->SetCinematicMode(false, false, false, true, true);
	}

	bOwnsCinematicMode = false;
	CachedPlayerController.Reset();
	CachedPlayerCharacter.Reset();
}

void APrisonArrivalSequenceActor::PlacePlayerAtMarker(AActor* Marker)
{
	APlayerCharacter* PlayerCharacter = CachedPlayerCharacter.Get();
	if (!IsValid(PlayerCharacter) || !IsValid(Marker))
	{
		return;
	}

	const FRotator MarkerRotation = Marker->GetActorRotation();
	PlayerCharacter->SetActorLocationAndRotation(
		Marker->GetActorLocation(),
		FRotator(0.0f, MarkerRotation.Yaw, 0.0f),
		false, nullptr, ETeleportType::TeleportPhysics);
	PlayerCharacter->BeginTeleportViewBlend(MarkerRotation);
}

bool APrisonArrivalSequenceActor::CreateSequenceCamera()
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = CachedPlayerController.Get();
	if (!IsValid(World) || !IsValid(PlayerController) || !IsValid(WalkStartMarker))
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SequenceCamera = World->SpawnActor<ACameraActor>(
		ACameraActor::StaticClass(), WalkStartMarker->GetActorTransform(), SpawnParameters);
	if (!IsValid(SequenceCamera))
	{
		UE_LOG(LogPrisonArrival, Warning, TEXT("Prison arrival could not create its temporary camera."));
		return false;
	}

	WalkDistanceTravelled = 0.0f;
	DistanceSinceLastFootstep = 0.0f;
	PreviousWalkBaseLocation = WalkStartMarker->GetActorLocation();
	bHasPreviousWalkBaseLocation = true;
	PlayerController->SetViewTarget(SequenceCamera);
	return true;
}

float APrisonArrivalSequenceActor::GetEscortMotionDuration() const
{
	return FMath::Max(0.0f, FirstOpenDuration)
		+ FMath::Max(0.0f, EscortWalkDuration)
		+ FMath::Max(0.0f, CageCloseDuration);
}

void APrisonArrivalSequenceActor::UpdateEscortMotion(const float DeltaSeconds)
{
	EscortMotionElapsed += FMath::Max(0.0f, DeltaSeconds);
	const float MotionDuration = GetEscortMotionDuration();
	const float MotionAlpha = MotionDuration <= 0.0f
		? 1.0f
		: FMath::Clamp(EscortMotionElapsed / MotionDuration, 0.0f, 1.0f);
	const float EasedAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, MotionAlpha, 2.0f);
	UpdateWalkCamera(EasedAlpha);
	UpdateGuardEscort(EasedAlpha);
}

void APrisonArrivalSequenceActor::UpdateWalkCamera(const float Alpha)
{
	if (!IsValid(SequenceCamera) || !IsValid(WalkStartMarker) || !IsValid(WalkEndMarker))
	{
		return;
	}

	const float ClampedAlpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
	const FVector BaseLocation = FMath::Lerp(
		WalkStartMarker->GetActorLocation(), WalkEndMarker->GetActorLocation(), ClampedAlpha);
	const FQuat BaseRotation = FQuat::Slerp(
		WalkStartMarker->GetActorQuat(), WalkEndMarker->GetActorQuat(), ClampedAlpha).GetNormalized();

	if (bHasPreviousWalkBaseLocation)
	{
		const float TravelDistance = FVector::Distance(PreviousWalkBaseLocation, BaseLocation);
		WalkDistanceTravelled += TravelDistance;
		DistanceSinceLastFootstep += TravelDistance;

		const float SafeStepDistance = FMath::Max(1.0f, StepDistance);
		while (DistanceSinceLastFootstep >= SafeStepDistance)
		{
			DistanceSinceLastFootstep -= SafeStepDistance;
			if (IsValid(FootstepSound))
			{
				UGameplayStatics::PlaySound2D(this, FootstepSound, FMath::Max(0.0f, FootstepVolume));
			}
		}
	}

	PreviousWalkBaseLocation = BaseLocation;
	bHasPreviousWalkBaseLocation = true;

	const float SafeStepDistance = FMath::Max(1.0f, StepDistance);
	const float HalfStepPhase = UE_PI * WalkDistanceTravelled / SafeStepDistance;
	const float SideWave = FMath::Sin(HalfStepPhase);
	const float VerticalOffset = -FMath::Abs(SideWave) * FMath::Max(0.0f, WalkBobHeight);
	const float SideOffset = SideWave * FMath::Max(0.0f, WalkBobSideAmount);

	const FRotator BaseRotator = BaseRotation.Rotator();
	const FVector CameraLocation = BaseLocation
		+ BaseRotation.RotateVector(FVector::UpVector) * VerticalOffset
		+ BaseRotation.RotateVector(FVector::RightVector) * SideOffset;
	FRotator CameraRotation = BaseRotator;
	CameraRotation.Roll += SideWave * FMath::Max(0.0f, WalkBobRollAmount);
	SequenceCamera->SetActorLocationAndRotation(CameraLocation, CameraRotation);
}

void APrisonArrivalSequenceActor::MoveSequenceCameraToMarker(AActor* Marker)
{
	if (IsValid(SequenceCamera) && IsValid(Marker))
	{
		SequenceCamera->SetActorLocationAndRotation(Marker->GetActorLocation(), Marker->GetActorRotation());
	}
}

void APrisonArrivalSequenceActor::RestorePlayerViewTarget()
{
	APlayerController* PlayerController = CachedPlayerController.Get();
	APlayerCharacter* PlayerCharacter = CachedPlayerCharacter.Get();
	if (IsValid(PlayerController) && IsValid(PlayerCharacter)
		&& PlayerController->GetViewTarget() != PlayerCharacter)
	{
		PlayerController->SetViewTarget(PlayerCharacter);
	}
}

void APrisonArrivalSequenceActor::DestroySequenceCamera()
{
	if (IsValid(SequenceCamera))
	{
		SequenceCamera->Destroy();
	}

	SequenceCamera = nullptr;
	bHasPreviousWalkBaseLocation = false;
	WalkDistanceTravelled = 0.0f;
	DistanceSinceLastFootstep = 0.0f;
	EscortMotionElapsed = 0.0f;
	bHasPreviousGuardBaseLocation = false;
	DistanceSinceLastGuardFootstep = 0.0f;
}

void APrisonArrivalSequenceActor::CacheAndHideHUD()
{
	if (ADispatchPlayerController* PlayerController =
		Cast<ADispatchPlayerController>(CachedPlayerController.Get()))
	{
		PlayerController->SetPlayerHUDVisible(false);
		return;
	}

	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UPlayerHUDWidget::StaticClass(), false);
	for (UUserWidget* Widget : Widgets)
	{
		if (UPlayerHUDWidget* PlayerHUD = Cast<UPlayerHUDWidget>(Widget))
		{
			CachedPlayerHUD = PlayerHUD;
			SavedHUDVisibility = PlayerHUD->GetVisibility();
			bHUDVisibilityCaptured = true;
			PlayerHUD->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}
	}
}

void APrisonArrivalSequenceActor::RestoreHUD()
{
	if (ADispatchPlayerController* PlayerController =
		Cast<ADispatchPlayerController>(CachedPlayerController.Get()))
	{
		PlayerController->SetPlayerHUDVisible(true);
	}

	if (UPlayerHUDWidget* PlayerHUD = CachedPlayerHUD.Get(); IsValid(PlayerHUD) && bHUDVisibilityCaptured)
	{
		PlayerHUD->SetVisibility(SavedHUDVisibility);
	}

	bHUDVisibilityCaptured = false;
	CachedPlayerHUD.Reset();
}

ADayNightManager* APrisonArrivalSequenceActor::ResolveDayNightManager() const
{
	if (IsValid(DayNightManager))
	{
		return DayNightManager;
	}

	return Cast<ADayNightManager>(
		UGameplayStatics::GetActorOfClass(this, ADayNightManager::StaticClass()));
}
