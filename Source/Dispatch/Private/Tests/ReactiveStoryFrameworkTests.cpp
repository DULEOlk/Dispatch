#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FReactiveStoryStateTest,
	"Dispatch.Story.ReactiveFramework.State",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReactiveStoryStateTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	TestNotNull(TEXT("Story state can be created"), State);
	if (!State)
	{
		return false;
	}

	State->SetValue(TEXT("Faction.RoyalTrust"), 2);
	State->AddValue(TEXT("Faction.RoyalTrust"), 3);
	TestEqual(TEXT("Integer values persist and accumulate"), State->GetValue(TEXT("Faction.RoyalTrust")), 5);

	State->SetNamedResult(TEXT("Quest.Messenger.Result"), TEXT("Failed"));
	TestEqual(TEXT("Named results persist"), State->GetNamedResult(TEXT("Quest.Messenger.Result")), FName(TEXT("Failed")));

	State->MarkConsumed(TEXT("Story.Day01.OpeningSound"));
	TestTrue(TEXT("Consumed IDs persist"), State->IsConsumed(TEXT("Story.Day01.OpeningSound")));

	FStoryEvaluationContext Context;
	Context.CurrentDay = 1;
	Context.WorldState = State;

	UStoryDayCondition* DayOne = NewObject<UStoryDayCondition>();
	DayOne->ExpectedDay = 1;
	TestTrue(TEXT("A day condition matches its configured day"), DayOne->Matches(Context));

	return true;
}

#endif
