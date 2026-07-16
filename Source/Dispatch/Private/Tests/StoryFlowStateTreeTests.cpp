#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Story/StoryDirector.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "Story/Flow/StoryFlowBlueprintLibrary.h"
#include "Story/PrisonArrival/PrisonArrivalSequenceActor.h"
#include "Components/StateTreeComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFlowStateTreeApiTest,
	"Dispatch.Story.Flow.StateTree.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFlowStateTreeApiTest::RunTest(const FString& Parameters)
{
	const UClass* DirectorClass = AStoryDirector::StaticClass();
	TestNotNull(TEXT("Director owns a StateTree component"), FindFProperty<FObjectPropertyBase>(DirectorClass, TEXT("StoryStateTreeComponent")));
	TestNotNull(TEXT("Director exposes a root story tree"), FindFProperty<FObjectPropertyBase>(DirectorClass, TEXT("RootStoryTree")));
	TestNotNull(TEXT("Director exposes StartStoryFlow"), DirectorClass->FindFunctionByName(TEXT("StartStoryFlow")));
	TestNotNull(TEXT("Director exposes StopStoryFlow"), DirectorClass->FindFunctionByName(TEXT("StopStoryFlow")));
	TestNotNull(TEXT("Director exposes StartStoryDay"), DirectorClass->FindFunctionByName(TEXT("StartStoryDay")));
	TestNotNull(TEXT("Blueprint library exposes the unified signal entry point"), UStoryFlowBlueprintLibrary::StaticClass()->FindFunctionByName(TEXT("SubmitStorySignal")));

	TestNotNull(TEXT("Set-tag task is available"), FStoryStateTreeSetTagTask::StaticStruct());
	TestNotNull(TEXT("Set-value task is available"), FStoryStateTreeSetValueTask::StaticStruct());
	TestNotNull(TEXT("Send-signal task is available"), FStoryStateTreeSendSignalTask::StaticStruct());
	TestNotNull(TEXT("Start-day task is available"), FStoryStateTreeStartDayTask::StaticStruct());
	TestNotNull(TEXT("Play-sound task is available"), FStoryStateTreePlaySoundTask::StaticStruct());
	TestNotNull(TEXT("Actor-visibility task is available"), FStoryStateTreeSetActorEnabledTask::StaticStruct());

	const FProperty* SoundTargetProperty = FStoryStateTreePlaySoundTaskInstanceData::StaticStruct()->FindPropertyByName(TEXT("TargetActor"));
	TestNotNull(TEXT("Play-sound task exposes a target actor"), SoundTargetProperty);
	if (SoundTargetProperty)
	{
		TestTrue(TEXT("Play-sound target actor is optional for 2D and fixed-location sounds"), SoundTargetProperty->HasMetaData(TEXT("Optional")));
	}

	FStoryStateTreeDayCondition DayCondition;
	DayCondition.ExpectedDay = 3;
	DayCondition.Comparison = EStoryNumberComparison::Equal;
	TestTrue(TEXT("Day condition accepts the configured day"), DayCondition.Evaluate(3));
	TestFalse(TEXT("Day condition rejects another day"), DayCondition.Evaluate(2));

	const UClass* OpeningClass = APrisonArrivalSequenceActor::StaticClass();
	TestNotNull(TEXT("Opening reports a configurable completion signal"), OpeningClass->FindPropertyByName(TEXT("CompletionSignal")));
	const FStructProperty* MorningBlackoutSignalProperty = FindFProperty<FStructProperty>(OpeningClass, TEXT("MorningBlackoutSignal"));
	TestNotNull(TEXT("Opening reports a configurable morning-blackout signal"), MorningBlackoutSignalProperty);
	if (MorningBlackoutSignalProperty)
	{
		const APrisonArrivalSequenceActor* OpeningDefaults = GetDefault<APrisonArrivalSequenceActor>();
		const FGameplayTag* DefaultSignal = MorningBlackoutSignalProperty->ContainerPtrToValuePtr<FGameplayTag>(OpeningDefaults);
		TestEqual(TEXT("Morning-blackout signal defaults to the story trigger used by the root tree"),
			DefaultSignal ? DefaultSignal->ToString() : FString(), FString(TEXT("Story.Trigger.MorningBlackout")));
	}
	TestNull(TEXT("Opening no longer owns a hard-coded morning sound"), OpeningClass->FindPropertyByName(TEXT("MorningBlackoutSound")));
	return true;
}

#endif
