#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/NPCCharacter.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Quest/QuestTypes.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/UCommissionUIBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionUIBaseApiTest, "Dispatch.Widget.CommissionUIBase.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionUIBaseApiTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("TargetNPC property exists"), FindFProperty<FObjectProperty>(UCommissionUIBase::StaticClass(), TEXT("TargetNPC")));
	TestNotNull(TEXT("AvailableQuests property exists"), FindFProperty<FArrayProperty>(UCommissionUIBase::StaticClass(), TEXT("AvailableQuests")));
	TestNotNull(TEXT("SelectedQuest property exists"), FindFProperty<FStructProperty>(UCommissionUIBase::StaticClass(), TEXT("SelectedQuest")));
	TestNotNull(TEXT("SelectedQuestIndex property exists"), FindFProperty<FIntProperty>(UCommissionUIBase::StaticClass(), TEXT("SelectedQuestIndex")));
	TestNotNull(TEXT("CurrentNPCInfo property exists"), FindFProperty<FStructProperty>(UCommissionUIBase::StaticClass(), TEXT("CurrentNPCInfo")));

	const TArray<FName> RequiredCallableNames = {
		TEXT("InitializeCommissionUI"),
		TEXT("SelectQuestByIndex"),
		TEXT("ConfirmCommission")
	};

	for (const FName FunctionName : RequiredCallableNames)
	{
		const UFunction* Function = UCommissionUIBase::StaticClass()->FindFunctionByName(FunctionName);
		TestNotNull(FString::Printf(TEXT("%s exists"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint callable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	const TArray<FName> RequiredEventNames = {
		TEXT("OnNPCInfoUpdated"),
		TEXT("OnQuestListUpdated"),
		TEXT("OnSelectedQuestUpdated"),
		TEXT("OnCommissionAssigned")
	};

	for (const FName EventName : RequiredEventNames)
	{
		const UFunction* Function = UCommissionUIBase::StaticClass()->FindFunctionByName(EventName);
		TestNotNull(FString::Printf(TEXT("%s event exists"), *EventName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint event"), *EventName.ToString()), Function->HasAnyFunctionFlags(FUNC_Event));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionUIBaseBehaviorTest, "Dispatch.Widget.CommissionUIBase.Behavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionUIBaseBehaviorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ANPCCharacter* NPC = TestWorld->SpawnActor<ANPCCharacter>();
	UCommissionUIBase* Widget = NewObject<UCommissionUIBase>(TestWorld);
	TestNotNull(TEXT("NPC spawned"), NPC);
	TestNotNull(TEXT("Commission widget created"), Widget);
	if (!NPC || !Widget)
	{
		return false;
	}

	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("Mara");
	NPC->NPCInfoComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Mara"));

	FQuestInfo FirstQuest;
	FirstQuest.QuestID = TEXT("BridgeRun");
	FirstQuest.QuestTitle = FText::FromString(TEXT("Bridge Run"));

	FQuestInfo SecondQuest;
	SecondQuest.QuestID = TEXT("MillDelivery");
	SecondQuest.QuestTitle = FText::FromString(TEXT("Mill Delivery"));

	const TArray<FQuestInfo> Quests = {FirstQuest, SecondQuest};
	Widget->InitializeCommissionUI(NPC, Quests);

	TestEqual(TEXT("Initialize stores target NPC"), Widget->TargetNPC.Get(), NPC);
	TestEqual(TEXT("Initialize stores quest list"), Widget->AvailableQuests.Num(), 2);
	TestEqual(TEXT("Initialize clears selected quest index"), Widget->SelectedQuestIndex, INDEX_NONE);
	TestEqual(TEXT("Initialize clears selected quest"), Widget->SelectedQuest.QuestID, NAME_None);
	TestEqual(TEXT("Initialize stores current NPC info"), Widget->CurrentNPCInfo.NPCID, FName(TEXT("Mara")));

	TestFalse(TEXT("Invalid selection is rejected"), Widget->SelectQuestByIndex(5));
	TestEqual(TEXT("Invalid selection keeps index cleared"), Widget->SelectedQuestIndex, INDEX_NONE);

	TestTrue(TEXT("Valid selection succeeds"), Widget->SelectQuestByIndex(1));
	TestEqual(TEXT("Selection stores index"), Widget->SelectedQuestIndex, 1);
	TestEqual(TEXT("Selection stores quest"), Widget->SelectedQuest.QuestID, FName(TEXT("MillDelivery")));

	TestTrue(TEXT("Confirm forwards selected quest to NPC commission component"), Widget->ConfirmCommission());
	TestTrue(TEXT("NPC commission component has active commission"), NPC->NPCCommissionComponent->bHasActiveCommission);
	TestEqual(TEXT("NPC commission component stores selected quest"), NPC->NPCCommissionComponent->ActiveCommission.QuestID, FName(TEXT("MillDelivery")));

	return true;
}

#endif