#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Commission/CommissionDefinition.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Geometry.h"
#include "Layout/WidgetPath.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/ClueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Tests/AutomationEditorCommon.h"
#include "TimerManager.h"
#include "Widget/ClueRecordItemWidget.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Writing/DailyWritingSubsystem.h"
#include "UObject/UnrealType.h"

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

struct FSimpleClueFixture
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UPlayerNotebookWidget* Notebook = NewObject<UPlayerNotebookWidget>();

	FSimpleClueFixture()
	{
		Notebook->SetCluePageDependenciesForTesting(nullptr, Writing);
	}
};

struct FFormalInferenceFixture
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UClueDefinition* ClueA = NewObject<UClueDefinition>();
	UClueDefinition* ClueB = NewObject<UClueDefinition>();
	UClueDefinition* ClueD = NewObject<UClueDefinition>();
	UInferenceDefinition* InferenceAB = NewObject<UInferenceDefinition>();
	UCommissionDefinition* LegacyCommission = NewObject<UCommissionDefinition>();
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	UDayDefinition* Day = nullptr;
	UDayDefinition* FallbackDay = nullptr;
	UPlayerNotebookWidget* Notebook = NewObject<UPlayerNotebookWidget>();

	explicit FFormalInferenceFixture(const int32 FormalDayNumber = 1)
	{
		Day = MakeDay(FormalDayNumber);
		FallbackDay = MakeDay(FormalDayNumber + 1);
		ClueA->ClueID = TEXT("Clue.A");
		ClueA->Title = FText::FromString(TEXT("Formal A"));
		ClueB->ClueID = TEXT("Clue.B");
		ClueB->Title = FText::FromString(TEXT("Formal B"));
		ClueD->ClueID = TEXT("Clue.D");
		ClueD->Title = FText::FromString(TEXT("Formal D"));

		InferenceAB->InferenceID = TEXT("Inference.AB");
		InferenceAB->RequiredClues = {ClueA, ClueB};
		InferenceAB->MarginNote = FText::FromString(TEXT("A and B are formally connected."));
		InferenceAB->InferenceText = FText::FromString(TEXT("The formal inference body."));
		InferenceAB->InvestigationDirection = FText::FromString(TEXT("Follow the formal direction."));

		LegacyCommission->CommissionID = TEXT("Commission.LegacyFallback");
		FCommissionLeadDefinition CompetingLead;
		CompetingLead.LeadID = TEXT("Lead.Legacy.AB");
		CompetingLead.FirstClueID = ClueA->ClueID;
		CompetingLead.SecondClueID = ClueB->ClueID;
		CompetingLead.MarginNote = FText::FromString(TEXT("Legacy A and B connection."));
		CompetingLead.InvestigationText = FText::FromString(TEXT("Follow the competing legacy direction."));
		LegacyCommission->Leads.Add(CompetingLead);
		FCommissionLeadDefinition LegacyLead;
		LegacyLead.LeadID = TEXT("Lead.Legacy.BD");
		LegacyLead.FirstClueID = ClueB->ClueID;
		LegacyLead.SecondClueID = ClueD->ClueID;
		LegacyLead.MarginNote = FText::FromString(TEXT("Legacy B and D connection."));
		LegacyLead.InvestigationText = FText::FromString(TEXT("Follow the legacy direction."));
		LegacyCommission->Leads.Add(LegacyLead);
		Day->NotebookCommissions.Add(LegacyCommission);

		Catalog->Clues = {ClueA, ClueB, ClueD};
		Catalog->Inferences = {InferenceAB};
		Catalog->Days = {Day, FallbackDay};
		Clues->SetContentCatalog(Catalog);
		Writing->SetDependenciesForTesting(Clues, nullptr, WorldState);
		Notebook->SetCluePageDependenciesForTesting(Clues, Writing);
		Notebook->NotebookDayDefinitions = {FallbackDay};
		Clues->CollectClueWithContext(ClueA->ClueID, Day->DayNumber, TEXT("Formal.A"), NAME_None);
		Clues->CollectClueWithContext(ClueB->ClueID, Day->DayNumber, TEXT("Formal.B"), NAME_None);
		Clues->CollectClueWithContext(ClueD->ClueID, Day->DayNumber, TEXT("Formal.D"), NAME_None);
	}
};

struct FWorldSimpleClueFixture
{
	UWorld* World = nullptr;
	UPlayerNotebookWidget* Notebook = nullptr;

	FWorldSimpleClueFixture()
	{
		FAutomationEditorCommonUtils::CreateNewMap();
		World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		Notebook = World
			? CreateWidget<UPlayerNotebookWidget>(World, UPlayerNotebookWidget::StaticClass())
			: nullptr;
		if (World)
		{
			++GFrameCounter;
			World->GetTimerManager().Tick(0.0f);
		}
	}

	void TickTimer(const float DeltaSeconds) const
	{
		if (World)
		{
			++GFrameCounter;
			World->GetTimerManager().Tick(DeltaSeconds);
		}
	}
};

bool SetObjectBinding(UObject* Owner, const FName PropertyName, UObject* Value)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Owner->GetClass(), PropertyName);
	if (!Property)
	{
		return false;
	}
	Property->SetObjectPropertyValue_InContainer(Owner, Value);
	return true;
}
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookFormalInferenceTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.FormalAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookFormalInferenceTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FFormalInferenceFixture Fixture;
	const TArray<TSoftObjectPtr<UClueDefinition>> OriginalCatalogClues = Fixture.Catalog->Clues;
	const TArray<TSoftObjectPtr<UInferenceDefinition>> OriginalCatalogInferences = Fixture.Catalog->Inferences;
	const TArray<TSoftObjectPtr<UDayDefinition>> OriginalCatalogDays = Fixture.Catalog->Days;
	const int32 OriginalDayNumber = Fixture.Day->DayNumber;
	const FText OriginalDayTitle = Fixture.Day->DayTitle;
	const FText OriginalDayLocation = Fixture.Day->NotebookLocation;
	const FText OriginalDayMarginNote = Fixture.Day->NotebookMarginNote;
	const TArray<TObjectPtr<UCommissionDefinition>> OriginalDayCommissions = Fixture.Day->NotebookCommissions;
	const FName OriginalInferenceID = Fixture.InferenceAB->InferenceID;
	const TArray<TSoftObjectPtr<UClueDefinition>> OriginalInferenceRequiredClues = Fixture.InferenceAB->RequiredClues;
	const FText OriginalInferenceTitle = Fixture.InferenceAB->Title;
	const FText OriginalInferenceMarginNote = Fixture.InferenceAB->MarginNote;
	const FText OriginalInferenceText = Fixture.InferenceAB->InferenceText;
	const FText OriginalInferenceDirection = Fixture.InferenceAB->InvestigationDirection;
	const FName OriginalClueAID = Fixture.ClueA->ClueID;
	const FText OriginalClueATitle = Fixture.ClueA->Title;

	TestTrue(TEXT("Formal day starts through the real writing subsystem"),
		Fixture.Writing->BeginDay(Fixture.Day));
	TestTrue(TEXT("Notebook resolves the active day without class-default duplication"),
		Fixture.Notebook->BuildCluePage(Fixture.Day->DayNumber));
	TestEqual(TEXT("Displayed day is the active formal day"),
		Fixture.Notebook->GetDisplayedClueDayDefinition(), Fixture.Day);
	TestTrue(TEXT("Formal clues are displayed from the subsystem"),
		Fixture.Notebook->GetDisplayedClueRecords().Num() == 3);

	TestTrue(TEXT("Formal clue B can be selected first"),
		Fixture.Notebook->SelectClue(Fixture.ClueB->ClueID));
	TestTrue(TEXT("Formal clue A completes the reverse-order inference"),
		Fixture.Notebook->SelectClue(Fixture.ClueA->ClueID));
	TestEqual(TEXT("Formal inference succeeds"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Succeeded);
	TestEqual(TEXT("Inference margin note is displayed as comparison feedback"),
		Fixture.Notebook->GetClueComparisonResultText(), Fixture.InferenceAB->MarginNote);
	TestEqual(TEXT("Inference body is displayed"),
		Fixture.Notebook->GetClueInferenceText(), Fixture.InferenceAB->InferenceText);
	TestEqual(TEXT("Direction is displayed"),
		Fixture.Notebook->GetClueInvestigationDirection(), Fixture.InferenceAB->InvestigationDirection);
	TestTrue(TEXT("Successful formal inference clears the selected clue"),
		Fixture.Notebook->GetFirstSelectedClueID().IsNone());
	TestFalse(TEXT("Formal inference begins in the short comparison feedback state"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	TestTrue(TEXT("Inference is recorded by the subsystem"),
		Fixture.Clues->HasInference(Fixture.InferenceAB->InferenceID));
	TestFalse(TEXT("Formal inference takes precedence over a matching legacy Commission Lead"),
		Fixture.Clues->HasLeadForCommission(Fixture.LegacyCommission->CommissionID, TEXT("Lead.Legacy.AB")));

	TestTrue(TEXT("Repeated formal clue A can be selected"),
		Fixture.Notebook->SelectClue(Fixture.ClueA->ClueID));
	TestTrue(TEXT("Repeated formal clue B remains idempotently successful"),
		Fixture.Notebook->SelectClue(Fixture.ClueB->ClueID));
	TestEqual(TEXT("Repeated formal inference keeps stable body text"),
		Fixture.Notebook->GetClueInferenceText(), Fixture.InferenceAB->InferenceText);
	TestEqual(TEXT("Repeated formal inference remains stored once"),
		Fixture.Clues->GetUnlockedInferenceIDs().Num(), 1);

	TestTrue(TEXT("Formal clue D can be selected for an unmatched pair"),
		Fixture.Notebook->SelectClue(Fixture.ClueD->ClueID));
	TestTrue(TEXT("Unmatched D and A completes comparison"),
		Fixture.Notebook->SelectClue(Fixture.ClueA->ClueID));
	TestEqual(TEXT("Unmatched D and A uses the existing failure state"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Failed);
	TestEqual(TEXT("Unmatched D and A keeps the existing failure text"),
		Fixture.Notebook->GetClueComparisonResultText().ToString(),
		FString(TEXT("暂时看不出它们之间有什么联系")));

	TestTrue(TEXT("Legacy clue B can be selected after no formal inference matches"),
		Fixture.Notebook->SelectClue(Fixture.ClueB->ClueID));
	TestTrue(TEXT("Legacy clue D completes the Commission Lead fallback"),
		Fixture.Notebook->SelectClue(Fixture.ClueD->ClueID));
	TestEqual(TEXT("Legacy Commission Lead remains successful"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Succeeded);
	TestTrue(TEXT("Legacy Commission Lead is still recorded"),
		Fixture.Clues->HasLeadForCommission(Fixture.LegacyCommission->CommissionID, TEXT("Lead.Legacy.BD")));

	TestTrue(TEXT("Mismatched active day falls back to configured notebook day"),
		Fixture.Notebook->BuildCluePage(Fixture.FallbackDay->DayNumber));
	TestEqual(TEXT("Fallback day remains the configured notebook day"),
		Fixture.Notebook->GetDisplayedClueDayDefinition(), Fixture.FallbackDay);
	TestTrue(TEXT("Formal catalog clue references remain unchanged"), Fixture.Catalog->Clues == OriginalCatalogClues);
	TestTrue(TEXT("Formal catalog inference references remain unchanged"), Fixture.Catalog->Inferences == OriginalCatalogInferences);
	TestTrue(TEXT("Formal catalog Day references remain unchanged"), Fixture.Catalog->Days == OriginalCatalogDays);
	TestEqual(TEXT("Formal Day number remains unchanged"), Fixture.Day->DayNumber, OriginalDayNumber);
	TestEqual(TEXT("Formal Day title remains unchanged"), Fixture.Day->DayTitle, OriginalDayTitle);
	TestEqual(TEXT("Formal Day location remains unchanged"), Fixture.Day->NotebookLocation, OriginalDayLocation);
	TestEqual(TEXT("Formal Day margin note remains unchanged"), Fixture.Day->NotebookMarginNote, OriginalDayMarginNote);
	TestTrue(TEXT("Formal Day Commission references remain unchanged"), Fixture.Day->NotebookCommissions == OriginalDayCommissions);
	TestEqual(TEXT("Formal Inference ID remains unchanged"), Fixture.InferenceAB->InferenceID, OriginalInferenceID);
	TestTrue(TEXT("Formal Inference clue references remain unchanged"),
		Fixture.InferenceAB->RequiredClues == OriginalInferenceRequiredClues);
	TestEqual(TEXT("Formal Inference title remains unchanged"), Fixture.InferenceAB->Title, OriginalInferenceTitle);
	TestEqual(TEXT("Formal Inference margin note remains unchanged"), Fixture.InferenceAB->MarginNote,
		OriginalInferenceMarginNote);
	TestEqual(TEXT("Formal Inference body remains unchanged"), Fixture.InferenceAB->InferenceText, OriginalInferenceText);
	TestEqual(TEXT("Formal Inference direction remains unchanged"), Fixture.InferenceAB->InvestigationDirection,
		OriginalInferenceDirection);
	TestEqual(TEXT("Formal Clue ID remains unchanged"), Fixture.ClueA->ClueID, OriginalClueAID);
	TestEqual(TEXT("Formal Clue title remains unchanged"), Fixture.ClueA->Title, OriginalClueATitle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookFormalDaySimpleTestCollisionTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.FormalDaySimpleTestCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookFormalDaySimpleTestCollisionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FFormalInferenceFixture Fixture(9999);

	TestTrue(TEXT("Legacy simple clue fixture can be enabled before the formal Day"),
		Fixture.Notebook->StartSimpleClueTest());
	TestTrue(TEXT("Formal Day 9999 starts through the real writing subsystem"),
		Fixture.Writing->BeginDay(Fixture.Day));
	TestTrue(TEXT("Active formal Day 9999 builds over the enabled legacy fixture"),
		Fixture.Notebook->BuildCluePage(Fixture.Day->DayNumber));
	TestEqual(TEXT("Active formal Day 9999 wins Day resolution"),
		Fixture.Notebook->GetDisplayedClueDayDefinition(), Fixture.Day);
	const TArray<FCollectedClueRecord>& Records = Fixture.Notebook->GetDisplayedClueRecords();
	TestEqual(TEXT("Formal Day 9999 displays only its real collected clues"), Records.Num(), 3);
	for (const FName ExpectedClueID : {Fixture.ClueA->ClueID, Fixture.ClueB->ClueID, Fixture.ClueD->ClueID})
	{
		TestTrue(*FString::Printf(TEXT("Formal Day 9999 retains real clue %s"), *ExpectedClueID.ToString()),
			Records.ContainsByPredicate([ExpectedClueID](const FCollectedClueRecord& Record)
			{
				return Record.ClueID == ExpectedClueID && Record.SourceID != TEXT("Debug.SimpleClueTest");
			}));
	}
	TestFalse(TEXT("Formal Day 9999 excludes debug simple-test records"),
		Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
		{
			return Record.SourceID == TEXT("Debug.SimpleClueTest")
				|| Record.ClueID.ToString().StartsWith(TEXT("Clue.NotebookTest."));
		}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookSimpleClueTestSeedTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.SimpleTest.Seed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookSimpleClueTestSeedTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FSimpleClueFixture Fixture;

	TestTrue(TEXT("The simple clue test starts without story setup"),
		Fixture.Notebook->StartSimpleClueTest());
	const TArray<FCollectedClueRecord>& Records = Fixture.Notebook->GetDisplayedClueRecords();
	TestEqual(TEXT("The simple clue test initially shows A, B, and D"), Records.Num(), 3);
	for (const FName ExpectedID : {
		FName(TEXT("Clue.NotebookTest.A")),
		FName(TEXT("Clue.NotebookTest.B")),
		FName(TEXT("Clue.NotebookTest.D"))})
	{
		TestTrue(*FString::Printf(TEXT("The initial test page contains %s"), *ExpectedID.ToString()),
			Records.ContainsByPredicate([ExpectedID](const FCollectedClueRecord& Record)
			{
				return Record.ClueID == ExpectedID;
			}));
	}
	TestFalse(TEXT("Generated clue C is hidden before comparing A and B"),
		Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
		{
			return Record.ClueID == FName(TEXT("Clue.NotebookTest.C"));
		}));
	TestTrue(TEXT("The simple clue test page is immediately interactive"),
		Fixture.Notebook->IsCluePageInteractive());
	TestEqual(TEXT("The visual test does not start a daily writing session"),
		Fixture.Writing->GetCurrentDay(), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookSimpleClueTestCombinationTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.SimpleTest.Combination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookSimpleClueTestCombinationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FSimpleClueFixture Fixture;
	Fixture.Notebook->StartSimpleClueTest();

	TestTrue(TEXT("Test clue A can be selected"),
		Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A")));
	TestTrue(TEXT("Test clue B completes the test combination"),
		Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.B")));
	TestEqual(TEXT("A and B report a successful comparison"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Succeeded);
	TestEqual(TEXT("A and B insert generated clue C into the visible list"),
		Fixture.Notebook->GetDisplayedClueRecords().Num(), 4);
	TestTrue(TEXT("Generated clue C is visible after the successful comparison"),
		Fixture.Notebook->GetDisplayedClueRecords().ContainsByPredicate([](const FCollectedClueRecord& Record)
		{
			return Record.ClueID == FName(TEXT("Clue.NotebookTest.C"));
		}));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.B"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	TestEqual(TEXT("Repeating A and B does not duplicate generated clue C"),
		Fixture.Notebook->GetDisplayedClueRecords().Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookSimpleClueTestIndependentClueTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.SimpleTest.IndependentClue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookSimpleClueTestIndependentClueTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FSimpleClueFixture Fixture;
	Fixture.Notebook->StartSimpleClueTest();

	TestTrue(TEXT("Independent test clue D can be selected"),
		Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.D")));
	TestTrue(TEXT("D and A complete a failed comparison"),
		Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A")));
	TestEqual(TEXT("D has no valid combination"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Failed);
	TestEqual(TEXT("A failed D combination does not generate clue C"),
		Fixture.Notebook->GetDisplayedClueRecords().Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookSplitFeedbackBindingsTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.Feedback.SplitBindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookSplitFeedbackBindingsTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FSimpleClueFixture Fixture;
	UTextBlock* LegacyPairText = NewObject<UTextBlock>(Fixture.Notebook);
	UTextBlock* ResultText = NewObject<UTextBlock>(Fixture.Notebook);
	TestTrue(TEXT("The legacy prompt binding can be attached for the compatibility layout"),
		SetObjectBinding(Fixture.Notebook, TEXT("Text_ClueComparePrompt"), LegacyPairText));
	TestTrue(TEXT("The dedicated result binding can be attached for the compatibility layout"),
		SetObjectBinding(Fixture.Notebook, TEXT("Text_ClueCompareResult"), ResultText));

	Fixture.Notebook->StartSimpleClueTest();
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.D"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));

	TestEqual(TEXT("The compatibility prompt displays the clue pair only"),
		LegacyPairText->GetText().ToString(), FString(TEXT("【测试线索 D】 × 【测试线索 A】")));
	TestEqual(TEXT("The dedicated result displays the failure only once"),
		ResultText->GetText().ToString(), FString(TEXT("暂时看不出它们之间有什么联系")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookFailureFeedbackDismissTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.Feedback.FailureDismiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookFailureFeedbackDismissTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FSimpleClueFixture Fixture;
	Fixture.Notebook->ClueFailureFeedbackDuration = 0.0f;
	Fixture.Notebook->StartSimpleClueTest();
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.D"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));

	TestEqual(TEXT("A zero failure duration closes the failed comparison feedback"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::None);
	TestTrue(TEXT("Closing failed feedback clears its pair text"),
		Fixture.Notebook->GetClueComparisonPairText().IsEmpty());
	TestTrue(TEXT("Closing failed feedback clears its result text"),
		Fixture.Notebook->GetClueComparisonResultText().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookInferenceFeedbackDismissTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.Feedback.InferenceDismiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookInferenceFeedbackDismissTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FSimpleClueFixture Fixture;
	Fixture.Notebook->ClueSuccessFeedbackDuration = 0.0f;
	Fixture.Notebook->ClueInferenceFeedbackDuration = 0.0f;
	Fixture.Notebook->StartSimpleClueTest();
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.B"));

	TestEqual(TEXT("Zero transition and inference durations close the final feedback"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::None);
	TestFalse(TEXT("Closing final feedback leaves the inference panel inactive"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	TestTrue(TEXT("Closing the visual feedback does not remove generated clue C"),
		Fixture.Notebook->GetDisplayedClueRecords().ContainsByPredicate([](const FCollectedClueRecord& Record)
		{
			return Record.ClueID == FName(TEXT("Clue.NotebookTest.C"));
		}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookTimedFeedbackLifecycleTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.Feedback.TimedLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookTimedFeedbackLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FWorldSimpleClueFixture Fixture;
	TestNotNull(TEXT("A world-backed notebook can be created for timer verification"), Fixture.Notebook);
	if (!Fixture.Notebook)
	{
		return false;
	}
	TestEqual(TEXT("The notebook resolves the test world used by its timer manager"),
		Fixture.Notebook->GetWorld(), Fixture.World);

	Fixture.Notebook->ClueSuccessFeedbackDuration = 0.2f;
	Fixture.Notebook->ClueFailureFeedbackDuration = 0.2f;
	Fixture.Notebook->ClueInferenceFeedbackDuration = 0.3f;
	Fixture.Notebook->StartSimpleClueTest();

	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.D"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	TestEqual(TEXT("Failure is visible before its positive timeout"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Failed);
	Fixture.TickTimer(0.19f);
	TestEqual(TEXT("Failure remains visible just before its timeout"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Failed);
	Fixture.TickTimer(0.02f);
	TestEqual(TEXT("Failure closes after its positive timeout"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::None);

	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	Fixture.TickTimer(1.0f);
	TestEqual(TEXT("Awaiting a second clue does not start an auto-close timer"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::AwaitingSecondClue);
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.B"));
	TestFalse(TEXT("Success begins with the short comparison feedback"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	Fixture.TickTimer(0.19f);
	TestFalse(TEXT("Success comparison remains visible just before transition"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	Fixture.TickTimer(0.02f);
	TestTrue(TEXT("Success transitions to inference after its positive timeout"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	Fixture.TickTimer(0.29f);
	TestTrue(TEXT("Inference remains visible just before its timeout"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	Fixture.TickTimer(0.02f);
	TestEqual(TEXT("Inference closes after its positive timeout"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::None);

	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.D"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.B"));
	Fixture.TickTimer(0.3f);
	TestEqual(TEXT("Starting a new selection cancels stale failure dismissal"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::AwaitingSecondClue);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookBackgroundClickCancellationTest,
	"Dispatch.Widget.PlayerNotebook.CluePage.Selection.BackgroundClickCancellation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookBackgroundClickCancellationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::PlayerNotebookCluePageTests;
	FWorldSimpleClueFixture Fixture;
	TestNotNull(TEXT("A world-backed notebook is available for routed clue input"), Fixture.Notebook);
	if (!Fixture.Notebook)
	{
		return false;
	}
	UScrollBox* ClueList = NewObject<UScrollBox>(Fixture.Notebook);
	TestTrue(TEXT("The clue list binding can be attached for input routing"),
		SetObjectBinding(Fixture.Notebook, TEXT("ScrollBox_ClueRecords"), ClueList));
	Fixture.Notebook->ClueRecordItemClass = UClueRecordItemWidget::StaticClass();
	Fixture.Notebook->StartSimpleClueTest();
	TestEqual(TEXT("The routed fixture creates the three initial clue items"),
		ClueList->GetChildrenCount(), 3);
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	const TSet<FKey> PressedButtons{EKeys::LeftMouseButton};
	FPointerEvent BackgroundClick(
		0,
		FVector2D(100.0, 100.0),
		FVector2D(100.0, 100.0),
		PressedButtons,
		EKeys::LeftMouseButton,
		0.0f,
		FModifierKeysState());
	if (UClueRecordItemWidget* SecondClueItem = Cast<UClueRecordItemWidget>(ClueList->GetChildAt(1)))
	{
		FArrangedChildren CluePathWidgets(EVisibility::All);
		CluePathWidgets.AddWidget(FArrangedWidget(SecondClueItem->TakeWidget(), FGeometry()));
		const FWidgetPath ClueEventPath(nullptr, CluePathWidgets);
		FPointerEvent ClueClick = BackgroundClick;
		ClueClick.SetEventPath(ClueEventPath);
		Fixture.Notebook->NativeOnPreviewMouseButtonDown(FGeometry(), ClueClick);
		TestEqual(TEXT("A routed click on a clue item preserves the first selection for the child click"),
			Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::AwaitingSecondClue);
	}
	else
	{
		AddError(TEXT("The generated second clue item is unavailable for routed input verification."));
	}
	if (Fixture.Notebook->GetClueComparisonState() != EClueComparisonState::AwaitingSecondClue)
	{
		Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	}

	const FReply AwaitingReply = Fixture.Notebook->NativeOnPreviewMouseButtonDown(FGeometry(), BackgroundClick);
	TestFalse(TEXT("A non-clue click remains available to other notebook controls"),
		AwaitingReply.IsEventHandled());
	TestEqual(TEXT("A non-clue click closes only the awaiting-second-clue state"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::None);
	TestTrue(TEXT("A non-clue click clears the selected clue"),
		Fixture.Notebook->GetFirstSelectedClueID().IsNone());
	TestTrue(TEXT("A non-clue click clears the comparison prompt"),
		Fixture.Notebook->GetClueComparisonPairText().IsEmpty());

	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.D"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	Fixture.Notebook->NativeOnPreviewMouseButtonDown(FGeometry(), BackgroundClick);
	TestEqual(TEXT("A background click does not interrupt feedback that already auto-closes"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Failed);

	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.A"));
	Fixture.Notebook->SelectClue(TEXT("Clue.NotebookTest.B"));
	Fixture.Notebook->NativeOnPreviewMouseButtonDown(FGeometry(), BackgroundClick);
	TestEqual(TEXT("A background click does not interrupt successful short feedback"),
		Fixture.Notebook->GetClueComparisonState(), EClueComparisonState::Succeeded);
	Fixture.Notebook->ShowClueInferenceResult();
	Fixture.Notebook->NativeOnPreviewMouseButtonDown(FGeometry(), BackgroundClick);
	TestTrue(TEXT("A background click does not interrupt inference feedback"),
		Fixture.Notebook->IsShowingClueInferenceResult());
	return true;
}

#endif
