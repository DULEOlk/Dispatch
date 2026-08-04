#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "NPC/NPCSceneTypes.h"
#include "StateTreeExecutionTypes.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneStateTreeTaskTest,
	"Dispatch.Story.Flow.NPCSceneTask",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneStateTreeTaskTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* TaskStruct = FStoryStateTreePlayNPCSceneTask::StaticStruct();
	const UScriptStruct* DataStruct = FStoryStateTreePlayNPCSceneTaskInstanceData::StaticStruct();
	TestEqual(TEXT("Task display name"), TaskStruct->GetMetaData(TEXT("DisplayName")), FString(TEXT("Story: Play NPC Scene")));
	TestNotNull(TEXT("Task exposes SceneID"), FindFProperty<FNameProperty>(DataStruct, TEXT("SceneID")));
	const FProperty* ActiveNPCID = DataStruct->FindPropertyByName(TEXT("ActiveNPCID"));
	TestNotNull(TEXT("Task tracks NPC privately"), ActiveNPCID);
	if (ActiveNPCID)
	{
		TestFalse(TEXT("Runtime NPC ID is not editable"), ActiveNPCID->HasAnyPropertyFlags(CPF_Edit));
	}

	const FStoryStateTreePlayNPCSceneTask Task;
	TestTrue(TEXT("Task ticks while scene is pending"), Task.bShouldCallTick);
	TestEqual(TEXT("Moving waits"), Task.MapSceneStatus(ENPCSceneStatus::Moving), EStateTreeRunStatus::Running);
	TestEqual(TEXT("Player visibility waits"), Task.MapSceneStatus(ENPCSceneStatus::WaitingForPlayer), EStateTreeRunStatus::Running);
	TestEqual(TEXT("Entry dialogue waits"), Task.MapSceneStatus(ENPCSceneStatus::WaitingForEntryDialogue), EStateTreeRunStatus::Running);
	TestEqual(TEXT("Active succeeds"), Task.MapSceneStatus(ENPCSceneStatus::Active), EStateTreeRunStatus::Succeeded);
	TestEqual(TEXT("Failure fails"), Task.MapSceneStatus(ENPCSceneStatus::Failed), EStateTreeRunStatus::Failed);
	TestEqual(TEXT("Inactive fails"), Task.MapSceneStatus(ENPCSceneStatus::Inactive), EStateTreeRunStatus::Failed);
	return true;
}

#endif
