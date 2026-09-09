#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/InferenceDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::StoryWritingInferenceSourceTests
{
UDayDefinition* MakeDay(const int32 DayNumber)
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = DayNumber;
	for (const FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		FDailyWritingSection Section;
		Section.SectionID = SectionID;
		FDailyWritingOption Option;
		Option.OptionID = FName(*(SectionID.ToString() + TEXT(".Default")));
		Option.bDefaultOption = true;
		Option.HiddenStance = EWritingStance::Truthful;
		Section.Options.Add(Option);
		Day->DailyWriting.Sections.Add(Section);
	}
	return Day;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryWritingCommittedSourceTest,
	"Dispatch.Story.Sources.WritingCommitted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWritingCommittedSourceTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWritingInferenceSourceTests;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay(3);
	UDayDefinition* NextDay = MakeDay(4);
	int32 Notifications = 0;
	Writing->OnSubmittedNative.AddLambda([&](UDayDefinition* Source, const FSubmittedDailyRecord& Record)
	{
		++Notifications;
		TestEqual(TEXT("Notification identifies the submitted formal day"), Source, Day);
		TestEqual(TEXT("Notification retains the committed day number"), Record.Day, 3);
		TestEqual(TEXT("All selected options are carried in the notification"), Record.SelectedOptionIDs.Num(), 3);
		TestEqual(TEXT("Notification carries the applied contribution"), Record.Contributions.Truthful, 3);
		FSubmittedDailyRecord Stored;
		TestTrue(TEXT("Record is committed before observers run"), Writing->FindSubmittedRecord(3, Stored));
		TestEqual(TEXT("Stored selection matches the submission"), Stored.SelectedOptionIDs.FindRef(TEXT("Event")),
			FName(TEXT("Event.Default")));
		TestEqual(TEXT("World-state effects precede committed notification"), WorldState->GetValue(TEXT("Journal.Truthful")), 3);
		FSubmittedDailyRecord Duplicate;
		TestFalse(TEXT("Reentrant duplicate submission is rejected"), Writing->SubmitCurrentDay(Duplicate));
		TestTrue(TEXT("Observer can activate another day"), Writing->BeginDay(NextDay));
		TestEqual(TEXT("Reentrant activation does not replace notification source"), Source, Day);
		TestEqual(TEXT("Reentrant activation does not replace notification record"), Record.Day, 3);
	});

	FSubmittedDailyRecord Record;
	TestFalse(TEXT("No active day produces no submission"), Writing->SubmitCurrentDay(Record));
	TestTrue(TEXT("Formal day begins"), Writing->BeginDay(Day));
	TestFalse(TEXT("Incomplete draft does not submit"), Writing->SubmitCurrentDay(Record));
	for (const FDailyWritingSection& Section : Day->DailyWriting.Sections)
	{
		TestTrue(TEXT("Default selection succeeds"), Writing->SelectOption(Section.SectionID, Section.Options[0].OptionID));
	}
	TestFalse(TEXT("Missing world-state dependency does not submit"), Writing->SubmitCurrentDay(Record));
	TestEqual(TEXT("Failed operations do not notify"), Notifications, 0);
	Writing->SetDependenciesForTesting(nullptr, nullptr, WorldState);
	TestTrue(TEXT("Complete draft commits"), Writing->SubmitCurrentDay(Record));
	TestEqual(TEXT("Successful operation emits once despite reentrant duplicate"), Notifications, 1);
	TestEqual(TEXT("Caller receives original record after reentrant activation"), Record.Day, 3);
	TestEqual(TEXT("Startup snapshot contains exactly the committed record"), Writing->GetSubmittedRecords().Num(), 1);
	Writing->OnSubmittedNative.Clear();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryInferenceUnlockedSourceTest,
	"Dispatch.Story.Sources.InferenceUnlocked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryInferenceUnlockedSourceTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	UClueDefinition* A = NewObject<UClueDefinition>();
	UClueDefinition* B = NewObject<UClueDefinition>();
	A->ClueID = TEXT("Clue.A");
	B->ClueID = TEXT("Clue.B");
	UInferenceDefinition* Inference = NewObject<UInferenceDefinition>();
	Inference->InferenceID = TEXT("Inference.AB");
	Inference->RequiredClues = {A, B};
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Clues = {A, B};
	Catalog->Inferences = {Inference};
	Clues->SetContentCatalog(Catalog);
	int32 Notifications = 0;
	Clues->OnInferenceUnlockedNative.AddLambda([&](UInferenceDefinition* Source, const FUnlockedInferenceRecord& Record)
	{
		++Notifications;
		TestEqual(TEXT("Notification identifies resolved formal inference"), Source, Inference);
		TestEqual(TEXT("Notification carries inference ID"), Record.InferenceID, FName(TEXT("Inference.AB")));
		TestEqual(TEXT("Notification retains unlock day"), Record.UnlockedDay, 3);
		TestTrue(TEXT("Unlock is committed before observers run"), Clues->HasInference(TEXT("Inference.AB")));
		TestEqual(TEXT("Produced fact retains formal source"), Record.ProducedFact.Key.SourceAsset.Get(), static_cast<UObject*>(Inference));
		TestEqual(TEXT("Produced fact retains day"), Record.ProducedFact.DayNumber, 3);
		UInferenceDefinition* Repeated = nullptr;
		TestTrue(TEXT("Reentrant repeat remains idempotent success"),
			Clues->TryUnlockInferenceFromPair(B->ClueID, A->ClueID, 9, Repeated));
		TestEqual(TEXT("Repeat still resolves formal definition"), Repeated, Inference);
		Clues->SetContentCatalog(nullptr);
		TestEqual(TEXT("Catalog changes cannot replace source snapshot"), Source, Inference);
		TestEqual(TEXT("Repeat cannot overwrite original record"), Record.UnlockedDay, 3);
	});

	UInferenceDefinition* Result = nullptr;
	TestFalse(TEXT("Uncollected clues cannot unlock"), Clues->TryUnlockInferenceFromPair(A->ClueID, B->ClueID, 3, Result));
	TestTrue(TEXT("First formal clue collected"), Clues->CollectClue(A->ClueID));
	TestFalse(TEXT("Missing second clue cannot unlock"), Clues->TryUnlockInferenceFromPair(A->ClueID, B->ClueID, 3, Result));
	TestTrue(TEXT("Second formal clue collected"), Clues->CollectClue(B->ClueID));
	TestFalse(TEXT("Equal clue pair cannot unlock"), Clues->TryUnlockInferenceFromPair(A->ClueID, A->ClueID, 3, Result));
	TestEqual(TEXT("Rejected pairs never notify"), Notifications, 0);
	TestTrue(TEXT("Collected formal pair unlocks"), Clues->TryUnlockInferenceFromPair(A->ClueID, B->ClueID, 3, Result));
	TestEqual(TEXT("Notification occurs only for new unlock"), Notifications, 1);
	TestEqual(TEXT("Caller receives resolved inference despite observer catalog change"), Result, Inference);
	const TArray<FUnlockedInferenceRecord> Snapshot = Clues->GetUnlockedInferenceRecords();
	TestEqual(TEXT("Startup snapshot contains exactly one unlock"), Snapshot.Num(), 1);
	if (Snapshot.Num() == 1)
	{
		TestEqual(TEXT("Repeat preserves first unlock day in snapshot"), Snapshot[0].UnlockedDay, 3);
	}
	Clues->OnInferenceUnlockedNative.Clear();
	return true;
}

#endif
