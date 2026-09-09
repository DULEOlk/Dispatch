#include "Characters/PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
#include "Items/NoticeBoard.h"
#include "Items/WritingDesk.h"
#include "Quest/LetterDefinition.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Widget/PlayerHUDWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayerCharacter, Log, All);

namespace
{
bool NormalizeItemAmounts(
	const TArray<FCommissionItemAmount>& Amounts,
	TMap<FName, int32>& OutAmounts)
{
	OutAmounts.Reset();
	for (const FCommissionItemAmount& Amount : Amounts)
	{
		if (Amount.ItemID.IsNone() || Amount.Count <= 0)
		{
			return false;
		}
		OutAmounts.FindOrAdd(Amount.ItemID) += Amount.Count;
	}
	return true;
}

int32 CountInventoryItem(
	const TArray<FDispatchItemInfo>& Items,
	const FName ItemID,
	const bool bConsumableOnly = false)
{
	int32 Count = 0;
	for (const FDispatchItemInfo& Item : Items)
	{
		if (Item.ItemID == ItemID && (!bConsumableOnly || !IsValid(Item.LetterDefinition)))
		{
			Count += FMath::Max(0, Item.Count);
		}
	}
	return Count;
}

bool TryApplyInventoryTransaction(
	TArray<FDispatchItemInfo>& InOutItems,
	const TArray<FCommissionItemAmount>& RemovedItems,
	const TArray<FCommissionItemAmount>& GrantedItems)
{
	TMap<FName, int32> RemovedByID;
	TMap<FName, int32> GrantedByID;
	if (!NormalizeItemAmounts(RemovedItems, RemovedByID)
		|| !NormalizeItemAmounts(GrantedItems, GrantedByID))
	{
		return false;
	}

	for (const TPair<FName, int32>& Removal : RemovedByID)
	{
		if (CountInventoryItem(InOutItems, Removal.Key, true) < Removal.Value)
		{
			return false;
		}
	}

	for (const TPair<FName, int32>& Removal : RemovedByID)
	{
		int32 Remaining = Removal.Value;
		for (FDispatchItemInfo& Item : InOutItems)
		{
			if (Item.ItemID != Removal.Key || IsValid(Item.LetterDefinition) || Remaining <= 0)
			{
				continue;
			}
			const int32 Removed = FMath::Min(FMath::Max(0, Item.Count), Remaining);
			Item.Count -= Removed;
			Remaining -= Removed;
		}
	}
	InOutItems.RemoveAll(
		[](const FDispatchItemInfo& Item)
		{
			return Item.Count <= 0;
		});

	for (const TPair<FName, int32>& Grant : GrantedByID)
	{
		int32 Remaining = Grant.Value;
		FDispatchItemInfo Template;
		Template.ItemID = Grant.Key;
		Template.ItemName = FText::FromName(Grant.Key);
		Template.MaxStack = 99;

		for (FDispatchItemInfo& Item : InOutItems)
		{
			if (Item.ItemID != Grant.Key || IsValid(Item.LetterDefinition))
			{
				continue;
			}
			Template = Item;
			const int32 Capacity = FMath::Max(0, Item.MaxStack - Item.Count);
			const int32 Added = FMath::Min(Capacity, Remaining);
			Item.Count += Added;
			Remaining -= Added;
			if (Remaining <= 0)
			{
				break;
			}
		}

		const int32 StackLimit = FMath::Max(1, Template.MaxStack);
		while (Remaining > 0)
		{
			FDispatchItemInfo NewStack = Template;
			NewStack.Count = FMath::Min(StackLimit, Remaining);
			InOutItems.Add(MoveTemp(NewStack));
			Remaining -= FMath::Min(StackLimit, Remaining);
		}
	}
	return true;
}
}

APlayerCharacter::APlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	CameraRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CameraRoot"));
	CameraRoot->SetupAttachment(GetCapsuleComponent());
	CameraRoot->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
	CameraRoot->SetRelativeRotation(FRotator::ZeroRotator);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(CameraRoot);
	FirstPersonCamera->SetRelativeLocation(FVector::ZeroVector);
	FirstPersonCamera->SetRelativeRotation(FRotator::ZeroRotator);
	FirstPersonCamera->bUsePawnControlRotation = true;

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	CurrentInteractActor = nullptr;
	CurrentInteractable = TScriptInterface<IInteractInterface>();
	OverlapInteractCandidates.Reset();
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

	if (IsLocallyControlled())
	{
		HideFirstPersonBodyParts();
	}

	CacheWalkSpeed();
	ApplyViewRotation();
}

void APlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bTeleportViewBlendActive)
	{
		UpdateTeleportViewBlend(DeltaTime);
	}
	else
	{
		if (ClampViewToCurrentLimits())
		{
			ApplyViewRotation();
		}

		SmoothBodyToViewYaw(DeltaTime);
	}

	TraceForInteractable();
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	bool bBoundRunAction = false;
	bool bBoundJumpAction = false;
	bool bBoundEscapeAction = false;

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

		if (JumpAction)
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &APlayerCharacter::StartJump);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &APlayerCharacter::StopJump);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Canceled, this, &APlayerCharacter::StopJump);
			bBoundJumpAction = true;
		}

		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &APlayerCharacter::TryInteract);
		}

		if (EscapeAction)
		{
			EnhancedInputComponent->BindAction(EscapeAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleEscape);
			bBoundEscapeAction = true;
		}
	}

	if (!bBoundRunAction)
	{
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &APlayerCharacter::StartRun);
		PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &APlayerCharacter::StopRun);
	}

	if (!bBoundJumpAction)
	{
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &APlayerCharacter::StartJump);
		PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &APlayerCharacter::StopJump);
	}

	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &APlayerCharacter::TryInteract);
	if (!bBoundEscapeAction)
	{
		PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &APlayerCharacter::HandleEscape);
	}
}

void APlayerCharacter::Move(const FInputActionValue& Value)
{
	if (bIsInNPCDialogue || bBlockPlayerInput || bIsInspecting || bIsWriting)
	{
		return;
	}
	const FVector2D MoveVector = Value.Get<FVector2D>();

	if (MoveVector.IsNearlyZero())
	{
		bHasMoveInput = false;
		return;
	}

	bHasMoveInput = true;

	const FRotator ViewYawRotation(0.0f, GetControlRotation().Yaw, 0.0f);
	AddMovementInput(ViewYawRotation.Vector(), MoveVector.Y);
	AddMovementInput(FRotationMatrix(ViewYawRotation).GetUnitAxis(EAxis::Y), MoveVector.X);
}

void APlayerCharacter::StopMove(const FInputActionValue& Value)
{
	bHasMoveInput = false;
}

void APlayerCharacter::Look(const FInputActionValue& Value)
{
	if (bIsInNPCDialogue || bBlockPlayerInput || bIsInspecting || bIsWriting)
	{
		return;
	}
	bTeleportViewBlendActive = false;

	const FVector2D LookVector = Value.Get<FVector2D>() * MouseSensitivity;

	ViewPitch += LookVector.Y;
	ViewYawOffset += LookVector.X;

	ClampViewToCurrentLimits();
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
	if (bIsInNPCDialogue || bBlockPlayerInput || bIsWriting)
	{
		return;
	}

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

void APlayerCharacter::StartJump()
{
	if (bIsInNPCDialogue || bBlockPlayerInput || bIsWriting)
	{
		return;
	}

	Jump();
}

void APlayerCharacter::StopJump()
{
	StopJumping();
}

bool APlayerCharacter::ShouldUseAirborneViewLimits() const
{
	const UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	return bPressedJump || (MovementComponent && MovementComponent->IsFalling());
}

float APlayerCharacter::GetCurrentMaxPitchDown() const
{
	return ShouldUseAirborneViewLimits() ? AirborneMaxPitchDown : MaxPitchDown;
}

float APlayerCharacter::GetCurrentMaxYawOffset() const
{
	return ShouldUseAirborneViewLimits() ? AirborneMaxYawOffset : MaxYawOffset;
}

float APlayerCharacter::GetCurrentBodyYawFollowSpeed() const
{
	return ShouldUseAirborneViewLimits() ? AirborneBodyYawFollowSpeed : BodyYawFollowSpeed;
}

bool APlayerCharacter::ClampViewToCurrentLimits()
{
	bool bChangedView = false;

	const float ClampedPitch = FMath::Clamp(ViewPitch, GetCurrentMaxPitchDown(), MaxPitchUp);
	if (!FMath::IsNearlyEqual(ViewPitch, ClampedPitch))
	{
		ViewPitch = ClampedPitch;
		bChangedView = true;
	}

	const float YawLimit = FMath::Abs(GetCurrentMaxYawOffset());
	FRotator ActorRotation = GetActorRotation();
	ActorRotation.Pitch = 0.0f;
	ActorRotation.Roll = 0.0f;

	if (ViewYawOffset > YawLimit)
	{
		const float ExcessYaw = ViewYawOffset - YawLimit;
		ActorRotation.Yaw += ExcessYaw;
		ViewYawOffset = YawLimit;
		SetActorRotation(ActorRotation);
		bChangedView = true;
	}
	else if (ViewYawOffset < -YawLimit)
	{
		const float ExcessYaw = ViewYawOffset + YawLimit;
		ActorRotation.Yaw += ExcessYaw;
		ViewYawOffset = -YawLimit;
		SetActorRotation(ActorRotation);
		bChangedView = true;
	}

	return bChangedView;
}

void APlayerCharacter::SmoothBodyToViewYaw(float DeltaTime)
{
	const float CurrentBodyYawFollowSpeed = GetCurrentBodyYawFollowSpeed();
	if (!bHasMoveInput || FMath::IsNearlyZero(ViewYawOffset) || CurrentBodyYawFollowSpeed <= 0.0f)
	{
		return;
	}

	const float MaxYawStep = CurrentBodyYawFollowSpeed * DeltaTime;
	const float YawStep = FMath::Clamp(ViewYawOffset, -MaxYawStep, MaxYawStep);

	FRotator ActorRotation = GetActorRotation();
	ActorRotation.Pitch = 0.0f;
	ActorRotation.Yaw += YawStep;
	ActorRotation.Roll = 0.0f;
	SetActorRotation(ActorRotation);

	ViewYawOffset -= YawStep;
	if (FMath::IsNearlyZero(ViewYawOffset, 0.1f))
	{
		ViewYawOffset = 0.0f;
	}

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

void APlayerCharacter::SetViewRotationFromWorldRotation(const FRotator& WorldRotation)
{
	const FRotator NormalizedWorldRotation = WorldRotation.GetNormalized();
	const float ActorYaw = GetActorRotation().Yaw;

	ViewPitch = FMath::ClampAngle(NormalizedWorldRotation.Pitch, GetCurrentMaxPitchDown(), MaxPitchUp);
	ViewYawOffset = FMath::FindDeltaAngleDegrees(ActorYaw, NormalizedWorldRotation.Yaw);
	ApplyViewRotation();
}

void APlayerCharacter::BeginTeleportViewBlend(const FRotator& TargetViewRotation)
{
	const FRotator CurrentViewRotation = Controller ? Controller->GetControlRotation() : GetActorRotation();
	TeleportViewBlendStartRotation = CurrentViewRotation.GetNormalized();
	TeleportViewBlendTargetRotation = TargetViewRotation.GetNormalized();
	TeleportViewBlendTargetRotation.Roll = 0.0f;
	TeleportViewBlendElapsed = 0.0f;
	bTeleportViewBlendActive = TeleportViewBlendDuration > 0.0f;

	if (!bTeleportViewBlendActive)
	{
		SetViewRotationFromWorldRotation(TeleportViewBlendTargetRotation);
		ViewYawOffset = 0.0f;
		ApplyViewRotation();
		return;
	}

	SetViewRotationFromWorldRotation(TeleportViewBlendStartRotation);
}

void APlayerCharacter::UpdateTeleportViewBlend(float DeltaTime)
{
	TeleportViewBlendElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(TeleportViewBlendElapsed / TeleportViewBlendDuration, 0.0f, 1.0f);
	const float SmoothAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
	const FQuat BlendedViewQuat = FQuat::Slerp(TeleportViewBlendStartRotation.Quaternion(), TeleportViewBlendTargetRotation.Quaternion(), SmoothAlpha);

	SetViewRotationFromWorldRotation(BlendedViewQuat.Rotator());

	if (Alpha >= 1.0f)
	{
		bTeleportViewBlendActive = false;
		ViewPitch = FMath::ClampAngle(TeleportViewBlendTargetRotation.Pitch, GetCurrentMaxPitchDown(), MaxPitchUp);
		ViewYawOffset = 0.0f;
		ApplyViewRotation();
	}
}

void APlayerCharacter::EnterInspectMode(ANoticeBoard* Board)
{
	if (!Board || bIsInspecting)
	{
		return;
	}

	bIsInspecting = true;
	UpdateInteractPrompt();
	bHasMoveInput = false;
	bTeleportViewBlendActive = false;
	CurrentInspectBoard = Board;
	StopRun();

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController)
	{
		return;
	}

	PlayerController->SetIgnoreMoveInput(true);
	PlayerController->SetIgnoreLookInput(true);
	PlayerController->SetViewTargetWithBlend(Board, InspectViewBlendDuration);
	PlayerController->bShowMouseCursor = true;
	bClickEventsEnabledBeforeInspect = PlayerController->bEnableClickEvents;
	PlayerController->bEnableClickEvents = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	PlayerController->SetInputMode(InputMode);

	if (!BoardInspectWidget)
	{
		UClass* WidgetClass = BoardInspectWidgetClass.Get();
		if (!WidgetClass)
		{
			WidgetClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/WBP_BoardInspect.WBP_BoardInspect_C"));
		}
		if (WidgetClass)
		{
			BoardInspectWidget = CreateWidget<UUserWidget>(PlayerController, WidgetClass);
			if (BoardInspectWidget)
			{
				BoardInspectWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
				BoardInspectWidget->AddToViewport();
			}
		}
	}
}

void APlayerCharacter::ExitInspectMode()
{
	if (!bIsInspecting)
	{
		return;
	}

	bIsInspecting = false;
	bHasMoveInput = false;
	CurrentInspectBoard = nullptr;

	if (CurrentQuestDetailUI)
	{
		CurrentQuestDetailUI->RemoveFromParent();
		CurrentQuestDetailUI = nullptr;
	}

	if (BoardInspectWidget)
	{
		BoardInspectWidget->RemoveFromParent();
		BoardInspectWidget = nullptr;
	}

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController)
	{
		PlayerController->SetViewTargetWithBlend(this, InspectViewBlendDuration);
		PlayerController->SetIgnoreMoveInput(false);
		PlayerController->SetIgnoreLookInput(false);
		PlayerController->bShowMouseCursor = false;
		PlayerController->bEnableClickEvents = bClickEventsEnabledBeforeInspect;
		PlayerController->SetInputMode(FInputModeGameOnly());
	}

	UpdateInteractPrompt();
}

void APlayerCharacter::EnterWritingMode(AWritingDesk* Desk)
{
	TryEnterWritingMode(Desk);
}

bool APlayerCharacter::TryEnterWritingMode(AWritingDesk* Desk)
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!IsValid(Desk) || bIsWriting || bIsInspecting || !PlayerController || !WritingWidgetClass)
	{
		return false;
	}
	ActiveWritingWidget = CreateWidget<UUserWidget>(PlayerController, WritingWidgetClass);
	if (!ActiveWritingWidget) return false;

	bIsWriting = true;
	bHasMoveInput = false;
	bTeleportViewBlendActive = false;
	CurrentWritingDesk = Desk;
	StopRun();
	UpdateInteractPrompt();

	PlayerController->SetIgnoreMoveInput(true);
	PlayerController->SetIgnoreLookInput(true);
	PlayerController->SetViewTargetWithBlend(Desk, InspectViewBlendDuration);
	PlayerController->bShowMouseCursor = true;
	bClickEventsEnabledBeforeInspect = PlayerController->bEnableClickEvents;
	PlayerController->bEnableClickEvents = true;

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	PlayerController->SetInputMode(InputMode);

	ActiveWritingWidget->AddToViewport();
	if (!ActiveWritingWidget->IsInViewport()) { ExitWritingMode(); return false; }
	Desk->OnWritingSessionStarted();
	return true;
}

void APlayerCharacter::ExitWritingMode()
{
	if (!bIsWriting)
	{
		return;
	}

	bIsWriting = false;
	if (ActiveWritingWidget) ActiveWritingWidget->RemoveFromParent();
	ActiveWritingWidget = nullptr;
	bHasMoveInput = false;
	CurrentWritingDesk = nullptr;

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController)
	{
		PlayerController->SetViewTargetWithBlend(this, InspectViewBlendDuration);
		PlayerController->SetIgnoreMoveInput(false);
		PlayerController->SetIgnoreLookInput(false);
		PlayerController->bShowMouseCursor = false;
		PlayerController->bEnableClickEvents = bClickEventsEnabledBeforeInspect;
		PlayerController->SetInputMode(FInputModeGameOnly());
	}

	UpdateInteractPrompt();
	OnWritingExitedNative.Broadcast();
}

void APlayerCharacter::SetBlockPlayerInput(bool bBlock)
{
	bBlockPlayerInput = bBlock;
	if (bBlockPlayerInput)
	{
		bHasMoveInput = false;
	}
}

void APlayerCharacter::EnterNPCDialogueMode(UUserWidget* FocusWidget)
{
	const bool bWasInNPCDialogue = bIsInNPCDialogue;
	bIsInNPCDialogue = true;
	UpdateInteractPrompt();
	bHasMoveInput = false;
	bTeleportViewBlendActive = false;

	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		MovementComponent->StopMovementImmediately();
	}

	StopRun();
	StopJump();

	AController* OwningController = GetController();
	if (OwningController && !bWasInNPCDialogue)
	{
		OwningController->SetIgnoreMoveInput(true);
		OwningController->SetIgnoreLookInput(true);
	}

	APlayerController* PlayerController = Cast<APlayerController>(OwningController);
	if (!PlayerController)
	{
		return;
	}

	PlayerController->bShowMouseCursor = true;

	FInputModeGameAndUI InputMode;
	if (FocusWidget)
	{
		InputMode.SetWidgetToFocus(FocusWidget->TakeWidget());
	}
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PlayerController->SetInputMode(InputMode);
}

void APlayerCharacter::ExitNPCDialogueMode()
{
	if (!bIsInNPCDialogue)
	{
		return;
	}

	bIsInNPCDialogue = false;
	bHasMoveInput = false;

	AController* OwningController = GetController();
	if (OwningController)
	{
		OwningController->SetIgnoreMoveInput(false);
		OwningController->SetIgnoreLookInput(false);
	}

	APlayerController* PlayerController = Cast<APlayerController>(OwningController);
	if (PlayerController)
	{
		PlayerController->bShowMouseCursor = false;
		PlayerController->SetInputMode(FInputModeGameOnly());
	}

	UpdateInteractPrompt();
}

bool APlayerCharacter::IsInNPCDialogueMode() const
{
	return bIsInNPCDialogue;
}

void APlayerCharacter::SetCurrentQuestDetailUI(UUserWidget* InWidget)
{
	CurrentQuestDetailUI = InWidget;
}

void APlayerCharacter::ClearCurrentQuestDetailUI()
{
	CurrentQuestDetailUI = nullptr;
}
void APlayerCharacter::HideFirstPersonBodyParts()
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!CharacterMesh)
	{
		UE_LOG(LogPlayerCharacter, Warning, TEXT("PlayerCharacter could not hide first-person body parts because GetMesh() returned null."));
		return;
	}

	const auto HideFirstExistingBone = [CharacterMesh](TConstArrayView<FName> BoneNames) -> bool
	{
		for (const FName BoneName : BoneNames)
		{
			if (CharacterMesh->GetBoneIndex(BoneName) == INDEX_NONE)
			{
				UE_LOG(LogPlayerCharacter, Warning, TEXT("PlayerCharacter first-person hide bone '%s' was not found on mesh '%s'."), *BoneName.ToString(), *GetNameSafe(CharacterMesh));
				continue;
			}

			CharacterMesh->HideBoneByName(BoneName, EPhysBodyOp::PBO_None);
			return true;
		}

		return false;
	};

	const FName HeadBoneCandidates[] = { TEXT("head"), TEXT("Head"), TEXT("head_01") };
	HideFirstExistingBone(HeadBoneCandidates);

	const FName NeckBoneCandidates[] = { TEXT("neck"), TEXT("neck_01") };
	HideFirstExistingBone(NeckBoneCandidates);
}

void APlayerCharacter::TraceForInteractable()
{
	if (!GetWorld() || !FirstPersonCamera)
	{
		AActor* OverlapCandidate = ChooseOverlapInteractCandidate();
		SetCurrentInteractActor(OverlapCandidate, OverlapCandidate != nullptr);
		return;
	}

	const FVector TraceStart = FirstPersonCamera->GetComponentLocation();
	const FVector TraceEnd = TraceStart + FirstPersonCamera->GetForwardVector() * InteractionTraceDistance;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PlayerInteractionTrace), false, this);
	FHitResult HitResult;
	const bool bHit = GetWorld()->SweepSingleByChannel(HitResult, TraceStart, TraceEnd, FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(InteractionTraceRadius), QueryParams);

	AActor* HitActor = bHit ? HitResult.GetActor() : nullptr;
	if (HitActor && HitActor->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()))
	{
		TScriptInterface<IInteractInterface> HitInteractable;
		HitInteractable.SetObject(HitActor);
		HitInteractable.SetInterface(Cast<IInteractInterface>(HitActor));
		SetCurrentInteractableFromTrace(HitInteractable);
		return;
	}

	AActor* OverlapCandidate = ChooseOverlapInteractCandidate();
	SetCurrentInteractActor(OverlapCandidate, OverlapCandidate != nullptr);
}

void APlayerCharacter::SetCurrentInteractableFromTrace(TScriptInterface<IInteractInterface> NewInteractable)
{
	AActor* TraceActor = Cast<AActor>(NewInteractable.GetObject());
	if (TraceActor)
	{
		SetCurrentInteractActor(TraceActor, false);
		return;
	}

	SetCurrentInteractActor(nullptr, false);
}

void APlayerCharacter::SetCurrentInteractable(TScriptInterface<IInteractInterface> NewInteractable)
{
	AActor* OverlapActor = Cast<AActor>(NewInteractable.GetObject());
	if (!OverlapActor)
	{
		return;
	}

	OverlapInteractCandidates.AddUnique(OverlapActor);
	if (!CurrentInteractActor || bCurrentInteractableFromOverlap)
	{
		AActor* OverlapCandidate = ChooseOverlapInteractCandidate();
		SetCurrentInteractActor(OverlapCandidate, OverlapCandidate != nullptr);
	}
}

void APlayerCharacter::ClearCurrentInteractable(UObject* InteractableObject)
{
	if (!InteractableObject)
	{
		OverlapInteractCandidates.Reset();
		SetCurrentInteractActor(nullptr, false);
		return;
	}

	OverlapInteractCandidates.Remove(Cast<AActor>(InteractableObject));
	if (CurrentInteractActor == InteractableObject && bCurrentInteractableFromOverlap)
	{
		AActor* OverlapCandidate = ChooseOverlapInteractCandidate();
		SetCurrentInteractActor(OverlapCandidate, OverlapCandidate != nullptr);
	}
}

void APlayerCharacter::SetCurrentInteractActor(AActor* NewInteractActor, bool bFromOverlap)
{
	if (CurrentInteractActor == NewInteractActor && bCurrentInteractableFromOverlap == bFromOverlap)
	{
		return;
	}

	CurrentInteractActor = NewInteractActor;
	CurrentInteractable = TScriptInterface<IInteractInterface>();
	if (NewInteractActor && NewInteractActor->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()))
	{
		CurrentInteractable.SetObject(NewInteractActor);
		CurrentInteractable.SetInterface(Cast<IInteractInterface>(NewInteractActor));
	}

	bCurrentInteractableFromOverlap = bFromOverlap && CurrentInteractActor != nullptr;
	UpdateInteractPrompt();
}

void APlayerCharacter::RemoveInvalidOverlapInteractCandidates()
{
	OverlapInteractCandidates.RemoveAll([](const TObjectPtr<AActor>& Candidate)
	{
		return !IsValid(Candidate) || !Candidate->GetClass()->ImplementsInterface(UInteractInterface::StaticClass());
	});
}

AActor* APlayerCharacter::ChooseOverlapInteractCandidate()
{
	RemoveInvalidOverlapInteractCandidates();

	AActor* BestCandidate = nullptr;
	float BestDistanceSquared = TNumericLimits<float>::Max();
	const FVector ReferenceLocation = FirstPersonCamera ? FirstPersonCamera->GetComponentLocation() : GetActorLocation();

	for (AActor* Candidate : OverlapInteractCandidates)
	{
		if (!Candidate)
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(ReferenceLocation, Candidate->GetActorLocation());
		if (!BestCandidate || DistanceSquared < BestDistanceSquared)
		{
			BestCandidate = Candidate;
			BestDistanceSquared = DistanceSquared;
		}
	}

	return BestCandidate;
}

UPlayerHUDWidget* APlayerCharacter::FindPlayerHUD() const
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return nullptr;
	}

	TArray<UUserWidget*> FoundWidgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PlayerController, FoundWidgets, UPlayerHUDWidget::StaticClass(), false);
	for (UUserWidget* Widget : FoundWidgets)
	{
		if (UPlayerHUDWidget* PlayerHUD = Cast<UPlayerHUDWidget>(Widget))
		{
			return PlayerHUD;
		}
	}

	return nullptr;
}

void APlayerCharacter::UpdateInteractPrompt() const
{
	UPlayerHUDWidget* PlayerHUD = FindPlayerHUD();
	if (!PlayerHUD)
	{
		return;
	}

	if (bIsInspecting || bIsWriting || bIsInNPCDialogue || !CurrentInteractActor)
	{
		PlayerHUD->HideInteractPrompt();
		return;
	}

	const FText PromptText = IInteractInterface::GetInteractTextFromObject(CurrentInteractActor);
	if (PromptText.IsEmpty())
	{
		PlayerHUD->HideInteractPrompt();
		return;
	}

	PlayerHUD->ShowInteractPrompt(PromptText);
}
void APlayerCharacter::TryInteract()
{
	if (bIsInspecting || bIsWriting || bIsInNPCDialogue || bBlockPlayerInput)
	{
		return;
	}

	AActor* CurrentInteractableObject = CurrentInteractActor;
	if (!CurrentInteractableObject)
	{
		return;
	}

	IInteractInterface::Execute_Interact(CurrentInteractableObject, this);
}

void APlayerCharacter::HandleEscape()
{
	if (bIsWriting)
	{
		ExitWritingMode();
		return;
	}

	if (bIsInspecting)
	{
		ExitInspectMode();
	}
}

AActor* APlayerCharacter::GetCurrentInteractableActor() const
{
	return CurrentInteractActor;
}
void APlayerCharacter::AddItem(const FDispatchItemInfo& NewItem)
{
	for (FDispatchItemInfo& ExistingItem : InventoryItems)
	{
		if (ExistingItem.ItemID != NewItem.ItemID)
		{
			continue;
		}

		if (ExistingItem.Count < ExistingItem.MaxStack)
		{
			ExistingItem.Count = FMath::Min(ExistingItem.Count + NewItem.Count, ExistingItem.MaxStack);
		}
		return;
	}

	InventoryItems.Add(NewItem);
}
TArray<FDispatchItemInfo> APlayerCharacter::GetInventoryItems() const
{
	return InventoryItems;
}

int32 APlayerCharacter::GetItemCount(const FName ItemID) const
{
	return ItemID.IsNone() ? 0 : CountInventoryItem(InventoryItems, ItemID);
}

bool APlayerCharacter::CollectLetter(const ULetterDefinition* Letter)
{
	if (!IsValid(Letter) || !Letter->IsDefinitionValid())
	{
		return false;
	}
	if (FindCollectedLetter(Letter->LetterID))
	{
		return true;
	}
	if (InventoryItems.ContainsByPredicate(
		[Letter](const FDispatchItemInfo& Item)
		{
			return Item.ItemID == Letter->LetterID;
		}))
	{
		return false;
	}

	InventoryItems.Add(Letter->MakeInventoryItemInfo());
	return FindCollectedLetter(Letter->LetterID) == Letter;
}

ULetterDefinition* APlayerCharacter::FindCollectedLetter(const FName LetterID) const
{
	if (LetterID.IsNone())
	{
		return nullptr;
	}
	for (const FDispatchItemInfo& Item : InventoryItems)
	{
		if (Item.ItemID == LetterID && IsValid(Item.LetterDefinition))
		{
			return Item.LetterDefinition.Get();
		}
	}
	return nullptr;
}

int32 APlayerCharacter::GetConsumableItemCount(const FName ItemID) const
{
	return ItemID.IsNone() ? 0 : CountInventoryItem(InventoryItems, ItemID, true);
}

bool APlayerCharacter::CanApplyItemTransaction(
	const TArray<FCommissionItemAmount>& RemovedItems,
	const TArray<FCommissionItemAmount>& GrantedItems) const
{
	TArray<FDispatchItemInfo> Candidate = InventoryItems;
	return TryApplyInventoryTransaction(Candidate, RemovedItems, GrantedItems);
}

bool APlayerCharacter::ApplyItemTransaction(
	const TArray<FCommissionItemAmount>& RemovedItems,
	const TArray<FCommissionItemAmount>& GrantedItems)
{
	TArray<FDispatchItemInfo> Candidate = InventoryItems;
	if (!TryApplyInventoryTransaction(Candidate, RemovedItems, GrantedItems))
	{
		return false;
	}
	InventoryItems = MoveTemp(Candidate);
	return true;
}



