#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Quest/LetterDefinition.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDeliverLetterResponsibilityTest,
	"Dispatch.Story.DeliverLetter.Responsibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDeliverLetterResponsibilityTest::RunTest(const FString& Parameters)
{
	TestNull(TEXT("Deliver letter does not own wait-until-opened state"),
		FindFProperty<FBoolProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("bWaitUntilOpened")));
	TestNull(TEXT("Deliver letter does not own a compass target"),
		FindFProperty<FNameProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("TargetID")));
	TestFalse(TEXT("Deliver letter completes immediately without ticking"),
		FStoryStateTreeDeliverLetterTask().bShouldCallTick);
	const FObjectPropertyBase* LetterProperty = FindFProperty<FObjectPropertyBase>(
		FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("Letter"));
	TestNotNull(TEXT("Deliver letter accepts a definition asset"), LetterProperty);
	if (LetterProperty)
	{
		TestEqual(TEXT("Deliver letter uses ULetterDefinition assets"),
			LetterProperty->PropertyClass.Get(), ULetterDefinition::StaticClass());
	}
	TestNull(TEXT("Deliver letter exposes no competing row ID input"),
		FindFProperty<FNameProperty>(
			FStoryStateTreeDeliverLetterTaskInstanceData::StaticStruct(), TEXT("LetterID")));
	return true;
}

#endif
