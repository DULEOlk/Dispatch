#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Story/StoryDirector.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "Story/Flow/StoryFlowBlueprintLibrary.h"
#include "Quest/LetterDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Commission/CommissionDefinition.h"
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
	TestNotNull(TEXT("Wait task is available"), FStoryStateTreeWaitTask::StaticStruct());
	const FFloatProperty* WaitDurationProperty =
		FindFProperty<FFloatProperty>(FStoryStateTreeWaitTaskInstanceData::StaticStruct(), TEXT("Duration"));
	TestNotNull(TEXT("Wait task exposes a per-use duration"), WaitDurationProperty);
	if (WaitDurationProperty)
	{
		TestEqual(TEXT("Wait task duration can start at zero"),
			FCString::Atof(*WaitDurationProperty->GetMetaData(TEXT("ClampMin"))), 0.0f);
	}
	TestNotNull(TEXT("Play-sound task is available"), FStoryStateTreePlaySoundTask::StaticStruct());
	TestNotNull(TEXT("Actor-visibility task is available"), FStoryStateTreeSetActorEnabledTask::StaticStruct());
	TestNotNull(TEXT("Deliver-letter task is available"), FStoryStateTreeDeliverLetterTask::StaticStruct());
	TestNull(TEXT("Deliver-letter task has one definition input"),
		FindFProperty<FNameProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("LetterID")));
	const FObjectPropertyBase* LetterProperty = FindFProperty<FObjectPropertyBase>(
		FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("Letter"));
	TestNotNull(TEXT("Deliver-letter task exposes a direct letter asset"), LetterProperty);
	if (LetterProperty)
	{
		TestEqual(TEXT("Deliver-letter task accepts letter definitions"),
			LetterProperty->PropertyClass.Get(), ULetterDefinition::StaticClass());
	}
	TestNotNull(TEXT("Set-notice-quest task is available"), FStoryStateTreeSetNoticeQuestTask::StaticStruct());
	TestNotNull(TEXT("Set-notice-quest task exposes slot index"),
		FindFProperty<FIntProperty>(FStoryStateTreeSetNoticeQuestTaskInstanceData::StaticStruct(), TEXT("SlotIndex")));
	TestNull(TEXT("Set-notice-quest task no longer mixes a QuestID with the asset"),
		FindFProperty<FNameProperty>(FStoryStateTreeSetNoticeQuestTaskInstanceData::StaticStruct(), TEXT("QuestID")));
	const FObjectPropertyBase* CommissionProperty = FindFProperty<FObjectPropertyBase>(
		FStoryStateTreeSetNoticeQuestTaskInstanceData::StaticStruct(), TEXT("Commission"));
	TestNotNull(TEXT("Set-notice-quest task exposes a direct commission asset"), CommissionProperty);
	if (CommissionProperty)
	{
		TestEqual(TEXT("Set-notice-quest accepts commission definitions"),
			CommissionProperty->PropertyClass.Get(), UCommissionDefinition::StaticClass());
	}
	TestNotNull(TEXT("Set-notice-quest task exposes State"),
		FindFProperty<FEnumProperty>(FStoryStateTreeSetNoticeQuestTaskInstanceData::StaticStruct(), TEXT("State")));
	TestNull(TEXT("Set-notice-quest task no longer exposes a raw FNoticeQuest"),
		FindFProperty<FStructProperty>(FStoryStateTreeSetNoticeQuestTaskInstanceData::StaticStruct(), TEXT("Quest")));

	const FObjectPropertyBase* DialogueProperty = FindFProperty<FObjectPropertyBase>(
		FStoryStateTreeStartDialogueTaskInstanceData::StaticStruct(), TEXT("Dialogue"));
	TestNotNull(TEXT("Start-dialogue task exposes a direct dialogue asset"), DialogueProperty);
	if (DialogueProperty)
	{
		TestEqual(TEXT("Start-dialogue accepts dialogue definitions"),
			DialogueProperty->PropertyClass.Get(), UDialogueDefinition::StaticClass());
	}
	TestNull(TEXT("Start-dialogue task no longer mixes DialogueTreeID with the asset"),
		FindFProperty<FNameProperty>(FStoryStateTreeStartDialogueTaskInstanceData::StaticStruct(), TEXT("DialogueTreeID")));

	const FStoryStateTreeDayCondition DayNode;
	const FStoryStateTreeTagCondition TagNode;
	const FStoryStateTreeValueCondition ValueNode;
	const FStoryStateTreeNamedResultCondition NamedResultNode;
	TestNotNull(TEXT("Current-day condition exposes StateTree instance data"), DayNode.GetInstanceDataType());
	TestNotNull(TEXT("World-tag condition exposes StateTree instance data"), TagNode.GetInstanceDataType());
	TestNotNull(TEXT("World-value condition exposes StateTree instance data"), ValueNode.GetInstanceDataType());
	TestNotNull(TEXT("Named-result condition exposes StateTree instance data"), NamedResultNode.GetInstanceDataType());

	const FProperty* SoundTargetProperty = FStoryStateTreePlaySoundTaskInstanceData::StaticStruct()->FindPropertyByName(TEXT("TargetActor"));
	TestNotNull(TEXT("Play-sound task exposes a target actor"), SoundTargetProperty);
	if (SoundTargetProperty)
	{
		TestTrue(TEXT("Play-sound target actor is optional for 2D and fixed-location sounds"), SoundTargetProperty->HasMetaData(TEXT("Optional")));
	}

	FStoryStateTreeDayCondition DayCondition;
	FStoryStateTreeDayConditionInstanceData DayConditionData;
	DayConditionData.ExpectedDay = 3;
	DayConditionData.Comparison = EStoryNumberComparison::Equal;
	TestTrue(TEXT("Day condition accepts the configured day"), DayCondition.Evaluate(3, DayConditionData));
	TestFalse(TEXT("Day condition rejects another day"), DayCondition.Evaluate(2, DayConditionData));
	DayConditionData.ExpectedDay = 0;
	TestTrue(TEXT("Day zero can route the normal opening"), DayCondition.Evaluate(0, DayConditionData));
	const FIntProperty* ExpectedDayProperty =
		FindFProperty<FIntProperty>(FStoryStateTreeDayConditionInstanceData::StaticStruct(), TEXT("ExpectedDay"));
	TestNotNull(TEXT("Current-day condition exposes ExpectedDay"), ExpectedDayProperty);
	if (ExpectedDayProperty)
	{
		TestEqual(TEXT("Current-day condition allows zero for the opening route"),
			FCString::Atoi(*ExpectedDayProperty->GetMetaData(TEXT("ClampMin"))), 0);
	}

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
