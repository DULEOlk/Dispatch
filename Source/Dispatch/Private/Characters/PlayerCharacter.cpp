#include "Characters/PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Interface/InteractInterface.h"

namespace
{
	constexpr int32 InteractPromptMessageKey = 1001;
	constexpr float InteractPromptRefreshTime = 0.05f;
}

APlayerCharacter::APlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetMesh());
	FirstPersonCamera->bUsePawnControlRotation = true;

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	CurrentInteractableActor = nullptr;
}

void APlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (PlayerMappingContext)
				{
					Subsystem->AddMappingContext(PlayerMappingContext, 0);
				}
			}
		}
	}

	CacheWalkSpeed();
	ApplyViewRotation();
}

void APlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	TraceForInteractable();
	ShowInteractPrompt();
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	bool bBoundRunAction = false;
	bool bBoundInteractAction = false;

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Move);
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &APlayerCharacter::StopMove);
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &APlayerCharacter::StopMove);
		}

		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Look);
		}

		if (RunAction)
		{
			EnhancedInputComponent->BindAction(RunAction, ETriggerEvent::Started, this, &APlayerCharacter::StartRun);
			EnhancedInputComponent->BindAction(RunAction, ETriggerEvent::Completed, this, &APlayerCharacter::StopRun);
			EnhancedInputComponent->BindAction(RunAction, ETriggerEvent::Canceled, this, &APlayerCharacter::StopRun);
			bBoundRunAction = true;
		}

		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &APlayerCharacter::TryInteract);
			bBoundInteractAction = true;
		}
	}

	if (!bBoundRunAction)
	{
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &APlayerCharacter::StartRun);
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &APlayerCharacter::StopRun);
	}

	if (!bBoundInteractAction)
	{
		PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &APlayerCharacter::TryInteract);
	}
}

void APlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MoveVector = Value.Get<FVector2D>();

	if (MoveVector.IsNearlyZero())
	{
		bHasMoveInput = false;
		return;
	}

	bHasMoveInput = true;
	SyncBodyToViewYaw();

	AddMovementInput(GetActorForwardVector(), MoveVector.Y);
	AddMovementInput(GetActorRightVector(), MoveVector.X);
}

void APlayerCharacter::StopMove(const FInputActionValue& Value)
{
	bHasMoveInput = false;
}

void APlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>() * MouseSensitivity;

	ViewPitch = FMath::Clamp(ViewPitch + LookVector.Y, MaxPitchDown, MaxPitchUp);

	FRotator ActorRotation = GetActorRotation();
	ActorRotation.Pitch = 0.0f;
	ActorRotation.Roll = 0.0f;

	if (bHasMoveInput)
	{
		ActorRotation.Yaw += LookVector.X;
		SetActorRotation(ActorRotation);
		ViewYawOffset = 0.0f;
		ApplyViewRotation();
		return;
	}

	const float YawLimit = FMath::Abs(MaxYawOffset);
	ViewYawOffset += LookVector.X;

	if (ViewYawOffset > YawLimit)
	{
		const float ExcessYaw = ViewYawOffset - YawLimit;
		ActorRotation.Yaw += ExcessYaw;
		ViewYawOffset = YawLimit;
		SetActorRotation(ActorRotation);
	}
	else if (ViewYawOffset < -YawLimit)
	{
		const float ExcessYaw = ViewYawOffset + YawLimit;
		ActorRotation.Yaw += ExcessYaw;
		ViewYawOffset = -YawLimit;
		SetActorRotation(ActorRotation);
	}

	ApplyViewRotation();
}

void APlayerCharacter::CacheWalkSpeed()
{
	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		WalkSpeed = MovementComponent->MaxWalkSpeed;
	}
}

void APlayerCharacter::StartRun()
{
	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	if (!MovementComponent)
	{
		return;
	}

	if (!bIsRunning)
	{
		WalkSpeed = MovementComponent->MaxWalkSpeed;
		bIsRunning = true;
	}

	MovementComponent->MaxWalkSpeed = RunSpeed;
}

void APlayerCharacter::StopRun()
{
	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	if (!MovementComponent)
	{
		return;
	}

	if (WalkSpeed > 0.0f)
	{
		MovementComponent->MaxWalkSpeed = WalkSpeed;
	}

	bIsRunning = false;
}

void APlayerCharacter::SyncBodyToViewYaw()
{
	if (FMath::IsNearlyZero(ViewYawOffset))
	{
		return;
	}

	FRotator ActorRotation = GetActorRotation();
	ActorRotation.Pitch = 0.0f;
	ActorRotation.Yaw += ViewYawOffset;
	ActorRotation.Roll = 0.0f;
	SetActorRotation(ActorRotation);
	ViewYawOffset = 0.0f;
	ApplyViewRotation();
}

void APlayerCharacter::ApplyViewRotation()
{
	if (!Controller)
	{
		return;
	}

	const float ActorYaw = GetActorRotation().Yaw;
	Controller->SetControlRotation(FRotator(ViewPitch, ActorYaw + ViewYawOffset, 0.0f));
}

void APlayerCharacter::TraceForInteractable()
{
	if (!GetWorld() || !FirstPersonCamera)
	{
		SetCurrentInteractable(nullptr);
		return;
	}

	const FVector TraceStart = FirstPersonCamera->GetComponentLocation();
	const FVector TraceEnd = TraceStart + FirstPersonCamera->GetForwardVector() * InteractionTraceDistance;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PlayerInteractionTrace), false, this);
	FHitResult HitResult;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_Visibility, QueryParams);

	AActor* HitActor = bHit ? HitResult.GetActor() : nullptr;
	if (HitActor && HitActor->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()))
	{
		SetCurrentInteractable(HitActor);
		return;
	}

	SetCurrentInteractable(nullptr);
}

void APlayerCharacter::SetCurrentInteractable(AActor* NewInteractableActor)
{
	CurrentInteractableActor = NewInteractableActor;
}

void APlayerCharacter::ShowInteractPrompt() const
{
	if (!GEngine || !CurrentInteractableActor)
	{
		return;
	}

	const FText PromptText = IInteractInterface::GetInteractTextFromObject(CurrentInteractableActor);
	GEngine->AddOnScreenDebugMessage(InteractPromptMessageKey, InteractPromptRefreshTime, FColor::Yellow, PromptText.ToString());
}

void APlayerCharacter::TryInteract()
{
	if (!CurrentInteractableActor)
	{
		return;
	}

	IInteractInterface::InteractWithObject(CurrentInteractableActor);
}

AActor* APlayerCharacter::GetCurrentInteractableActor() const
{
	return CurrentInteractableActor;
}
