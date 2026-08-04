#if WITH_DEV_AUTOMATION_TESTS

#include "Component/NPCRoutineComponent.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCRoutineSceneEventsTest,
	"Dispatch.NPC.Routine.SceneEvents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCRoutineSceneEventsTest::RunTest(const FString& Parameters)
{
	UNPCRoutineComponent* Routine = NewObject<UNPCRoutineComponent>();
	int32 StateChanges = 0;
	ENPCRoutineState ObservedPrevious = ENPCRoutineState::Idle;
	ENPCRoutineState ObservedNew = ENPCRoutineState::Idle;
	Routine->OnRoutineStateChangedNative.AddLambda(
		[&](const ENPCRoutineState Previous, const ENPCRoutineState NewState)
		{
			++StateChanges;
			ObservedPrevious = Previous;
			ObservedNew = NewState;
		});
	Routine->SetRoutineState(ENPCRoutineState::Idle);
	TestEqual(TEXT("Unchanged state does not broadcast"), StateChanges, 0);
	Routine->SetRoutineState(ENPCRoutineState::Sitting);
	TestEqual(TEXT("Changed state broadcasts once"), StateChanges, 1);
	TestEqual(TEXT("Delegate reports previous state"), ObservedPrevious, ENPCRoutineState::Idle);
	TestEqual(TEXT("Delegate reports new state"), ObservedNew, ENPCRoutineState::Sitting);

	int32 Starts = 0;
	int32 Completions = 0;
	int32 Failures = 0;
	Routine->OnNPCMoveStartedNative.AddLambda([&]() { ++Starts; });
	Routine->OnNPCMoveCompletedNative.AddLambda([&]() { ++Completions; });
	Routine->OnNPCMoveFailedNative.AddLambda([&]() { ++Failures; });
	Routine->NotifyMoveStarted();
	Routine->NotifyMoveCompleted();
	Routine->NotifyMoveFailed();
	TestEqual(TEXT("Move start broadcasts"), Starts, 1);
	TestEqual(TEXT("Move completion broadcasts"), Completions, 1);
	TestEqual(TEXT("Move failure broadcasts"), Failures, 1);
	return true;
}

#endif
