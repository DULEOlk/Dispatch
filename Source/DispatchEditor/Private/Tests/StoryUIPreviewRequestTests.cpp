#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Quest/ClueDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "Widget/PlayerNotebookWidget.h"

namespace Dispatch::StoryWorkspace::PreviewRequestTests
{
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

void MakeValidDay(UDayDefinition* Day, const int32 DayNumber)
{
	Day->DayNumber = DayNumber;
	Day->DayTitle = FText::FromString(TEXT("Preview Day"));
	Day->bAllowLegacyDayWithoutWriting = false;
	AddWritingSection(Day, TEXT("Event"));
	AddWritingSection(Day, TEXT("People"));
	AddWritingSection(Day, TEXT("Judgement"));
}

void MakeValidClue(UClueDefinition* Clue, const FName ClueID, const TCHAR* Title)
{
	Clue->ClueID = ClueID;
	Clue->Title = FText::FromString(Title);
}

bool ContainsError(const TArray<FText>& Errors, const FString& Needle)
{
	return Errors.ContainsByPredicate([&Needle](const FText& Error)
	{
		return Error.ToString().Contains(Needle);
	});
}

struct FFixture
{
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	UDayDefinition* Day = NewObject<UDayDefinition>();
	UClueDefinition* ClueA = NewObject<UClueDefinition>();
	UClueDefinition* ClueB = NewObject<UClueDefinition>();

	FFixture()
	{
		Campaign->ContentCatalog = Catalog;
		MakeValidDay(Day, 7);
		MakeValidClue(ClueA, TEXT("Clue.Preview.A"), TEXT("Preview A"));
		MakeValidClue(ClueB, TEXT("Clue.Preview.B"), TEXT("Preview B"));
		Catalog->Days = {Day};
		Catalog->Clues = {ClueA, ClueB};
	}

	FStoryCluePreviewRequest MakeValidRequest() const
	{
		FStoryCluePreviewRequest Request;
		Request.Campaign = Campaign;
		Request.Day = Day;
		Request.CollectedClues = {ClueA, ClueB};
		Request.NotebookWidgetClass = UPlayerNotebookWidget::StaticClass();
		Request.PreviewMap = FSoftObjectPath(TEXT("/Game/Maps/L_MainMenu.L_MainMenu"));
		return Request;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewRequestValidationTest,
	"Dispatch.Editor.StoryWorkspace.PreviewRequest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewRequestValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewRequestTests;
	FFixture Fixture;
	TArray<FText> Errors;

	FStoryCluePreviewRequest Request = Fixture.MakeValidRequest();
	TestTrue(TEXT("Complete request validates"), Request.Validate(Errors));
	TestTrue(TEXT("Complete request has no errors"), Errors.IsEmpty());

	FStoryCluePreviewRequest MissingCampaign = Request;
	MissingCampaign.Campaign.Reset();
	TestFalse(TEXT("Missing campaign fails"), MissingCampaign.Validate(Errors));
	TestTrue(TEXT("Missing campaign error includes placeholder"), ContainsError(Errors, TEXT("<None>")));

	FStoryCluePreviewRequest UnloadableCampaign = Request;
	UnloadableCampaign.Campaign = TSoftObjectPtr<UStoryCampaignDefinition>(
		FSoftObjectPath(Fixture.ClueA));
	TestFalse(TEXT("Unloadable campaign fails"), UnloadableCampaign.Validate(Errors));
	TestTrue(TEXT("Unloadable campaign error includes path"),
		ContainsError(Errors, FSoftObjectPath(Fixture.ClueA).ToString()));

	UStoryCampaignDefinition* NoCatalogCampaign = NewObject<UStoryCampaignDefinition>();
	FStoryCluePreviewRequest MissingCatalog = Request;
	MissingCatalog.Campaign = NoCatalogCampaign;
	TestFalse(TEXT("Campaign without Catalog fails"), MissingCatalog.Validate(Errors));
	TestTrue(TEXT("Missing Catalog error includes campaign path"),
		ContainsError(Errors, FSoftObjectPath(NoCatalogCampaign).ToString()));

	UDayDefinition* ForeignDay = NewObject<UDayDefinition>();
	MakeValidDay(ForeignDay, 8);
	FStoryCluePreviewRequest ForeignDayRequest = Request;
	ForeignDayRequest.Day = ForeignDay;
	TestFalse(TEXT("Day outside Catalog fails"), ForeignDayRequest.Validate(Errors));
	TestTrue(TEXT("Foreign Day error includes path"), ContainsError(Errors, FSoftObjectPath(ForeignDay).ToString()));

	UDayDefinition* InvalidDay = NewObject<UDayDefinition>();
	InvalidDay->DayNumber = 9;
	InvalidDay->bAllowLegacyDayWithoutWriting = false;
	Fixture.Catalog->Days.Add(InvalidDay);
	FStoryCluePreviewRequest InvalidDayRequest = Request;
	InvalidDayRequest.Day = InvalidDay;
	TestFalse(TEXT("Invalid Day writing template fails"), InvalidDayRequest.Validate(Errors));
	TestTrue(TEXT("Invalid Day error includes path"), ContainsError(Errors, FSoftObjectPath(InvalidDay).ToString()));
	Fixture.Catalog->Days.Remove(InvalidDay);

	FStoryCluePreviewRequest OneClue = Request;
	OneClue.CollectedClues = {Fixture.ClueA};
	TestFalse(TEXT("Fewer than two clues fails"), OneClue.Validate(Errors));
	TestTrue(TEXT("Fewer than two clues error includes a path"), ContainsError(Errors, FSoftObjectPath(Fixture.ClueA).ToString()));

	FStoryCluePreviewRequest DuplicatePath = Request;
	DuplicatePath.CollectedClues = {Fixture.ClueA, Fixture.ClueA};
	TestFalse(TEXT("Duplicate clue path fails"), DuplicatePath.Validate(Errors));
	TestTrue(TEXT("Duplicate clue path error includes path"), ContainsError(Errors, FSoftObjectPath(Fixture.ClueA).ToString()));

	UClueDefinition* DuplicateID = NewObject<UClueDefinition>();
	MakeValidClue(DuplicateID, Fixture.ClueA->ClueID, TEXT("Duplicate ID"));
	Fixture.Catalog->Clues.Add(DuplicateID);
	FStoryCluePreviewRequest DuplicateEffectiveID = Request;
	DuplicateEffectiveID.CollectedClues = {Fixture.ClueA, DuplicateID};
	TestFalse(TEXT("Duplicate effective clue ID fails"), DuplicateEffectiveID.Validate(Errors));
	TestTrue(TEXT("Duplicate effective ID error includes both paths"),
		ContainsError(Errors, FSoftObjectPath(Fixture.ClueA).ToString())
		&& ContainsError(Errors, FSoftObjectPath(DuplicateID).ToString()));
	Fixture.Catalog->Clues.Remove(DuplicateID);

	UClueDefinition* ForeignClue = NewObject<UClueDefinition>();
	MakeValidClue(ForeignClue, TEXT("Clue.Preview.Foreign"), TEXT("Foreign"));
	FStoryCluePreviewRequest ForeignClueRequest = Request;
	ForeignClueRequest.CollectedClues = {Fixture.ClueA, ForeignClue};
	TestFalse(TEXT("Unregistered clue fails"), ForeignClueRequest.Validate(Errors));
	TestTrue(TEXT("Foreign clue error includes path"), ContainsError(Errors, FSoftObjectPath(ForeignClue).ToString()));

	FText OriginalClueTitle = Fixture.ClueB->Title;
	Fixture.ClueB->Title = FText::GetEmpty();
	TestFalse(TEXT("Invalid clue fails"), Request.Validate(Errors));
	TestTrue(TEXT("Invalid clue error includes path"), ContainsError(Errors, FSoftObjectPath(Fixture.ClueB).ToString()));
	Fixture.ClueB->Title = OriginalClueTitle;

	FStoryCluePreviewRequest MissingWidget = Request;
	MissingWidget.NotebookWidgetClass.Reset();
	TestFalse(TEXT("Missing Widget class fails"), MissingWidget.Validate(Errors));
	TestTrue(TEXT("Missing Widget error includes placeholder"), ContainsError(Errors, TEXT("<None>")));
	TestTrue(TEXT("Missing Widget reports a required-value reason"), ContainsError(Errors, TEXT("is required")));

	FStoryCluePreviewRequest UnloadableWidget = Request;
	UnloadableWidget.NotebookWidgetClass = TSoftClassPtr<UPlayerNotebookWidget>(
		FSoftObjectPath(TEXT("/Game/DoesNotExist.MissingNotebookWidget")));
	TestFalse(TEXT("Unloadable Widget class fails"), UnloadableWidget.Validate(Errors));
	TestTrue(TEXT("Unloadable Widget reports a load reason"), ContainsError(Errors, TEXT("could not be loaded")));
	TestTrue(TEXT("Unloadable Widget error includes path"),
		ContainsError(Errors, TEXT("/Game/DoesNotExist.MissingNotebookWidget")));

	FStoryCluePreviewRequest NonClassWidget = Request;
	NonClassWidget.NotebookWidgetClass = TSoftClassPtr<UPlayerNotebookWidget>(FSoftObjectPath(Fixture.ClueA));
	TestFalse(TEXT("Non-class Widget reference fails"), NonClassWidget.Validate(Errors));
	TestTrue(TEXT("Non-class Widget reports a class reason"), ContainsError(Errors, TEXT("does not resolve to a UClass")));
	TestTrue(TEXT("Non-class Widget error includes path"),
		ContainsError(Errors, FSoftObjectPath(Fixture.ClueA).ToString()));

	FStoryCluePreviewRequest WrongWidget = Request;
	WrongWidget.NotebookWidgetClass = TSoftClassPtr<UPlayerNotebookWidget>(FSoftObjectPath(UUserWidget::StaticClass()));
	TestFalse(TEXT("Wrong Widget class fails"), WrongWidget.Validate(Errors));
	TestTrue(TEXT("Wrong Widget error includes path"),
		ContainsError(Errors, FSoftObjectPath(UUserWidget::StaticClass()).ToString()));
	TestTrue(TEXT("Wrong Widget class explains the required notebook subclass"),
		ContainsError(Errors, TEXT("does not derive from UPlayerNotebookWidget")));

	FStoryCluePreviewRequest MissingMap = Request;
	MissingMap.PreviewMap.Reset();
	TestFalse(TEXT("Missing preview map fails"), MissingMap.Validate(Errors));
	TestTrue(TEXT("Missing preview map error includes placeholder"), ContainsError(Errors, TEXT("<None>")));

	FStoryCluePreviewRequest NonWorldMap = Request;
	NonWorldMap.PreviewMap = FSoftObjectPath(Fixture.ClueA);
	TestFalse(TEXT("Non-world preview map fails"), NonWorldMap.Validate(Errors));
	TestTrue(TEXT("Non-world map error includes path"), ContainsError(Errors, FSoftObjectPath(Fixture.ClueA).ToString()));

	const TObjectPtr<UStoryContentCatalog> OriginalCatalog = Fixture.Campaign->ContentCatalog;
	const TArray<TSoftObjectPtr<UDayDefinition>> OriginalDays = Fixture.Catalog->Days;
	const TArray<TSoftObjectPtr<UClueDefinition>> OriginalClues = Fixture.Catalog->Clues;
	const int32 OriginalDayNumber = Fixture.Day->DayNumber;
	const FName OriginalClueAID = Fixture.ClueA->ClueID;
	Fixture.Campaign->GetOutermost()->SetDirtyFlag(false);
	TestTrue(TEXT("Validation remains valid before mutation check"), Request.Validate(Errors));
	TestTrue(TEXT("Validation does not modify Campaign Catalog"), Fixture.Campaign->ContentCatalog == OriginalCatalog);
	TestTrue(TEXT("Validation does not modify Catalog Days"), Fixture.Catalog->Days == OriginalDays);
	TestTrue(TEXT("Validation does not modify Catalog Clues"), Fixture.Catalog->Clues == OriginalClues);
	TestEqual(TEXT("Validation does not modify Day fields"), Fixture.Day->DayNumber, OriginalDayNumber);
	TestEqual(TEXT("Validation does not modify Clue fields"), Fixture.ClueA->ClueID, OriginalClueAID);
	TestFalse(TEXT("Validation does not dirty formal asset packages"), Fixture.Campaign->GetOutermost()->IsDirty());

	FStoryCluePreviewRequest AllMissing;
	TestFalse(TEXT("All missing request fails"), AllMissing.Validate(Errors));
	bool bAllMissingErrorsAreActionable = !Errors.IsEmpty();
	for (const FText& Error : Errors)
	{
		bAllMissingErrorsAreActionable &= Error.ToString().Contains(TEXT("<None>"));
	}
	TestTrue(TEXT("Every all-missing error includes a relevant placeholder"), bAllMissingErrorsAreActionable);
	return true;
}

#endif
