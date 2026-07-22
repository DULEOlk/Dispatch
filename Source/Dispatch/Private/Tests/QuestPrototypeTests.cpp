#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Quest/QuestSubsystem.h"

namespace QuestPrototypeTests
{
FQuestDefinition MakeQuest()
{
	FQuestDefinition Quest;
	Quest.QuestID = TEXT("Quest_Day01_Prototype");
	Quest.QuestTitle = FText::FromString(TEXT("旧驿道上的马"));

	FQuestWritingSection Scene;
	Scene.SectionID = TEXT("Scene");
	Scene.Heading = FText::FromString(TEXT("现场"));
	Scene.Options = {
		FText::FromString(TEXT("王室马匹被遗弃在旧驿道。")),
		FText::FromString(TEXT("马匹没有明显伤势。"))
	};

	FQuestWritingSection Finding;
	Finding.SectionID = TEXT("Finding");
	Finding.Heading = FText::FromString(TEXT("发现"));
	Finding.Options = {
		FText::FromString(TEXT("没有发现信使尸体。")),
		FText::FromString(TEXT("昨夜仍有信使留下签名。"))
	};

	Quest.WritingSections = {Scene, Finding};
	return Quest;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeLifecycleTest,
	"Dispatch.Quest.Prototype.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeLifecycleTest::RunTest(const FString& Parameters)
{
	UQuestSubsystem* System = NewObject<UQuestSubsystem>();
	const FQuestDefinition Quest = QuestPrototypeTests::MakeQuest();

	TestTrue(TEXT("Valid quest publishes"), System->PublishQuest(Quest));
	TestEqual(TEXT("Published quest is available"), System->GetActiveQuestState(), EQuestRuntimeState::Available);
	TestFalse(TEXT("Available quest cannot be sealed"), System->SealActiveReport());
	TestTrue(TEXT("Available quest can be accepted"), System->AcceptActiveQuest());
	TestTrue(TEXT("Accepted quest can be written"), System->CanWriteActiveQuest());
	TestTrue(TEXT("First section accepts a valid option"), System->SelectWritingOption(TEXT("Scene"), 1));
	TestFalse(TEXT("Out-of-range option is rejected"), System->SelectWritingOption(TEXT("Finding"), 3));
	TestFalse(TEXT("Incomplete report cannot be sealed"), System->SealActiveReport());
	TestTrue(TEXT("Second section accepts a valid option"), System->SelectWritingOption(TEXT("Finding"), 0));
	TestTrue(TEXT("Complete report can be sealed"), System->SealActiveReport());
	TestEqual(TEXT("Sealed quest reaches sealed state"), System->GetActiveQuestState(), EQuestRuntimeState::Sealed);
	TestEqual(TEXT("Selected option is retained"), System->GetSelectedOption(TEXT("Scene")), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestPrototypeValidationTest,
	"Dispatch.Quest.Prototype.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestPrototypeValidationTest::RunTest(const FString& Parameters)
{
	UQuestSubsystem* System = NewObject<UQuestSubsystem>();
	FQuestDefinition InvalidQuest = QuestPrototypeTests::MakeQuest();
	InvalidQuest.QuestID = NAME_None;

	TestFalse(TEXT("Quest without an ID is rejected"), System->PublishQuest(InvalidQuest));
	TestFalse(TEXT("Nothing can be accepted after rejected publication"), System->AcceptActiveQuest());

	return true;
}

#endif
