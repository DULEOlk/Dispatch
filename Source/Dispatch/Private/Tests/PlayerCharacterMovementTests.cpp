#if WITH_AUTOMATION_TESTS

#include "Characters/PlayerCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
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

#endif
