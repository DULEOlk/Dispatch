#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/GuideCommentSystemComponent.h"
#include "Component/GuideEventSourceComponent.h"
#include "Controller/DispatchPlayerController.h"
#include "Engine/DataTable.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuideEventSourceComponentApiTest, "Dispatch.GuideEventSource.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideEventSourceComponentApiTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("EventID property exists"), FindFProperty<FNameProperty>(UGuideEventSourceComponent::StaticClass(), TEXT("EventID")));
	TestNotNull(TEXT("bTriggerOnlyOnce property exists"), FindFProperty<FBoolProperty>(UGuideEventSourceComponent::StaticClass(), TEXT("bTriggerOnlyOnce")));
	TestNotNull(TEXT("bHasTriggered property exists"), FindFProperty<FBoolProperty>(UGuideEventSourceComponent::StaticClass(), TEXT("bHasTriggered")));

	UFunction* TriggerFunction = UGuideEventSourceComponent::StaticClass()->FindFunctionByName(TEXT("TriggerGuideEvent"));
	TestNotNull(TEXT("TriggerGuideEvent exists"), TriggerFunction);
	if (TriggerFunction)
	{
		TestTrue(TEXT("TriggerGuideEvent is blueprint callable"), TriggerFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	UFunction* NotifyFunction = ADispatchPlayerController::StaticClass()->FindFunctionByName(TEXT("NotifyGuideEventFromActor"));
	TestNotNull(TEXT("NotifyGuideEventFromActor exists"), NotifyFunction);
	if (NotifyFunction)
	{
		TestTrue(TEXT("NotifyGuideEventFromActor is blueprint callable"), NotifyFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	TestNotNull(TEXT("PlayerHUDWidgetClass property exists"),
		FindFProperty<FClassProperty>(ADispatchPlayerController::StaticClass(), TEXT("PlayerHUDWidgetClass")));

	for (const FName FunctionName : {TEXT("GetPlayerHUDWidget"), TEXT("SetPlayerHUDVisible")})
	{
		UFunction* Function = ADispatchPlayerController::StaticClass()->FindFunctionByName(FunctionName);
		TestNotNull(*FString::Printf(TEXT("%s exists"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(TEXT("HUD controller function is blueprint callable"),
				Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}


	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuideEventSourceComponentTriggerTest, "Dispatch.GuideEventSource.Trigger", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideEventSourceComponentTriggerTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADispatchPlayerController* PlayerController = TestWorld->SpawnActor<ADispatchPlayerController>();
	AActor* SourceActor = TestWorld->SpawnActor<AActor>();
	TestNotNull(TEXT("Player controller spawned"), PlayerController);
	TestNotNull(TEXT("Source actor spawned"), SourceActor);
	if (!PlayerController || !SourceActor)
	{
		return false;
	}

	UDataTable* TestTable = NewObject<UDataTable>();
	TestTable->RowStruct = FGuideCommentRow::StaticStruct();

	FGuideCommentRow StartRow;
	StartRow.EventID = TEXT("Start");
	StartRow.NeedStage = TEXT("None");
	StartRow.NextStage = TEXT("Ready");
	TestTable->AddRow(TEXT("StartRow"), StartRow);

	FGuideCommentRow SourceRow;
	SourceRow.EventID = TEXT("Inspect");
	SourceRow.NeedStage = TEXT("Ready");
	SourceRow.NextStage = TEXT("Done");
	SourceRow.bOnlyOnce = false;
	TestTable->AddRow(TEXT("InspectRow"), SourceRow);

	UGuideCommentSystemComponent* GuideSystem = NewObject<UGuideCommentSystemComponent>(PlayerController);
	PlayerController->AddInstanceComponent(GuideSystem);
	GuideSystem->GuideCommentTable = TestTable;
	GuideSystem->InitGuideCommentSystem();

	UGuideEventSourceComponent* EventSource = NewObject<UGuideEventSourceComponent>(SourceActor);
	SourceActor->AddInstanceComponent(EventSource);
	EventSource->EventID = TEXT("Inspect");

	PlayerController->NotifyGuideEventFromActor(SourceActor);
	TestTrue(TEXT("Event source records first trigger"), EventSource->bHasTriggered);
	TestEqual(TEXT("Guide system receives source event"), GuideSystem->CurrentGuideStage, FName(TEXT("Done")));

	GuideSystem->CurrentGuideStage = TEXT("Ready");
	PlayerController->NotifyGuideEventFromActor(SourceActor);
	TestEqual(TEXT("One-shot event source does not trigger twice"), GuideSystem->CurrentGuideStage, FName(TEXT("Ready")));

	EventSource->bTriggerOnlyOnce = false;
	PlayerController->NotifyGuideEventFromActor(SourceActor);
	TestEqual(TEXT("Reusable event source can trigger again"), GuideSystem->CurrentGuideStage, FName(TEXT("Done")));

	EventSource->EventID = NAME_None;
	GuideSystem->CurrentGuideStage = TEXT("Ready");
	PlayerController->NotifyGuideEventFromActor(SourceActor);
	TestEqual(TEXT("None event id does not trigger"), GuideSystem->CurrentGuideStage, FName(TEXT("Ready")));

    ADispatchPlayerController* PlayerControllerWithoutGuideSystem = TestWorld->SpawnActor<ADispatchPlayerController>();
    UGuideEventSourceComponent* EventSourceWithoutGuideSystem = NewObject<UGuideEventSourceComponent>(SourceActor);
    SourceActor->AddInstanceComponent(EventSourceWithoutGuideSystem);
    EventSourceWithoutGuideSystem->EventID = TEXT("NoSystem");
    EventSourceWithoutGuideSystem->TriggerGuideEvent(PlayerControllerWithoutGuideSystem);
    TestTrue(TEXT("Event source records trigger after a valid event attempt"), EventSourceWithoutGuideSystem->bHasTriggered);


	return true;
}

#endif
