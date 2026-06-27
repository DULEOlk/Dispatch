#if WITH_AUTOMATION_TESTS

#define protected public
#include "Characters/PlayerCharacter.h"
#undef protected
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterRunSpeedTest, "Dispatch.Player.RunSpeed", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCharacterRunSpeedTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* PlayerCharacter = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Player character should be spawned"), PlayerCharacter);
	if (!PlayerCharacter)
	{
		return false;
	}

	UCharacterMovementComponent* MovementComponent = PlayerCharacter->GetCharacterMovement();
	TestNotNull(TEXT("Character movement should exist"), MovementComponent);
	if (!MovementComponent)
	{
		return false;
	}

	MovementComponent->MaxWalkSpeed = 360.0f;

	PlayerCharacter->StartRun();
	TestEqual(TEXT("Run speed should be 600 cm/s"), MovementComponent->MaxWalkSpeed, 600.0f);

	PlayerCharacter->StopRun();
	TestEqual(TEXT("Stopping run should restore the previous walk speed"), MovementComponent->MaxWalkSpeed, 360.0f);

	PlayerCharacter->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterJumpInputTest, "Dispatch.Player.JumpInput", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCharacterJumpInputTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* PlayerCharacter = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Player character should be spawned"), PlayerCharacter);
	if (!PlayerCharacter)
	{
		return false;
	}

	PlayerCharacter->StartJump();
	TestTrue(TEXT("Starting jump should request a character jump"), PlayerCharacter->bPressedJump);

	PlayerCharacter->StopJump();
	TestFalse(TEXT("Stopping jump should clear the jump request"), PlayerCharacter->bPressedJump);

	PlayerCharacter->Destroy();
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterAirborneViewLimitsTest, "Dispatch.Player.AirborneViewLimits", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCharacterAirborneViewLimitsTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* PlayerCharacter = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Player character should be spawned"), PlayerCharacter);
	if (!PlayerCharacter)
	{
		return false;
	}

	UCharacterMovementComponent* MovementComponent = PlayerCharacter->GetCharacterMovement();
	TestNotNull(TEXT("Character movement should exist"), MovementComponent);
	if (!MovementComponent)
	{
		PlayerCharacter->Destroy();
		return false;
	}

	MovementComponent->SetMovementMode(MOVE_Falling);
	PlayerCharacter->ViewPitch = -70.0f;
	PlayerCharacter->ViewYawOffset = 80.0f;
	PlayerCharacter->ClampViewToCurrentLimits();

	TestEqual(TEXT("Airborne view should clamp steep downward pitch"), PlayerCharacter->ViewPitch, -25.0f);
	TestEqual(TEXT("Airborne view should clamp idle yaw offset tightly"), PlayerCharacter->ViewYawOffset, 15.0f);

	PlayerCharacter->bHasMoveInput = true;
	PlayerCharacter->Look(FInputActionValue(FVector2D(-100.0f, 0.0f)));
	TestEqual(TEXT("Airborne moving look should keep yaw offset tight"), PlayerCharacter->ViewYawOffset, -15.0f);

	PlayerCharacter->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterFirstPersonCameraHierarchyTest, "Dispatch.Player.FirstPersonCameraHierarchy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayerCharacterFirstPersonCameraHierarchyTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* PlayerCharacter = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Player character should be spawned"), PlayerCharacter);
	if (!PlayerCharacter)
	{
		return false;
	}

	USceneComponent* CameraRoot = Cast<USceneComponent>(
		PlayerCharacter->GetDefaultSubobjectByName(TEXT("CameraRoot")));
	TestNotNull(TEXT("CameraRoot should exist"), CameraRoot);

	UCameraComponent* FirstPersonCamera = Cast<UCameraComponent>(
		PlayerCharacter->GetDefaultSubobjectByName(TEXT("FirstPersonCamera")));
	TestNotNull(TEXT("FirstPersonCamera should exist"), FirstPersonCamera);

	UCapsuleComponent* CapsuleComponent = PlayerCharacter->GetCapsuleComponent();
	TestNotNull(TEXT("CapsuleComponent should exist"), CapsuleComponent);

	if (CameraRoot && FirstPersonCamera && CapsuleComponent)
	{
		TestEqual(TEXT("CameraRoot should attach to the capsule"), CameraRoot->GetAttachParent(), Cast<USceneComponent>(CapsuleComponent));
		TestEqual(TEXT("CameraRoot should define the stable eye rotation center"), CameraRoot->GetRelativeLocation(), FVector(0.0f, 0.0f, 160.0f));
		TestEqual(TEXT("CameraRoot should keep zero relative rotation"), CameraRoot->GetRelativeRotation(), FRotator::ZeroRotator);

		TestEqual(TEXT("FirstPersonCamera should attach to CameraRoot"), FirstPersonCamera->GetAttachParent(), CameraRoot);
		TestEqual(TEXT("FirstPersonCamera should have zero relative location"), FirstPersonCamera->GetRelativeLocation(), FVector::ZeroVector);
		TestEqual(TEXT("FirstPersonCamera should have zero relative rotation"), FirstPersonCamera->GetRelativeRotation(), FRotator::ZeroRotator);
		TestTrue(TEXT("FirstPersonCamera should use pawn control rotation"), FirstPersonCamera->bUsePawnControlRotation);
		TestTrue(TEXT("FirstPersonCamera should not attach to the character mesh"), FirstPersonCamera->GetAttachParent() != Cast<USceneComponent>(PlayerCharacter->GetMesh()));
	}

	PlayerCharacter->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterHideFirstPersonBodyPartsCallableTest, "Dispatch.Player.HideFirstPersonBodyPartsCallable", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCharacterHideFirstPersonBodyPartsCallableTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* PlayerCharacter = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Player character should be spawned"), PlayerCharacter);
	if (!PlayerCharacter)
	{
		return false;
	}

	PlayerCharacter->HideFirstPersonBodyParts();

	PlayerCharacter->Destroy();
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterNativeInteractKeyFallbackTest, "Dispatch.Player.NativeInteractKeyFallback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCharacterNativeInteractKeyFallbackTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	APlayerCharacter* PlayerCharacter = World->SpawnActor<APlayerCharacter>();
	TestNotNull(TEXT("Player character should be spawned"), PlayerCharacter);
	if (!PlayerCharacter)
	{
		return false;
	}

	PlayerCharacter->InteractAction = NewObject<UInputAction>(PlayerCharacter);
	UEnhancedInputComponent* InputComponent = NewObject<UEnhancedInputComponent>(PlayerCharacter);
	PlayerCharacter->SetupPlayerInputComponent(InputComponent);

	bool bHasNativeEInteractBinding = false;
	for (const FInputKeyBinding& Binding : InputComponent->KeyBindings)
	{
		if (Binding.Chord.Key == EKeys::E && Binding.KeyEvent == IE_Pressed)
		{
			bHasNativeEInteractBinding = true;
			break;
		}
	}

	TestTrue(TEXT("Player should bind native E interact fallback even when InteractAction exists"), bHasNativeEInteractBinding);

	PlayerCharacter->Destroy();
	return true;
}
#endif
