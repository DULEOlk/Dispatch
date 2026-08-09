#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "NativeGameplayTags.h"
#include "Story/Flow/StoryObjectiveDefinition.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "Story/StoryDirector.h"
#include "UObject/UnrealType.h"

namespace
{
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_StoryObjectiveTest, "Story.Test.Objective");

UStoryObjectiveDefinition* MakeValidObjective()
{
	UStoryObjectiveDefinition* Objective = NewObject<UStoryObjectiveDefinition>();
	Objective->ObjectiveID = TEXT("Objective.Day01.ReadLetter");
	Objective->ObjectiveText = FText::FromString(TEXT("Read the letter"));
	Objective->CompletionTrigger = TAG_StoryObjectiveTest;
	return Objective;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryObjectiveDefinitionTest,
	"Dispatch.Story.Objective.Definition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryObjectiveDefinitionTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Objective definitions are primary data assets"),
		UStoryObjectiveDefinition::StaticClass()->IsChildOf(UPrimaryDataAsset::StaticClass()));
	TestNotNull(TEXT("Objective definitions expose ObjectiveID"),
		FindFProperty<FNameProperty>(UStoryObjectiveDefinition::StaticClass(), TEXT("ObjectiveID")));
	const FTextProperty* ObjectiveTextProperty = FindFProperty<FTextProperty>(
		UStoryObjectiveDefinition::StaticClass(), TEXT("ObjectiveText"));
	TestNotNull(TEXT("Objective definitions expose ObjectiveText"), ObjectiveTextProperty);
	if (ObjectiveTextProperty)
	{
		TestTrue(TEXT("Objective text supports multiline editing"),
			ObjectiveTextProperty->HasMetaData(TEXT("MultiLine")));
	}
	TestNotNull(TEXT("Objective definitions expose TargetID"),
		FindFProperty<FNameProperty>(UStoryObjectiveDefinition::StaticClass(), TEXT("TargetID")));
	TestNotNull(TEXT("Objective definitions expose CompletionTrigger"),
		FindFProperty<FStructProperty>(UStoryObjectiveDefinition::StaticClass(), TEXT("CompletionTrigger")));

	UStoryObjectiveDefinition* Objective = NewObject<UStoryObjectiveDefinition>();
	TestFalse(TEXT("An empty objective definition is invalid"), Objective->IsDefinitionValid());

	Objective = MakeValidObjective();
	TestTrue(TEXT("Text-only objective configuration is valid"), Objective->IsDefinitionValid());
	Objective->bShowMarker = true;
	TestFalse(TEXT("Marker guidance requires a target ID"), Objective->IsDefinitionValid());
	Objective->TargetID = TEXT("Location.Mailbox.Main");
	TestTrue(TEXT("Marker guidance with a target ID is valid"), Objective->IsDefinitionValid());

	FStorySignal Signal;
	Signal.Trigger = TAG_StoryObjectiveTest;
	Signal.SourceID = TEXT("Mailbox");
	Signal.ContextName = TEXT("Letter_Day01_Intro");
	Signal.ContextValue = 7;
	TestTrue(TEXT("Empty optional filters accept a matching trigger"), Objective->MatchesSignal(Signal));

	Objective->CompletionSourceID = TEXT("OtherSource");
	TestFalse(TEXT("Configured source must match"), Objective->MatchesSignal(Signal));
	Objective->CompletionSourceID = TEXT("Mailbox");
	Objective->CompletionContextName = TEXT("OtherLetter");
	TestFalse(TEXT("Configured context name must match"), Objective->MatchesSignal(Signal));
	Objective->CompletionContextName = TEXT("Letter_Day01_Intro");
	Objective->ContextValue = 6;
	TestTrue(TEXT("Context value remains optional until enabled"), Objective->MatchesSignal(Signal));
	Objective->bMatchContextValue = true;
	TestFalse(TEXT("Enabled context value must match"), Objective->MatchesSignal(Signal));
	Objective->ContextValue = 7;
	TestTrue(TEXT("All configured completion filters match"), Objective->MatchesSignal(Signal));

	Signal.Trigger = FGameplayTag();
	TestFalse(TEXT("A different trigger never matches"), Objective->MatchesSignal(Signal));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryObjectiveDirectorOwnershipTest,
	"Dispatch.Story.Objective.Director",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryObjectiveDirectorOwnershipTest::RunTest(const FString& Parameters)
{
	AStoryDirector* Director = NewObject<AStoryDirector>();
	UStoryObjectiveDefinition* Objective = MakeValidObjective();
	Objective->bShowMarker = true;
	Objective->TargetID = TEXT("Location.Mailbox.Main");

	TestTrue(TEXT("A valid objective begins"), Director->BeginObjective(Objective));
	TestEqual(TEXT("Director stores the active objective ID"),
		Director->GetCurrentObjectiveID(), Objective->ObjectiveID);
	TestEqual(TEXT("Director presents the objective text"),
		Director->GetCurrentObjective().ToString(), Objective->ObjectiveText.ToString());
	TestEqual(TEXT("Director presents the objective marker"),
		Director->GetObjectiveMarkerTarget(), Objective->TargetID);

	Director->EndObjective(TEXT("Objective.Other"));
	TestEqual(TEXT("A stale owner cannot clear the active objective"),
		Director->GetCurrentObjectiveID(), Objective->ObjectiveID);

	Director->EndObjective(Objective->ObjectiveID);
	TestTrue(TEXT("The owning objective ID is cleared"), Director->GetCurrentObjectiveID().IsNone());
	TestTrue(TEXT("The owning objective text is cleared"), Director->GetCurrentObjective().IsEmpty());
	TestTrue(TEXT("The owning objective marker is cleared"), Director->GetObjectiveMarkerTarget().IsNone());

	Director->SetObjectiveMarkerTarget(TEXT("Location.Old"));
	Objective->bShowMarker = false;
	Objective->TargetID = NAME_None;
	TestTrue(TEXT("A marker-free objective begins"), Director->BeginObjective(Objective));
	TestTrue(TEXT("A marker-free objective clears an older marker"),
		Director->GetObjectiveMarkerTarget().IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryObjectiveStateTreeApiTest,
	"Dispatch.Story.Objective.StateTreeApi",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryObjectiveStateTreeApiTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Run-objective task editor name"),
		FStoryStateTreeRunObjectiveTask::StaticStruct()->GetMetaData(TEXT("DisplayName")),
		FString(TEXT("Story: Run Objective")));
	const FObjectPropertyBase* ObjectiveProperty = FindFProperty<FObjectPropertyBase>(
		FStoryStateTreeRunObjectiveTaskInstanceData::StaticStruct(), TEXT("Objective"));
	TestNotNull(TEXT("Run-objective task exposes an Objective asset"), ObjectiveProperty);
	if (ObjectiveProperty)
	{
		TestEqual(TEXT("Run-objective task accepts objective definitions"),
			ObjectiveProperty->PropertyClass.Get(), UStoryObjectiveDefinition::StaticClass());
	}
	const FStoryStateTreeRunObjectiveTask Task;
	TestTrue(TEXT("Run-objective task ticks while waiting for completion"), Task.bShouldCallTick);
	TestNotNull(TEXT("Run-objective task exposes StateTree instance data"), Task.GetInstanceDataType());
	return true;
}

#endif
