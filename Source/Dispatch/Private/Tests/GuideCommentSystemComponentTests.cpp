#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/GuideCommentSystemComponent.h"
#include "Engine/DataTable.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuideCommentSystemComponentApiTest, "Dispatch.GuideCommentSystem.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentSystemComponentApiTest::RunTest(const FString& Parameters)
{
	const FTextProperty* CommentTextProperty = FindFProperty<FTextProperty>(FGuideCommentRow::StaticStruct(), TEXT("CommentText"));
	TestNotNull(TEXT("Guide comment row exposes CommentText"), CommentTextProperty);

	TestNotNull(TEXT("Guide comment table property exists"), FindFProperty<FObjectPropertyBase>(UGuideCommentSystemComponent::StaticClass(), TEXT("GuideCommentTable")));
	TestNotNull(TEXT("Current guide stage property exists"), FindFProperty<FNameProperty>(UGuideCommentSystemComponent::StaticClass(), TEXT("CurrentGuideStage")));
	TestNotNull(TEXT("Shown comment ids property exists"), FindFProperty<FSetProperty>(UGuideCommentSystemComponent::StaticClass(), TEXT("ShownCommentIDs")));

	TestNotNull(TEXT("InitGuideCommentSystem is blueprint callable"), UGuideCommentSystemComponent::StaticClass()->FindFunctionByName(TEXT("InitGuideCommentSystem")));
	TestNotNull(TEXT("HandleGuideEvent is blueprint callable"), UGuideCommentSystemComponent::StaticClass()->FindFunctionByName(TEXT("HandleGuideEvent")));
	TestNotNull(TEXT("HideCurrentComment is blueprint callable"), UGuideCommentSystemComponent::StaticClass()->FindFunctionByName(TEXT("HideCurrentComment")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuideCommentSystemComponentSelectionTest, "Dispatch.GuideCommentSystem.Selection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentSystemComponentSelectionTest::RunTest(const FString& Parameters)
{
	UDataTable* TestTable = NewObject<UDataTable>();
	TestTable->RowStruct = FGuideCommentRow::StaticStruct();

	FGuideCommentRow LowPriorityStart;
	LowPriorityStart.EventID = TEXT("Start");
	LowPriorityStart.NeedStage = TEXT("None");
	LowPriorityStart.NextStage = TEXT("Low");
	LowPriorityStart.Priority = 1;
	TestTable->AddRow(TEXT("LowStart"), LowPriorityStart);

	FGuideCommentRow HighPriorityStart;
	HighPriorityStart.EventID = TEXT("Start");
	HighPriorityStart.NeedStage = TEXT("None");
	HighPriorityStart.NextStage = TEXT("Ready");
	HighPriorityStart.Priority = 10;
	TestTable->AddRow(TEXT("HighStart"), HighPriorityStart);

	FGuideCommentRow ReadyEvent;
	ReadyEvent.EventID = TEXT("OpenDoor");
	ReadyEvent.NeedStage = TEXT("Ready");
	ReadyEvent.NextStage = TEXT("Done");
	TestTable->AddRow(TEXT("DoorReady"), ReadyEvent);

	UGuideCommentSystemComponent* Component = NewObject<UGuideCommentSystemComponent>();
	Component->GuideCommentTable = TestTable;

	Component->InitGuideCommentSystem();
	TestEqual(TEXT("Init chooses the highest priority Start row"), Component->CurrentGuideStage, FName(TEXT("Ready")));
	TestTrue(TEXT("Chosen one-shot row is tracked by row name"), Component->ShownCommentIDs.Contains(TEXT("HighStart")));
	TestFalse(TEXT("Skipped one-shot row is not tracked"), Component->ShownCommentIDs.Contains(TEXT("LowStart")));

	Component->CurrentGuideStage = TEXT("None");
	Component->HandleGuideEvent(TEXT("Start"));
	TestEqual(TEXT("One-shot selected row is skipped on repeat, allowing the next match"), Component->CurrentGuideStage, FName(TEXT("Low")));

	Component->HandleGuideEvent(TEXT("OpenDoor"));
	TestEqual(TEXT("Mismatched stage does not advance"), Component->CurrentGuideStage, FName(TEXT("Low")));

	Component->CurrentGuideStage = TEXT("Ready");
	Component->HandleGuideEvent(TEXT("OpenDoor"));
	TestEqual(TEXT("Matching event and stage advances to next stage"), Component->CurrentGuideStage, FName(TEXT("Done")));

	return true;
}

#endif
