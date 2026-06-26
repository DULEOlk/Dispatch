#if WITH_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Actors/InteractableDoor.h"
#include "Engine/World.h"
#include "Interface/InteractInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractableDoorTest, "Dispatch.Interaction.InteractableDoor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInteractableDoorTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	TestNotNull(TEXT("World should be created"), World);
	if (!World)
	{
		return false;
	}

	AInteractableDoor* Door = World->SpawnActor<AInteractableDoor>();
	TestNotNull(TEXT("Door should be spawned"), Door);
	if (!Door)
	{
		return false;
	}

	const FString ExpectedPrompt = FString(TEXT("\u6309 E \u8fdb\u5165"));
	TestTrue(TEXT("Door should implement IInteractInterface"), Door->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestEqual(TEXT("Door prompt text"), IInteractInterface::GetInteractTextFromObject(Door).ToString(), ExpectedPrompt);

	Door->Destroy();
	return true;
}

#endif