#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Commission/CommissionDefinition.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Widget/ClueRecordItemWidget.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::PlayerNotebookCluePageTests
{
UDataTable* MakeClueTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	for (const FName ClueID : {
		FName(TEXT("Clue.Day1.A")),
		FName(TEXT("Clue.Day1.B")),
		FName(TEXT("Clue.Day1.Unmatched")),
		FName(TEXT("Clue.Day2.A"))})
	{
		FClueDefinitionRow Row;
		Row.Title = FText::FromName(ClueID);
		Row.Description = FText::FromString(FString::Printf(TEXT("Description for %s"), *ClueID.ToString()));
		Table->AddRow(ClueID, Row);
	}
	return Table;
}

void AddWritingSection(UDayDefinition* Day, const FName SectionID)
{
	FDailyWritingSection Section;
	Section.SectionID = SectionID;
	Section.Heading = FText::FromName(SectionID);
	FDailyWritingOption Option;
	Option.OptionID = FName(*FString::Printf(TEXT("%s.Default"), *SectionID.ToString()));
	Option.Text = FText::FromString(TEXT("Default"));
	Option.bDefaultOption = true;
	Section.Options.Add(Option);
	Day->DailyWriting.Sections.Add(Section);
}

UDayDefinition* MakeDay(const int32 DayNumber, UCommissionDefinition* Commission = nullptr)
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = DayNumber;
	Day->DayTitle = FText::FromString(FString::Printf(TEXT("Day %d"), DayNumber));
	Day->NotebookLocation = FText::FromString(FString::Printf(TEXT("Location %d"), DayNumber));
	Day->NotebookMarginNote = FText::FromString(FString::Printf(TEXT("Margin %d"), DayNumber));
	if (Commission)
	{
		Day->NotebookCommissions.Add(Commission);
	}
	AddWritingSection(Day, TEXT("Event"));
	AddWritingSection(Day, TEXT("People"));
	AddWritingSection(Day, TEXT("Judgement"));
	return Day;
}

UCommissionDefinition* MakeCommission()
{
	UCommissionDefinition* Commission = NewObject<UCommissionDefinition>();
	Commission->CommissionID = TEXT("Commission.Notebook");
	FCommissionLeadDefinition Lead;
	Lead.LeadID = TEXT("Lead.Day1.AB");
	Lead.FirstClueID = TEXT("Clue.Day1.A");
	Lead.SecondClueID = TEXT("Clue.Day1.B");
	Lead.MarginNote = FText::FromString(TEXT("These facts are connected."));
	Lead.InvestigationText = FText::FromString(TEXT("Question the clerk."));
	Commission->Leads.Add(Lead);
	return Commission;
}

struct FFixture
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UCommissionDefinition* Commission = MakeCommission();
	UDayDefinition* Day1 = MakeDay(1, Commission);
	UDayDefinition* Day2 = MakeDay(2, Commission);
	UPlayerNotebookWidget* Notebook = NewObject<UPlayerNotebookWidget>();

	FFixture()
	{
		Clues->SetClueTableForTesting(MakeClueTable());
		Writing->SetDependenciesForTesting(Clues, nullptr, WorldState);
		Notebook->SetCluePageDependenciesForTesting(Clues, Writing);
		Notebook->NotebookDayDefinitions = {Day1, Day2};
		Clues->CollectClueWithContext(TEXT("Clue.Day1.A"), 1, TEXT("Source.A"), Commission->CommissionID);
		Clues->CollectClueWithContext(TEXT("Clue.Day1.B"), 1, TEXT("Source.B"), Commission->CommissionID);
		Clues->CollectClueWithContext(TEXT("Clue.Day1.Unmatched"), 1, TEXT("Source.C"), Commission->CommissionID);
		Clues->CollectClueWithContext(TEXT("Clue.Day2.A"), 2, TEXT("Source.D"), Commission->CommissionID);
	}

	void StartDay(UDayDefinition* Day) const
	{
		Writing->BeginDay(Day);
	}

	bool SubmitCurrentDay() const
	{
		for (const FDailyWritingSection& Section : Day1->DailyWriting.Sections)
		{
			Writing->SelectOption(Section.SectionID, Section.Options[0].OptionID);
		}
		FSubmittedDailyRecord Record;
		return Writing->SubmitCurrentDay(Record);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FClueRecordItemStateTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.RecordItemState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FClueRecordItemStateTest::RunTest(const FString& Parameters)
{
	FCollectedClueRecord Record;
	Record.ClueID = TEXT("Clue.Item");
	Record.AcquiredDay = 4;
	FClueDefinitionRow Definition;
	Definition.Title = FText::FromString(TEXT("Item title"));
	Definition.Description = FText::FromString(TEXT("Item description"));
	UClueRecordItemWidget* Item = NewObject<UClueRecordItemWidget>();

	Item->ConfigureClueRecord(Record, Definition, true);
	TestEqual(TEXT("Record item retains its clue ID"), Item->GetClueID(), FName(TEXT("Clue.Item")));
	TestTrue(TEXT("Interactive record item reports itself enabled"), Item->IsClueInteractive());
	TestFalse(TEXT("Configured record item begins unselected"), Item->IsClueSelected());
	Item->SetClueSelected(true);
	TestTrue(TEXT("Record item exposes selected state"), Item->IsClueSelected());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookClueDayFilteringTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.DayFiltering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookClueDayFilteringTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FFixture Fixture;
	Fixture.StartDay(Fixture.Day1);

	TestTrue(TEXT("Day one page can be built"), Fixture.Notebook->BuildCluePage(1));
	const TArray<FCollectedClueRecord>& Records = Fixture.Notebook->GetDisplayedClueRecords();
	TestEqual(TEXT("Only day one clues are displayed"), Records.Num(), 3);
	TestTrue(TEXT("Every displayed clue was acquired on day one"),
		Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
		{
			return Record.AcquiredDay != 1;
		}) == false);
	TestEqual(TEXT("Page resolves its direct day definition"),
		Fixture.Notebook->GetDisplayedClueDayDefinition(), Fixture.Day1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookClueInteractionLockTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.InteractionLock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookClueInteractionLockTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FFixture Fixture;
	Fixture.StartDay(Fixture.Day1);
	Fixture.Notebook->BuildCluePage(1);
	TestTrue(TEXT("The active unsubmitted day is interactive"), Fixture.Notebook->IsCluePageInteractive());
	TestTrue(TEXT("First click selects a clue"), Fixture.Notebook->SelectClue(TEXT("Clue.Day1.A")));
	TestEqual(TEXT("First clue remains selected while waiting for a pair"),
		Fixture.Notebook->GetFirstSelectedClueID(), FName(TEXT("Clue.Day1.A")));
	TestEqual(TEXT("Waiting feedback names the first clue and requests a second"),
		Fixture.Notebook->GetClueComparisonPairText().ToString(),
		FString(TEXT("【Clue.Day1.A】 × 请选择另一条记录")));
	TestTrue(TEXT("Waiting feedback has no comparison result yet"),
		Fixture.Notebook->GetClueComparisonResultText().IsEmpty());

	Fixture.StartDay(Fixture.Day2);
	Fixture.Notebook->BuildCluePage(1);
	TestFalse(TEXT("A historical page is read-only"), Fixture.Notebook->IsCluePageInteractive());
	TestFalse(TEXT("A historical clue cannot be selected"), Fixture.Notebook->SelectClue(TEXT("Clue.Day1.A")));

	Fixture.StartDay(Fixture.Day1);
	TestTrue(TEXT("Daily writing can be submitted for the lock test"), Fixture.SubmitCurrentDay());
	Fixture.Notebook->BuildCluePage(1);
	TestFalse(TEXT("A submitted current-day page is permanently read-only"), Fixture.Notebook->IsCluePageInteractive());
	TestFalse(TEXT("A submitted clue cannot be selected"), Fixture.Notebook->SelectClue(TEXT("Clue.Day1.A")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookCluePairValidationTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.PairValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookCluePairValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FFixture Fixture;
	Fixture.StartDay(Fixture.Day1);
	Fixture.Notebook->BuildCluePage(1);
	Fixture.Notebook->SelectClue(TEXT("Clue.Day1.A"));

	TestFalse(TEXT("A clue from another day cannot be the second selection"),
		Fixture.Notebook->SelectClue(TEXT("Clue.Day2.A")));
	TestEqual(TEXT("Rejected cross-day selection preserves the first clue"),
		Fixture.Notebook->GetFirstSelectedClueID(), FName(TEXT("Clue.Day1.A")));
	TestFalse(TEXT("Cross-day selection does not unlock a lead"),
		Fixture.Clues->HasLeadForCommission(Fixture.Commission->CommissionID, TEXT("Lead.Day1.AB")));

	TestTrue(TEXT("An unmatched clue is accepted as the second same-day selection"),
		Fixture.Notebook->SelectClue(TEXT("Clue.Day1.Unmatched")));
	TestEqual(TEXT("An unmatched same-day pair reports failure"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Failed);
	TestEqual(TEXT("Failure feedback names both compared clues"),
		Fixture.Notebook->GetClueComparisonPairText().ToString(),
		FString(TEXT("【Clue.Day1.A】 × 【Clue.Day1.Unmatched】")));
	TestEqual(TEXT("Failure uses the notebook's non-destructive result text"),
		Fixture.Notebook->GetClueComparisonResultText().ToString(),
		FString(TEXT("暂时看不出它们之间有什么联系")));
	TestFalse(TEXT("A failed pair creates no lead"),
		Fixture.Clues->HasLeadForCommission(Fixture.Commission->CommissionID, TEXT("Lead.Day1.AB")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookCluePairSuccessTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.PairSuccessAndIdempotence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookCluePairSuccessTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FFixture Fixture;
	Fixture.StartDay(Fixture.Day1);
	Fixture.Notebook->BuildCluePage(1);

	TestTrue(TEXT("First configured clue can be selected"), Fixture.Notebook->SelectClue(TEXT("Clue.Day1.A")));
	TestTrue(TEXT("Second configured clue performs comparison"), Fixture.Notebook->SelectClue(TEXT("Clue.Day1.B")));
	TestEqual(TEXT("Configured same-day pair succeeds"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Succeeded);
	TestEqual(TEXT("Success feedback names both compared clues"),
		Fixture.Notebook->GetClueComparisonPairText().ToString(),
		FString(TEXT("【Clue.Day1.A】 × 【Clue.Day1.B】")));
	TestEqual(TEXT("Success feedback exposes the configured relationship"),
		Fixture.Notebook->GetClueComparisonResultText().ToString(),
		FString(TEXT("These facts are connected.")));
	TestFalse(TEXT("Success begins on the short comparison feedback"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	Fixture.Notebook->ShowClueInferenceResult();
	TestTrue(TEXT("Success can advance to the inference panel"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	TestTrue(TEXT("Successful pair unlocks its commission-scoped lead"),
		Fixture.Clues->HasLeadForCommission(Fixture.Commission->CommissionID, TEXT("Lead.Day1.AB")));
	TestEqual(TEXT("Successful pair exposes the margin inference"),
		Fixture.Notebook->GetClueInferenceText().ToString(), FString(TEXT("These facts are connected.")));
	TestEqual(TEXT("Successful pair exposes a new investigation direction"),
		Fixture.Notebook->GetClueInvestigationDirection().ToString(), FString(TEXT("Question the clerk.")));

	Fixture.Notebook->SelectClue(TEXT("Clue.Day1.B"));
	Fixture.Notebook->SelectClue(TEXT("Clue.Day1.A"));
	TestEqual(TEXT("Repeating a successful pair remains successful"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Succeeded);
	const TArray<FUnlockedLeadRecord> Leads = Fixture.Clues->GetUnlockedLeadRecords();
	TestEqual(TEXT("Repeating a successful pair creates no duplicate lead record"), Leads.Num(), 1);
	return true;
}

#endif
