#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Story/StoryDirector.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDirectorObjectivePersistenceTest,
	"Dispatch.Story.HUDStatus.ObjectivePersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDirectorObjectivePersistenceTest::RunTest(const FString& Parameters)
{
	AStoryDirector* Director = NewObject<AStoryDirector>();
	Director->SetCurrentObjective(FText::FromString(TEXT("Open the mailbox")));
	TestEqual(TEXT("Director stores objective without a HUD"),
		Director->GetCurrentObjective().ToString(), FString(TEXT("Open the mailbox")));
	Director->ClearCurrentObjective();
	TestTrue(TEXT("Director clears stored objective"),
		Director->GetCurrentObjective().IsEmpty());
	Director->SetObjectiveMarkerTarget(TEXT("Location.Mailbox.Main"));
	TestEqual(TEXT("Director stores marker target without a HUD"),
		Director->GetObjectiveMarkerTarget(), FName(TEXT("Location.Mailbox.Main")));
	Director->ClearObjectiveMarkerTarget();
	TestTrue(TEXT("Director clears stored marker target"),
		Director->GetObjectiveMarkerTarget().IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDStatusStateTreeApiTest,
	"Dispatch.Story.HUDStatus.StateTreeApi",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDStatusStateTreeApiTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Objective task editor name"),
		FStoryStateTreeSetObjectiveTask::StaticStruct()->GetMetaData(TEXT("DisplayName")),
		FString(TEXT("Story: Set Objective")));
	TestEqual(TEXT("Clear objective task editor name"),
		FStoryStateTreeClearObjectiveTask::StaticStruct()->GetMetaData(TEXT("DisplayName")),
		FString(TEXT("Story: Clear Objective")));
	TestEqual(TEXT("Environment task editor name"),
		FStoryStateTreeSetDayNightTask::StaticStruct()->GetMetaData(TEXT("DisplayName")),
		FString(TEXT("Story: Set Day/Night")));
	TestEqual(TEXT("Show marker task editor name"),
		FStoryStateTreeShowObjectiveMarkerTask::StaticStruct()->GetMetaData(TEXT("DisplayName")),
		FString(TEXT("Story: Show Objective Marker")));
	TestEqual(TEXT("Hide marker task editor name"),
		FStoryStateTreeHideObjectiveMarkerTask::StaticStruct()->GetMetaData(TEXT("DisplayName")),
		FString(TEXT("Story: Hide Objective Marker")));
	TestNotNull(TEXT("Set objective exposes multiline text"),
		FindFProperty<FTextProperty>(
			FStoryStateTreeSetObjectiveTaskInstanceData::StaticStruct(), TEXT("Objective")));
	TestNotNull(TEXT("Day/night task exposes Is Day"),
		FindFProperty<FBoolProperty>(
			FStoryStateTreeSetDayNightTaskInstanceData::StaticStruct(), TEXT("bIsDay")));
	TestNotNull(TEXT("Show marker task exposes Target ID"),
		FindFProperty<FNameProperty>(
			FStoryStateTreeShowObjectiveMarkerTaskInstanceData::StaticStruct(), TEXT("TargetID")));
	TestNotNull(TEXT("Clear objective provides instance data"),
		FStoryStateTreeClearObjectiveTask().GetInstanceDataType());
	TestNotNull(TEXT("Hide marker provides instance data"),
		FStoryStateTreeHideObjectiveMarkerTask().GetInstanceDataType());
	return true;
}

#endif
