#include "Tests/StoryEventTestActor.h"

#include "Story/StoryDirector.h"

int32 AStoryEventTestActor::StartCallCount = 0;
TWeakObjectPtr<AStoryEventTestActor> AStoryEventTestActor::LastStartedEvent;
TWeakObjectPtr<AStoryEventRejectingTestActor> AStoryEventRejectingTestActor::LastCheckedEvent;

void AStoryEventTestActor::ResetTestState()
{
	StartCallCount = 0;
	LastStartedEvent.Reset();
}

void AStoryEventTestActor::StartStoryEvent_Implementation()
{
	++StartCallCount;
	LastStartedEvent = this;
}

void AStoryEventRejectingTestActor::ResetTestState()
{
	LastCheckedEvent.Reset();
}

bool AStoryEventRejectingTestActor::CanStartStoryEvent_Implementation() const
{
	LastCheckedEvent = const_cast<AStoryEventRejectingTestActor*>(this);
	return false;
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Editor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"

namespace Dispatch::StoryTests
{
static AStoryDirector* SpawnDirector(FAutomationTestBase& Test)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	Test.TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return nullptr;
	}

	AStoryDirector* Director = TestWorld->SpawnActor<AStoryDirector>();
	Test.TestNotNull(TEXT("Story director spawned"), Director);
	return Director;
}

static FStoryEventDefinition MakeDefinition(const FName EventID, UClass* EventClass, const bool bRunOnce = true)
{
	FStoryEventDefinition Definition;
	Definition.EventID = EventID;
	Definition.EventClass = EventClass;
	Definition.bRunOnce = bRunOnce;
	return Definition;
}

static void TestBlueprintReadOnlyProperty(FAutomationTestBase& Test, const UClass* OwnerClass, const FName PropertyName)
{
	const FProperty* Property = FindFProperty<FProperty>(OwnerClass, PropertyName);
	Test.TestNotNull(FString::Printf(TEXT("%s property exists"), *PropertyName.ToString()), Property);
	if (!Property)
	{
		return;
	}

	Test.TestTrue(FString::Printf(TEXT("%s is blueprint visible"), *PropertyName.ToString()), Property->HasAnyPropertyFlags(CPF_BlueprintVisible));
	Test.TestTrue(FString::Printf(TEXT("%s is blueprint read only"), *PropertyName.ToString()), Property->HasAnyPropertyFlags(CPF_BlueprintReadOnly));
}

static UFunction* TestBlueprintFunction(FAutomationTestBase& Test, const UClass* OwnerClass, const FName FunctionName)
{
	UFunction* Function = OwnerClass->FindFunctionByName(FunctionName);
	Test.TestNotNull(FString::Printf(TEXT("%s function exists"), *FunctionName.ToString()), Function);
	return Function;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryEventApiTest, "Dispatch.Story.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryEventApiTest::RunTest(const FString& Parameters)
{
	const UClass* DirectorClass = AStoryDirector::StaticClass();
	const UClass* EventClass = AStoryEventBase::StaticClass();

	TestTrue(TEXT("Story event base is abstract"), EventClass->HasAnyClassFlags(CLASS_Abstract));
	TestFalse(TEXT("Story director does not tick"), GetDefault<AStoryDirector>()->PrimaryActorTick.bCanEverTick);
	TestFalse(TEXT("Story event does not tick"), GetDefault<AStoryEventBase>()->PrimaryActorTick.bCanEverTick);
	TestFalse(TEXT("Story event collision is disabled"), GetDefault<AStoryEventBase>()->GetActorEnableCollision());

	const UScriptStruct* DefinitionStruct = FStoryEventDefinition::StaticStruct();
	TestNotNull(TEXT("Story event definition is reflected"), DefinitionStruct);
	TestNotNull(TEXT("EventID field exists"), FindFProperty<FNameProperty>(DefinitionStruct, TEXT("EventID")));
	TestNotNull(TEXT("EventClass field exists"), FindFProperty<FClassProperty>(DefinitionStruct, TEXT("EventClass")));
	TestNotNull(TEXT("bRunOnce field exists"), FindFProperty<FBoolProperty>(DefinitionStruct, TEXT("bRunOnce")));
	TestTrue(TEXT("bRunOnce defaults to true"), FStoryEventDefinition().bRunOnce);

	Dispatch::StoryTests::TestBlueprintReadOnlyProperty(*this, DirectorClass, TEXT("StoryEventDefinitions"));
	const FProperty* DefinitionsProperty = FindFProperty<FProperty>(DirectorClass, TEXT("StoryEventDefinitions"));
	if (DefinitionsProperty)
	{
		TestTrue(TEXT("StoryEventDefinitions is editable in Details"), DefinitionsProperty->HasAnyPropertyFlags(CPF_Edit));
	}
	Dispatch::StoryTests::TestBlueprintReadOnlyProperty(*this, DirectorClass, TEXT("CompletedStoryEventIDs"));
	Dispatch::StoryTests::TestBlueprintReadOnlyProperty(*this, EventClass, TEXT("StoryEventID"));
	Dispatch::StoryTests::TestBlueprintReadOnlyProperty(*this, EventClass, TEXT("StoryDirector"));

	for (const FName FunctionName : {TEXT("TryStartStoryEvent"), TEXT("MarkStoryEventCompleted"), TEXT("CompleteStoryEvent")})
	{
		const UClass* OwnerClass = FunctionName == TEXT("CompleteStoryEvent") ? EventClass : DirectorClass;
		if (UFunction* Function = Dispatch::StoryTests::TestBlueprintFunction(*this, OwnerClass, FunctionName))
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint callable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	for (const FName FunctionName : {TEXT("IsStoryEventCompleted"), TEXT("GetStoryEventID"), TEXT("GetStoryDirector")})
	{
		const UClass* OwnerClass = FunctionName == TEXT("IsStoryEventCompleted") ? DirectorClass : EventClass;
		if (UFunction* Function = Dispatch::StoryTests::TestBlueprintFunction(*this, OwnerClass, FunctionName))
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint pure"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintPure));
		}
	}

	for (const FName FunctionName : {TEXT("CanStartStoryEvent"), TEXT("StartStoryEvent")})
	{
		if (UFunction* Function = Dispatch::StoryTests::TestBlueprintFunction(*this, EventClass, FunctionName))
		{
			TestTrue(FString::Printf(TEXT("%s is a blueprint event"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintEvent));
			TestTrue(FString::Printf(TEXT("%s has a native implementation"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_Native));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryDirectorValidationTest, "Dispatch.Story.Director.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDirectorValidationTest::RunTest(const FString& Parameters)
{
	AStoryDirector* Director = Dispatch::StoryTests::SpawnDirector(*this);
	if (!Director)
	{
		return false;
	}

	AddExpectedError(TEXT("EventID is None"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("None EventID is rejected"), Director->TryStartStoryEvent(NAME_None));

	AddExpectedError(TEXT("no definition"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Unknown EventID is rejected"), Director->TryStartStoryEvent(TEXT("Unknown")));

	Director->StoryEventDefinitions.Add(Dispatch::StoryTests::MakeDefinition(TEXT("NoClass"), nullptr));
	AddExpectedError(TEXT("has no EventClass"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Definition without EventClass is rejected"), Director->TryStartStoryEvent(TEXT("NoClass")));

	Director->StoryEventDefinitions.Add(Dispatch::StoryTests::MakeDefinition(TEXT("AlreadyDone"), AStoryEventTestActor::StaticClass()));
	Director->MarkStoryEventCompleted(TEXT("AlreadyDone"));
	Director->MarkStoryEventCompleted(TEXT("AlreadyDone"));
	TestTrue(TEXT("Manually marked EventID is completed"), Director->IsStoryEventCompleted(TEXT("AlreadyDone")));
	TestEqual(TEXT("Completed EventIDs remain unique"), Director->CompletedStoryEventIDs.Num(), 1);
	TestFalse(TEXT("Completed one-shot event cannot restart"), Director->TryStartStoryEvent(TEXT("AlreadyDone")));

	AddExpectedError(TEXT("invalid completed event"), EAutomationExpectedErrorFlags::Contains, 1);
	Director->NotifyStoryEventCompleted(nullptr);
	TestEqual(TEXT("Invalid completion does not change state"), Director->CompletedStoryEventIDs.Num(), 1);

	Director->StoryEventDefinitions.Add(Dispatch::StoryTests::MakeDefinition(TEXT("DefaultHooks"), AStoryEventDefaultTestActor::StaticClass()));
	AddExpectedError(TEXT("has no StartStoryEvent implementation"), EAutomationExpectedErrorFlags::Contains, 1);
	TestTrue(TEXT("Default CanStartStoryEvent allows start"), Director->TryStartStoryEvent(TEXT("DefaultHooks")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryDirectorLifecycleTest, "Dispatch.Story.Director.Lifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDirectorLifecycleTest::RunTest(const FString& Parameters)
{
	AStoryDirector* Director = Dispatch::StoryTests::SpawnDirector(*this);
	if (!Director)
	{
		return false;
	}

	AStoryEventTestActor::ResetTestState();
	Director->StoryEventDefinitions.Add(Dispatch::StoryTests::MakeDefinition(TEXT("ReadLetter"), AStoryEventTestActor::StaticClass()));

	TestTrue(TEXT("Configured story event starts"), Director->TryStartStoryEvent(TEXT("ReadLetter")));
	TestEqual(TEXT("StartStoryEvent is called once"), AStoryEventTestActor::StartCallCount, 1);

	AStoryEventTestActor* RunningEvent = AStoryEventTestActor::LastStartedEvent.Get();
	TestNotNull(TEXT("Started event is available"), RunningEvent);
	if (!RunningEvent)
	{
		return false;
	}

	TestEqual(TEXT("Story event receives its EventID"), RunningEvent->GetStoryEventID(), FName(TEXT("ReadLetter")));
	TestEqual(TEXT("Story event receives its director"), RunningEvent->GetStoryDirector(), Director);
	TestEqual(TEXT("Story director owns the spawned event"), RunningEvent->GetOwner(), static_cast<AActor*>(Director));

	TestFalse(TEXT("The same EventID cannot run concurrently"), Director->TryStartStoryEvent(TEXT("ReadLetter")));
	TestEqual(TEXT("Duplicate start does not call StartStoryEvent again"), AStoryEventTestActor::StartCallCount, 1);

	RunningEvent->CompleteStoryEvent();
	TestFalse(TEXT("Completed event destroys itself"), AStoryEventTestActor::LastStartedEvent.IsValid());
	TestTrue(TEXT("One-shot event is recorded as completed"), Director->IsStoryEventCompleted(TEXT("ReadLetter")));
	TestEqual(TEXT("Completion is recorded once"), Director->CompletedStoryEventIDs.Num(), 1);
	TestFalse(TEXT("Completed one-shot event cannot start again"), Director->TryStartStoryEvent(TEXT("ReadLetter")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryDirectorReusableAndRejectedTest, "Dispatch.Story.Director.ReusableAndRejected", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDirectorReusableAndRejectedTest::RunTest(const FString& Parameters)
{
	AStoryDirector* Director = Dispatch::StoryTests::SpawnDirector(*this);
	if (!Director)
	{
		return false;
	}

	AStoryEventTestActor::ResetTestState();
	Director->StoryEventDefinitions.Add(Dispatch::StoryTests::MakeDefinition(TEXT("Repeatable"), AStoryEventTestActor::StaticClass(), false));
	TestTrue(TEXT("Repeatable event starts"), Director->TryStartStoryEvent(TEXT("Repeatable")));
	AStoryEventTestActor* FirstEvent = AStoryEventTestActor::LastStartedEvent.Get();
	TestNotNull(TEXT("First repeatable event exists"), FirstEvent);
	if (!FirstEvent)
	{
		return false;
	}

	FirstEvent->CompleteStoryEvent();
	TestFalse(TEXT("Repeatable event is not marked completed"), Director->IsStoryEventCompleted(TEXT("Repeatable")));
	TestTrue(TEXT("Repeatable event starts after completion"), Director->TryStartStoryEvent(TEXT("Repeatable")));
	TestEqual(TEXT("Repeatable event starts twice"), AStoryEventTestActor::StartCallCount, 2);

	AStoryEventTestActor* SecondEvent = AStoryEventTestActor::LastStartedEvent.Get();
	TestNotNull(TEXT("Second repeatable event exists"), SecondEvent);
	if (SecondEvent)
	{
		SecondEvent->Destroy();
	}
	TestTrue(TEXT("Expired weak running entry does not block restart"), Director->TryStartStoryEvent(TEXT("Repeatable")));
	TestEqual(TEXT("Repeatable event starts after direct destruction"), AStoryEventTestActor::StartCallCount, 3);

	AStoryEventRejectingTestActor::ResetTestState();
	Director->StoryEventDefinitions.Add(Dispatch::StoryTests::MakeDefinition(TEXT("Rejected"), AStoryEventRejectingTestActor::StaticClass()));
	TestFalse(TEXT("CanStartStoryEvent can reject an event"), Director->TryStartStoryEvent(TEXT("Rejected")));
	TestFalse(TEXT("Rejected event is destroyed"), AStoryEventRejectingTestActor::LastCheckedEvent.IsValid());

	FStoryEventDefinition* RejectedDefinition = Director->StoryEventDefinitions.FindByPredicate([](const FStoryEventDefinition& Definition)
	{
		return Definition.EventID == TEXT("Rejected");
	});
	TestNotNull(TEXT("Rejected definition remains configurable"), RejectedDefinition);
	if (RejectedDefinition)
	{
		RejectedDefinition->EventClass = AStoryEventTestActor::StaticClass();
		TestTrue(TEXT("Rejected EventID was not left in the running map"), Director->TryStartStoryEvent(TEXT("Rejected")));
	}

	return true;
}

#endif
