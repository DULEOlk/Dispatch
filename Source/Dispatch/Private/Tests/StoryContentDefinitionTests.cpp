#if WITH_DEV_AUTOMATION_TESTS

#include "Commission/CommissionDefinition.h"
#include "Misc/AutomationTest.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentDefinitionContractTest,
	"Dispatch.Story.Content.DefinitionContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentDefinitionContractTest::RunTest(const FString& Parameters)
{
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Letter.A");
	Letter->Title = FText::FromString(TEXT("Letter title"));
	IStoryContentDefinition* LetterContent = Cast<IStoryContentDefinition>(Letter);
	TestNotNull(TEXT("Letter implements the story content contract"), LetterContent);
	if (LetterContent)
	{
		TestEqual(TEXT("Letter ID"), LetterContent->GetStoryContentID(), FName(TEXT("Letter.A")));
		TestEqual(TEXT("Letter display"), LetterContent->GetStoryContentDisplayName().ToString(), FString(TEXT("Letter title")));
		TestEqual(TEXT("Letter type"), LetterContent->GetStoryContentType(), EStoryContentType::Letter);
	}

	UDialogueDefinition* Dialogue = NewObject<UDialogueDefinition>();
	Dialogue->DialogueID = TEXT("Dialogue.A");
	IStoryContentDefinition* DialogueContent = Cast<IStoryContentDefinition>(Dialogue);
	TestNotNull(TEXT("Dialogue implements the story content contract"), DialogueContent);
	if (DialogueContent)
	{
		TestEqual(TEXT("Dialogue ID"), DialogueContent->GetStoryContentID(), FName(TEXT("Dialogue.A")));
		TestEqual(TEXT("Dialogue display fallback"),
			DialogueContent->GetStoryContentDisplayName().ToString(), FString(TEXT("Dialogue.A")));
		TestEqual(TEXT("Dialogue type"), DialogueContent->GetStoryContentType(), EStoryContentType::Dialogue);
	}

	UCommissionDefinition* Commission = NewObject<UCommissionDefinition>();
	Commission->CommissionID = TEXT("Commission.A");
	Commission->Display.QuestTitle = FText::FromString(TEXT("Commission title"));
	IStoryContentDefinition* CommissionContent = Cast<IStoryContentDefinition>(Commission);
	TestNotNull(TEXT("Commission implements the story content contract"), CommissionContent);
	if (CommissionContent)
	{
		TestEqual(TEXT("Commission ID"), CommissionContent->GetStoryContentID(), FName(TEXT("Commission.A")));
		TestEqual(TEXT("Commission display"),
			CommissionContent->GetStoryContentDisplayName().ToString(), FString(TEXT("Commission title")));
		TestEqual(TEXT("Commission type"), CommissionContent->GetStoryContentType(), EStoryContentType::Commission);
	}

	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = 2;
	Day->DayTitle = FText::FromString(TEXT("Second day"));
	IStoryContentDefinition* DayContent = Cast<IStoryContentDefinition>(Day);
	TestNotNull(TEXT("Day implements the story content contract"), DayContent);
	if (DayContent)
	{
		TestEqual(TEXT("Day ID"), DayContent->GetStoryContentID(), FName(TEXT("Day.2")));
		TestEqual(TEXT("Day display"), DayContent->GetStoryContentDisplayName().ToString(), FString(TEXT("Second day")));
		TestEqual(TEXT("Day type"), DayContent->GetStoryContentType(), EStoryContentType::Day);
	}

	return true;
}

#endif
