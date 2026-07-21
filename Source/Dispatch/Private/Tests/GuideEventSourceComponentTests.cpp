#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/GuideCommentSystemComponent.h"
#include "Component/GuideEventSourceComponent.h"
#include "Controller/DispatchPlayerController.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Story/StoryDirector.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerHUDWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideEventSourceComponentApiTest,
	"Dispatch.GuideEventSource.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideEventSourceComponentApiTest::RunTest(const FString& Parameters)
{
	const UClass* SourceClass = UGuideEventSourceComponent::StaticClass();
	TestNotNull(TEXT("Trigger tag exists"),
		FindFProperty<FStructProperty>(SourceClass, TEXT("Trigger")));
	TestNotNull(TEXT("Source ID exists"),
		FindFProperty<FNameProperty>(SourceClass, TEXT("SourceID")));
	TestNotNull(TEXT("Legacy EventID remains readable"),
		FindFProperty<FNameProperty>(SourceClass, TEXT("EventID")));
	TestNotNull(TEXT("TriggerGuideEvent exists"),
		SourceClass->FindFunctionByName(TEXT("TriggerGuideEvent")));

	const ADispatchPlayerController* Defaults = GetDefault<ADispatchPlayerController>();
	TestNotNull(TEXT("Controller owns native guide comment system"),
		Defaults->GuideCommentSystemComponent.Get());
	TestNotNull(TEXT("Controller exposes HUD class"),
		FindFProperty<FClassProperty>(
			ADispatchPlayerController::StaticClass(), TEXT("PlayerHUDWidgetClass")));

	const UClass* HUDClass = UPlayerHUDWidget::StaticClass();
	TestNull(TEXT("Native HUD does not collide with the existing Blueprint widget variable"),
		FindFProperty<FObjectPropertyBase>(HUDClass, TEXT("CommentBoxWidget")));
	TestNotNull(TEXT("HUD stores the resolved C++ comment presenter"),
		FindFProperty<FObjectPropertyBase>(HUDClass, TEXT("GuideCommentPresenter")));
	TestNotNull(TEXT("HUD exposes the designer widget lookup name"),
		FindFProperty<FNameProperty>(HUDClass, TEXT("GuideCommentWidgetName")));
	for (const FName Name : {TEXT("PresentGuideComment"), TEXT("DismissGuideComment")})
	{
		TestNotNull(*FString::Printf(TEXT("%s exists"), *Name.ToString()),
			HUDClass->FindFunctionByName(Name));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideEventSourceSignalRoutingTest,
	"Dispatch.GuideEventSource.StorySignalRouting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideEventSourceSignalRoutingTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!TestWorld)
	{
		return false;
	}

	AStoryDirector* Director = TestWorld->SpawnActor<AStoryDirector>();
	ADispatchPlayerController* Controller = TestWorld->SpawnActor<ADispatchPlayerController>();
	AActor* SourceActor = TestWorld->SpawnActor<AActor>();
	if (!Director || !Controller || !SourceActor)
	{
		return false;
	}

	UGuideEventSourceComponent* EventSource =
		NewObject<UGuideEventSourceComponent>(SourceActor);
	SourceActor->AddInstanceComponent(EventSource);
	EventSource->RegisterComponent();
	EventSource->Trigger =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.Comment"), false);
	EventSource->SourceID = TEXT("House");
	EventSource->TriggerGuideEvent(Controller);

	TestTrue(TEXT("Successful source records its one-shot trigger"), EventSource->bHasTriggered);
	TestEqual(TEXT("World source uses the story signal bus"),
		Director->LastSubmittedSignal.Trigger, EventSource->Trigger);
	TestEqual(TEXT("World source preserves stable source ID"),
		Director->LastSubmittedSignal.SourceID, FName(TEXT("House")));

	EventSource->SourceID = TEXT("Changed");
	EventSource->TriggerGuideEvent(Controller);
	TestEqual(TEXT("One-shot source does not submit twice"),
		Director->LastSubmittedSignal.SourceID, FName(TEXT("House")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideEventSourceRequiresDirectorTest,
	"Dispatch.GuideEventSource.RequiresStoryDirector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideEventSourceRequiresDirectorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!TestWorld)
	{
		return false;
	}
	AActor* SourceActor = TestWorld->SpawnActor<AActor>();
	UGuideEventSourceComponent* EventSource =
		NewObject<UGuideEventSourceComponent>(SourceActor);
	SourceActor->AddInstanceComponent(EventSource);
	EventSource->Trigger =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.Comment"), false);
	EventSource->SourceID = TEXT("House");
	EventSource->TriggerGuideEvent(nullptr);
	TestFalse(TEXT("Failed submission does not consume a one-shot source"), EventSource->bHasTriggered);
	return true;
}

#endif
