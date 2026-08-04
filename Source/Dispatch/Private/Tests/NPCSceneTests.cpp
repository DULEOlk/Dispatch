#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "NPC/NPCSceneTypes.h"
#include "Quest/DispatchContentSettings.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCSceneTypesTest,
	"Dispatch.NPC.Scene.Types",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCSceneTypesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Scene row is a table row"),
		FNPCSceneRow::StaticStruct()->IsChildOf(FTableRowBase::StaticStruct()));
	TestNotNull(TEXT("NPCID exists"), FindFProperty<FNameProperty>(FNPCSceneRow::StaticStruct(), TEXT("NPCID")));
	TestNotNull(TEXT("AnchorID exists"), FindFProperty<FNameProperty>(FNPCSceneRow::StaticStruct(), TEXT("AnchorID")));
	TestNotNull(TEXT("ArrivalMode exists"), FindFProperty<FEnumProperty>(FNPCSceneRow::StaticStruct(), TEXT("ArrivalMode")));
	TestNotNull(TEXT("AcceptanceRadius exists"), FindFProperty<FFloatProperty>(FNPCSceneRow::StaticStruct(), TEXT("AcceptanceRadius")));
	TestNotNull(TEXT("RoutineState exists"), FindFProperty<FEnumProperty>(FNPCSceneRow::StaticStruct(), TEXT("RoutineState")));
	TestNotNull(TEXT("Entry dialogue exists"), FindFProperty<FNameProperty>(FNPCSceneRow::StaticStruct(), TEXT("EntryDialogueTreeID")));
	TestNotNull(TEXT("Entry dialogue policy exists"), FindFProperty<FEnumProperty>(FNPCSceneRow::StaticStruct(), TEXT("EntryDialoguePolicy")));
	TestNotNull(TEXT("Entry dialogue radius exists"), FindFProperty<FFloatProperty>(FNPCSceneRow::StaticStruct(), TEXT("EntryDialogueRadius")));
	TestNotNull(TEXT("Entry dialogue half angle exists"), FindFProperty<FFloatProperty>(FNPCSceneRow::StaticStruct(), TEXT("EntryDialogueHalfAngle")));
	TestNotNull(TEXT("Entry dialogue line-of-sight flag exists"), FindFProperty<FBoolProperty>(FNPCSceneRow::StaticStruct(), TEXT("bRequireLineOfSight")));
	TestNotNull(TEXT("Interaction dialogue exists"), FindFProperty<FNameProperty>(FNPCSceneRow::StaticStruct(), TEXT("InteractionDialogueTreeID")));
	TestNotNull(TEXT("Wait flag exists"), FindFProperty<FBoolProperty>(FNPCSceneRow::StaticStruct(), TEXT("bWaitForEntryDialogue")));
	TestNotNull(TEXT("Idle radius exists"), FindFProperty<FFloatProperty>(FNPCSceneRow::StaticStruct(), TEXT("IdleRadius")));
	TestNotNull(TEXT("Exit policy exists"), FindFProperty<FEnumProperty>(FNPCSceneRow::StaticStruct(), TEXT("ExitPolicy")));
	TestNotNull(TEXT("Settings expose NPCSceneTable"),
		FindFProperty<FObjectPropertyBase>(UDispatchContentSettings::StaticClass(), TEXT("NPCSceneTable")));

	const FNPCSceneRow Defaults;
	TestEqual(TEXT("Entry dialogue waits for sight by default"), Defaults.EntryDialoguePolicy, ENPCSceneEntryDialoguePolicy::OnSeePlayer);
	TestEqual(TEXT("Default entry dialogue radius"), Defaults.EntryDialogueRadius, 500.0f);
	TestEqual(TEXT("Default entry dialogue half angle"), Defaults.EntryDialogueHalfAngle, 60.0f);
	TestTrue(TEXT("Entry dialogue requires line of sight by default"), Defaults.bRequireLineOfSight);
	return true;
}

#endif
