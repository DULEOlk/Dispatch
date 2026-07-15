#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCageDoorActorTest,
	"Dispatch.Interactable.CageDoor.ApiAndToggle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCageDoorActorTest::RunTest(const FString& Parameters)
{
	UClass* DoorClass = FindObject<UClass>(nullptr, TEXT("/Script/Dispatch.CageDoorActor"));
	TestNotNull(TEXT("Cage door class exists"), DoorClass);
	if (!DoorClass)
	{
		return false;
	}

	for (const FName PropertyName : {
		TEXT("DoorPivot"), TEXT("DoorMesh"), TEXT("InteractionBox"),
		TEXT("OpenAngle"), TEXT("OpenDuration"), TEXT("OpenSound"),
		TEXT("CloseSound"), TEXT("bStartsOpen")})
	{
		TestNotNull(*FString::Printf(TEXT("%s property exists"), *PropertyName.ToString()),
			FindFProperty<FProperty>(DoorClass, PropertyName));
	}

	TestNotNull(TEXT("Interact function exists"), DoorClass->FindFunctionByName(TEXT("Interact")));

	AActor* Door = NewObject<AActor>(GetTransientPackage(), DoorClass);
	TestNotNull(TEXT("Cage door instance exists"), Door);
	if (!Door)
	{
		return false;
	}

	TestEqual(TEXT("Closed door prompts to open"),
		IInteractInterface::GetInteractTextFromObject(Door).ToString(), FString(TEXT("E \u5F00\u95E8")));
	IInteractInterface::InteractWithObject(Door);
	TestEqual(TEXT("Opening door prompts to close"),
		IInteractInterface::GetInteractTextFromObject(Door).ToString(), FString(TEXT("E \u5173\u95E8")));

	return true;
}

#endif
