#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::DailyWritingTests
{
FDailyWritingOption MakeOption(
	const FName OptionID,
	const bool bDefault,
	const EWritingCredibilityGrade Grade,
	const EWritingStance Stance)
{
	FDailyWritingOption Result;
	Result.OptionID = OptionID;
	Result.Text = FText::FromName(OptionID);
	Result.bDefaultOption = bDefault;
	Result.CredibilityGrade = Grade;
	Result.HiddenStance = Stance;
	return Result;
}

FDailyWritingSection MakeSection(
	const FName SectionID,
	const EWritingCredibilityGrade DefaultGrade,
	const EWritingStance DefaultStance)
{
	FDailyWritingSection Result;
	Result.SectionID = SectionID;
	Result.Heading = FText::FromName(SectionID);
	Result.Options.Add(MakeOption(
		FName(*(SectionID.ToString() + TEXT(".Default"))), true, DefaultGrade, DefaultStance));
	return Result;
}

UDayDefinition* MakeDay()
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = 3;
	Day->DayTitle = FText::FromString(TEXT("Day Three"));
	Day->DailyWriting.Sections = {
		MakeSection(TEXT("Event"), EWritingCredibilityGrade::Unformed, EWritingStance::Neutral),
		MakeSection(TEXT("People"), EWritingCredibilityGrade::Plausible, EWritingStance::Cautious),
		MakeSection(TEXT("Judgement"), EWritingCredibilityGrade::Doubtful, EWritingStance::Neutral)
	};

	FDailyWritingOption ClueOption = MakeOption(
		TEXT("Event.Clue"), false, EWritingCredibilityGrade::Strong, EWritingStance::Truthful);
	ClueOption.Conditions.RequiredClueIDs.Add(TEXT("Clue.A"));
	Day->DailyWriting.Sections[0].Options.Add(ClueOption);
	return Day;
}

UClueSubsystem* MakeClues(UGameInstance* GameInstance)
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	FClueDefinitionRow Definition;
	Definition.Title = FText::FromString(TEXT("A"));
	Table->AddRow(TEXT("Clue.A"), Definition);
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	Clues->SetClueTableForTesting(Table);
	return Clues;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDailyWritingValidationTest,
	"Dispatch.Writing.Template.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDailyWritingValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingTests;
	FString Error;
	UDayDefinition* Day = MakeDay();
	TestTrue(TEXT("Exactly three well-formed sections validate"),
		UDailyWritingSubsystem::ValidateTemplate(Day->DailyWriting, Error));
	TestTrue(TEXT("Valid template leaves no diagnostic"), Error.IsEmpty());
	UClueDefinition* FormalClue = NewObject<UClueDefinition>();
	FormalClue->ClueID = TEXT("Clue.FormalWriting");
	FormalClue->Title = FText::FromString(TEXT("Formal writing clue"));
	FDailyWritingCondition& Conditions = Day->DailyWriting.Sections[0].Options[1].Conditions;
	Conditions.RequiredClues.Add(FormalClue);
	TArray<FName> ResolvedClueIDs;
	Conditions.GetResolvedRequiredClueIDs(ResolvedClueIDs);
	TestEqual(TEXT("Formal writing clue references override legacy clue IDs"),
		ResolvedClueIDs, TArray<FName>({FormalClue->ClueID}));
	TArray<TSoftObjectPtr<UObject>> DayReferences;
	Day->GetDirectStoryContentReferences(DayReferences);
	TestTrue(TEXT("Day exposes writing clue references to Catalog discovery"),
		DayReferences.ContainsByPredicate([FormalClue](const TSoftObjectPtr<UObject>& Reference)
		{
			return Reference.Get() == FormalClue;
		}));

	Day->DailyWriting.Sections.Pop();
	TestFalse(TEXT("A two-section day is rejected"),
		UDailyWritingSubsystem::ValidateTemplate(Day->DailyWriting, Error));

	Day = MakeDay();
	Day->DailyWriting.Sections[0].Options[1].bDefaultOption = true;
	TestFalse(TEXT("A section with two defaults is rejected"),
		UDailyWritingSubsystem::ValidateTemplate(Day->DailyWriting, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDailyWritingLifecycleTest,
	"Dispatch.Writing.Runtime.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDailyWritingLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingTests;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UClueSubsystem* Clues = MakeClues(GameInstance);
	UStoryWorldStateSubsystem* WorldState = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	Writing->SetDependenciesForTesting(Clues, nullptr, WorldState);
	UDayDefinition* Day = MakeDay();

	TestTrue(TEXT("Valid day starts a writing draft"), Writing->BeginDay(Day));
	TestEqual(TEXT("Only the unconditional default is visible before its clue"),
		Writing->GetAvailableOptions(TEXT("Event")).Num(), 1);
	TestTrue(TEXT("Required clue can be collected"),
		Clues->CollectClueWithContext(TEXT("Clue.A"), 3, TEXT("Test"), NAME_None));
	TestEqual(TEXT("Collected clue reveals the conditional option"),
		Writing->GetAvailableOptions(TEXT("Event")).Num(), 2);

	TestTrue(TEXT("Visible conditional option can be selected"),
		Writing->SelectOption(TEXT("Event"), TEXT("Event.Clue")));
	TestTrue(TEXT("Starting the same day twice is harmless"), Writing->BeginDay(Day));
	TestEqual(TEXT("Repeated activation preserves the player's selection"),
		Writing->GetSelectedOptionID(TEXT("Event")), FName(TEXT("Event.Clue")));
	FSubmittedDailyRecord Record;
	TestFalse(TEXT("Incomplete three-section record cannot submit"),
		Writing->SubmitCurrentDay(Record));
	TestTrue(TEXT("Second section default can be selected"),
		Writing->SelectOption(TEXT("People"), TEXT("People.Default")));
	TestTrue(TEXT("Third section default can be selected"),
		Writing->SelectOption(TEXT("Judgement"), TEXT("Judgement.Default")));
	TestTrue(TEXT("Complete record submits"), Writing->SubmitCurrentDay(Record));
	TestEqual(TEXT("Submission retains the day"), Record.Day, 3);
	TestEqual(TEXT("Three grades average to Plausible"),
		Record.CredibilityGrade, EWritingCredibilityGrade::Plausible);
	TestEqual(TEXT("Truthful stance contribution is stored"), Record.Contributions.Truthful, 1);
	TestEqual(TEXT("Cautious stance contribution is stored"), Record.Contributions.Cautious, 1);
	TestEqual(TEXT("World state receives truthful contribution"),
		WorldState->GetValue(TEXT("Journal.Truthful")), 1);
	TestEqual(TEXT("World state receives daily credibility"),
		WorldState->GetValue(TEXT("Journal.Credibility")), 2);

	FSubmittedDailyRecord Duplicate;
	TestFalse(TEXT("The same day cannot submit twice"), Writing->SubmitCurrentDay(Duplicate));
	TestEqual(TEXT("Rejected duplicate does not accumulate a second time"),
		WorldState->GetValue(TEXT("Journal.Truthful")), 1);
	TestTrue(TEXT("Submitted day is queryable"), Writing->HasSubmittedDay(3));
	return true;
}

#endif
