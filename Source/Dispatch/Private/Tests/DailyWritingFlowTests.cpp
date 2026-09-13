#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Editor.h"
#include "Characters/NPCCharacter.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Items/WritingDesk.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::DailyWritingFlowTests
{
FDailyWritingOption MakeDefaultOption(const TCHAR* ID)
{
	FDailyWritingOption Option;
	Option.OptionID = ID;
	Option.bDefaultOption = true;
	return Option;
}

UDayDefinition* MakeDay()
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = 1;
	Day->RequiredWorkCount = 0;
	for (const FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		FDailyWritingSection Section;
		Section.SectionID = SectionID;
		Section.Options.Add(MakeDefaultOption(*FString::Printf(TEXT("%s.Default"), *SectionID.ToString())));
		Day->DailyWriting.Sections.Add(Section);
	}
	return Day;
}

UDayDefinition* MakeLegacyDay(const int32 DayNumber)
{
	UDayDefinition* Day = NewObject<UDayDefinition>();
	Day->DayNumber = DayNumber;
	Day->RequiredWorkCount = 0;
	Day->bAllowLegacyDayWithoutWriting = true;
	return Day;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDailyWritingDayFlowTest,
	"Dispatch.Writing.DayFlow.SubmissionGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDailyWritingDayFlowTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay();
	TestNotNull(TEXT("Day flow manager spawns"), Flow);
	if (!Flow || !Writing || !Day)
	{
		return false;
	}

	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions.Add(TSoftObjectPtr<UDayDefinition>(Day));
	TestTrue(TEXT("Starting a day activates its writing template"), Flow->StartDayFlow(1));
	TestEqual(TEXT("Writing subsystem follows the active day"), Writing->GetCurrentDay(), 1);
	TestTrue(TEXT("No required work allows requesting end day"), Flow->CanEndCurrentDay());

	TestTrue(TEXT("Select event default"), Writing->SelectOption(TEXT("Event"), TEXT("Event.Default")));
	TestTrue(TEXT("Select people default"), Writing->SelectOption(TEXT("People"), TEXT("People.Default")));
	TestTrue(TEXT("Select judgement default"), Writing->SelectOption(TEXT("Judgement"), TEXT("Judgement.Default")));
	FSubmittedDailyRecord Record;
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	TestFalse(TEXT("Writing cannot submit before end-day request"), Writing->SubmitCurrentDay(Record));
	TestTrue(TEXT("End-day request opens writing"), Flow->RequestEndCurrentDay());
	TestTrue(TEXT("Writing submits after the request"), Writing->SubmitCurrentDay(Record));
	TestEqual(TEXT("Submitted writing waits for sleep"), Flow->Phase, EStoryDayPhase::AwaitingSleep);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDailyWritingStateTreeApiTest,
	"Dispatch.Writing.StateTree.DirectDayDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDailyWritingStateTreeApiTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* Data = FStoryStateTreePublishWritingTaskInstanceData::StaticStruct();
	TestNull(TEXT("Writing StateTree task no longer exposes legacy QuestID"),
		FindFProperty<FNameProperty>(Data, TEXT("QuestID")));
	const FObjectPropertyBase* DayProperty = FindFProperty<FObjectPropertyBase>(Data, TEXT("DayDefinition"));
	TestNotNull(TEXT("Writing StateTree task exposes the day definition directly"), DayProperty);
	if (DayProperty)
	{
		TestEqual(TEXT("Writing task accepts day definitions"),
			DayProperty->PropertyClass.Get(), UDayDefinition::StaticClass());
	}
	const UClass* DeskClass = AWritingDesk::StaticClass();
	TestNotNull(TEXT("Writing desk exposes the authoritative daily submit action"),
		DeskClass->FindFunctionByName(TEXT("SubmitDailyWriting")));
	TestNull(TEXT("Writing desk no longer stores a legacy QuestID"),
		FindFProperty<FNameProperty>(DeskClass, TEXT("QuestID")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayFlowEndDayBlockersTest,
	"Dispatch.Story.DayFlow.EndDayBlockers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayFlowEndDayBlockersTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay();
	if (!Flow || !Writing || !State || !Day)
	{
		return false;
	}

	Day->RequiredWorkCount = 2;
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions.Add(TSoftObjectPtr<UDayDefinition>(Day));
	TestTrue(TEXT("Day starts before blocker queries"), Flow->StartDayFlow(1));

	auto FindBlocker = [](const TArray<FDayEndBlocker>& Blockers, const EDayEndBlockerType Type)
	{
		return Blockers.FindByPredicate(
			[Type](const FDayEndBlocker& Blocker) { return Blocker.Type == Type; });
	};
	TArray<FDayEndBlocker> Blockers = Flow->GetEndDayBlockers();
	const FDayEndBlocker* WorkBlocker = FindBlocker(Blockers, EDayEndBlockerType::RequiredWorkIncomplete);
	TestNotNull(TEXT("Missing required work has a structured blocker"), WorkBlocker);
	TestEqual(TEXT("Blocker reports both missing work items"), WorkBlocker ? WorkBlocker->RemainingCount : 0, 2);
	TestNull(TEXT("Writing submission is not required before requesting end day"),
		FindBlocker(Blockers, EDayEndBlockerType::WritingNotSubmitted));

	Flow->RegisterCompletedWork(TEXT("Work.One"));
	Blockers = Flow->GetEndDayBlockers();
	WorkBlocker = FindBlocker(Blockers, EDayEndBlockerType::RequiredWorkIncomplete);
	TestEqual(TEXT("Blocker count updates after progress"), WorkBlocker ? WorkBlocker->RemainingCount : 0, 1);
	Flow->RegisterCompletedWork(TEXT("Work.Two"));
	Blockers = Flow->GetEndDayBlockers();
	TestNull(TEXT("Completed required work clears only its blocker"),
		FindBlocker(Blockers, EDayEndBlockerType::RequiredWorkIncomplete));
	TestTrue(TEXT("Required work completion clears request blockers"), Blockers.IsEmpty());
	TestTrue(TEXT("Day can request end before writing is submitted"), Flow->CanEndCurrentDay());
	TestTrue(TEXT("Cleared request blockers open end-day writing"), Flow->RequestEndCurrentDay());

	TestTrue(TEXT("Select event default"), Writing->SelectOption(TEXT("Event"), TEXT("Event.Default")));
	TestTrue(TEXT("Select people default"), Writing->SelectOption(TEXT("People"), TEXT("People.Default")));
	TestTrue(TEXT("Select judgement default"), Writing->SelectOption(TEXT("Judgement"), TEXT("Judgement.Default")));
	FSubmittedDailyRecord Record;
	TestTrue(TEXT("Daily writing submits"), Writing->SubmitCurrentDay(Record));
	TestEqual(TEXT("Writing submission seals the day for sleep"), Flow->Phase, EStoryDayPhase::AwaitingSleep);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayFlowEndDayRequestPhasesTest,
	"Dispatch.Story.DayFlow.EndDayRequestPhases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayFlowEndDayRequestPhasesTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay();
	if (!Flow || !Writing || !State || !Day)
	{
		return false;
	}

	Day->RequiredWorkCount = 1;
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions.Add(TSoftObjectPtr<UDayDefinition>(Day));
	TestTrue(TEXT("Day starts in free-play"), Flow->StartDayFlow(1));
	TestFalse(TEXT("Incomplete required work rejects the end-day request"), Flow->RequestEndCurrentDay());
	TestEqual(TEXT("Rejected request preserves free-play"), Flow->Phase, EStoryDayPhase::PlayingDay);
	TestTrue(TEXT("Free-play draft can select event default"), Writing->SelectOption(TEXT("Event"), TEXT("Event.Default")));
	TestTrue(TEXT("Free-play draft can select people default"), Writing->SelectOption(TEXT("People"), TEXT("People.Default")));
	TestTrue(TEXT("Free-play draft can select judgement default"), Writing->SelectOption(TEXT("Judgement"), TEXT("Judgement.Default")));
	FSubmittedDailyRecord PrematureRecord;
	TestFalse(TEXT("Writing cannot commit before the end-day request"), Writing->SubmitCurrentDay(PrematureRecord));

	Flow->RegisterCompletedWork(TEXT("Work.Required"));
	TestTrue(TEXT("Completed required work can request end day"), Flow->RequestEndCurrentDay());
	TestEqual(TEXT("End-day request enters resolving/writing phase"), Flow->Phase, EStoryDayPhase::ResolvingDay);
	TestTrue(TEXT("Unsubmitted end-day request can be cancelled"), Flow->CancelEndDayRequest());
	TestEqual(TEXT("Cancellation returns to free-play"), Flow->Phase, EStoryDayPhase::PlayingDay);
	TestFalse(TEXT("Cancellation closes writing submission again"), Writing->SubmitCurrentDay(PrematureRecord));
	TestTrue(TEXT("Cancelled request can be opened again"), Flow->RequestEndCurrentDay());

	FSubmittedDailyRecord Record;
	TestTrue(TEXT("Writing submits during the end-day request"), Writing->SubmitCurrentDay(Record));
	TestFalse(TEXT("Committed writing prevents cancelling the end-day request"), Flow->CancelEndDayRequest());
	TestEqual(TEXT("Committed writing enters the awaiting-sleep phase"), Flow->Phase, EStoryDayPhase::AwaitingSleep);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayFlowSleepTransactionTest,
	"Dispatch.Story.DayFlow.SleepTransaction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayFlowSleepTransactionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	auto SubmitWriting = [this](UDailyWritingSubsystem* Writing)
	{
		TestTrue(TEXT("Select event default"), Writing->SelectOption(TEXT("Event"), TEXT("Event.Default")));
		TestTrue(TEXT("Select people default"), Writing->SelectOption(TEXT("People"), TEXT("People.Default")));
		TestTrue(TEXT("Select judgement default"), Writing->SelectOption(TEXT("Judgement"), TEXT("Judgement.Default")));
		FSubmittedDailyRecord Record;
		return Writing->SubmitCurrentDay(Record);
	};

	{
		FAutomationEditorCommonUtils::CreateNewMap();
		UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
		UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
		UDayDefinition* DayOne = MakeDay();
		UDayDefinition* DayTwo = MakeDay();
		DayTwo->DayNumber = 2;
		Writing->SetDependenciesForTesting(nullptr, nullptr, State);
		Flow->SetWritingSubsystemForTesting(Writing);
		Flow->DayDefinitions = {DayOne, DayTwo};
		Flow->MaxDays = 2;
		TestTrue(TEXT("Two-day flow starts"), Flow->StartDayFlow(1));
		TestTrue(TEXT("End-day request opens writing phase"), Flow->RequestEndCurrentDay());
		TestTrue(TEXT("Day-one writing submits"), SubmitWriting(Writing));
		TestEqual(TEXT("Submitted day waits for sleep"), Flow->Phase, EStoryDayPhase::AwaitingSleep);
		TestTrue(TEXT("Sleep transaction advances to day two"), Flow->TrySleepAndAdvanceDay());
		TestEqual(TEXT("Successful sleep advances exactly one day"), Flow->CurrentDay, 2);
		TestEqual(TEXT("Successful sleep restores free-play"), Flow->Phase, EStoryDayPhase::PlayingDay);
		TestFalse(TEXT("Repeated sleep cannot advance again"), Flow->TrySleepAndAdvanceDay());
		TestEqual(TEXT("Repeated sleep preserves day two"), Flow->CurrentDay, 2);
	}

	{
		FAutomationEditorCommonUtils::CreateNewMap();
		UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
		UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
		UDayDefinition* DayOne = MakeDay();
		Writing->SetDependenciesForTesting(nullptr, nullptr, State);
		Flow->SetWritingSubsystemForTesting(Writing);
		Flow->DayDefinitions = {DayOne};
		Flow->MaxDays = 2;
		TestTrue(TEXT("Missing-next-day flow starts"), Flow->StartDayFlow(1));
		TestTrue(TEXT("Missing-next-day request opens"), Flow->RequestEndCurrentDay());
		TestTrue(TEXT("Missing-next-day writing submits"), SubmitWriting(Writing));
		TestFalse(TEXT("Missing next day rejects the sleep transaction"), Flow->TrySleepAndAdvanceDay());
		TestEqual(TEXT("Failed sleep preserves the current day"), Flow->CurrentDay, 1);
		TestEqual(TEXT("Failed sleep restores a sealed awaiting-sleep phase"),
			Flow->Phase, EStoryDayPhase::AwaitingSleep);
	}

	{
		FAutomationEditorCommonUtils::CreateNewMap();
		UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
		UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
		UDayDefinition* FinalDay = MakeDay();
		Writing->SetDependenciesForTesting(nullptr, nullptr, State);
		Flow->SetWritingSubsystemForTesting(Writing);
		Flow->DayDefinitions = {FinalDay};
		Flow->MaxDays = 1;
		TestTrue(TEXT("Final-day flow starts"), Flow->StartDayFlow(1));
		TestTrue(TEXT("Final-day request opens"), Flow->RequestEndCurrentDay());
		TestTrue(TEXT("Final-day writing submits"), SubmitWriting(Writing));
		TestTrue(TEXT("Final-day sleep enters the ending"), Flow->TrySleepAndAdvanceDay());
		TestEqual(TEXT("Final-day sleep never creates day two"), Flow->CurrentDay, 1);
		TestEqual(TEXT("Final-day sleep enters EndingGame"), Flow->Phase, EStoryDayPhase::EndingGame);
		TestFalse(TEXT("Repeated final-day sleep is ignored"), Flow->TrySleepAndAdvanceDay());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayFlowDirectorEndRequestTest,
	"Dispatch.Story.DayFlow.DirectorEndRequest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayFlowDirectorEndRequestTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	AStoryDirector* Director = World ? World->SpawnActor<AStoryDirector>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay();
	if (!Flow || !Director || !Writing || !State || !Day)
	{
		return false;
	}
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions = {Day};
	TestTrue(TEXT("Director request fixture starts"), Flow->StartDayFlow(1));
	TestTrue(TEXT("StateTree-compatible Director end call requests end day"), Director->TryEndStoryDay());
	TestEqual(TEXT("Director end call opens writing instead of transition"),
		Flow->Phase, EStoryDayPhase::ResolvingDay);
	TestEqual(TEXT("Director end call never changes the day"), Flow->CurrentDay, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayFlowDirectorCompleteTransactionTest,
	"Dispatch.Story.DayFlow.DirectorCompleteTransaction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayFlowDirectorCompleteTransactionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	AStoryDirector* Director = World ? World->SpawnActor<AStoryDirector>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDayDefinition* DayOne = MakeDay();
	UDayDefinition* DayTwo = MakeDay();
	DayTwo->DayNumber = 2;
	if (!Flow || !Director || !Writing || !State || !DayOne || !DayTwo)
	{
		return false;
	}
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions = {DayOne, DayTwo};
	Flow->MaxDays = 2;
	TestTrue(TEXT("Director complete fixture starts"), Flow->StartDayFlow(1));
	TestTrue(TEXT("Director requests end-day writing"), Director->TryEndStoryDay());
	for (const FDailyWritingSection& Section : DayOne->DailyWriting.Sections)
	{
		TestTrue(TEXT("Director complete option selects"),
			Writing->SelectOption(Section.SectionID, Section.Options[0].OptionID));
	}
	FSubmittedDailyRecord Record;
	TestTrue(TEXT("Director complete writing submits"), Writing->SubmitCurrentDay(Record));
	TestTrue(TEXT("StateTree-compatible complete call executes atomic sleep"),
		Director->CompleteStoryDayTransition());
	TestEqual(TEXT("Director complete advances exactly one day"), Flow->CurrentDay, 2);
	TestFalse(TEXT("Repeated Director complete cannot advance again"),
		Director->CompleteStoryDayTransition());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayFlowWritingSessionGateTest,
	"Dispatch.Story.DayFlow.WritingSessionGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayFlowWritingSessionGateTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	AStoryDirector* Director = World ? World->SpawnActor<AStoryDirector>() : nullptr;
	AWritingDesk* Desk = World ? World->SpawnActor<AWritingDesk>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UDailyWritingSubsystem* Writing = NewObject<UDailyWritingSubsystem>(GameInstance);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UDayDefinition* Day = MakeDay();
	if (!Flow || !Director || !Desk || !Writing || !State || !Day)
	{
		return false;
	}
	Writing->SetDependenciesForTesting(nullptr, nullptr, State);
	Flow->SetWritingSubsystemForTesting(Writing);
	Flow->DayDefinitions = {Day};
	TestTrue(TEXT("Writing-session fixture starts"), Flow->StartDayFlow(1));
	TestFalse(TEXT("Writing desk stays closed during free-play"), Desk->CanStartWritingSession());
	TestTrue(TEXT("Director opens end-day writing"), Director->TryEndStoryDay());
	TestTrue(TEXT("Writing desk opens only during resolving"), Desk->CanStartWritingSession());
	for (const FDailyWritingSection& Section : Day->DailyWriting.Sections)
	{
		TestTrue(TEXT("Writing-session option selects"),
			Writing->SelectOption(Section.SectionID, Section.Options[0].OptionID));
	}
	FSubmittedDailyRecord Record;
	TestTrue(TEXT("Writing-session record submits"), Writing->SubmitCurrentDay(Record));
	TestFalse(TEXT("Sealed day cannot reopen the writing desk"), Desk->CanStartWritingSession());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCampaignDayFlowConfigurationTest,
	"Dispatch.Story.DayFlow.CampaignConfiguration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCampaignDayFlowConfigurationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	TestNotNull(TEXT("Day flow manager spawns"), Flow);
	if (!Flow)
	{
		return false;
	}

	UDayDefinition* LegacyDay = MakeLegacyDay(1);
	UDayDefinition* CampaignDayOne = MakeLegacyDay(1);
	UDayDefinition* CampaignDayTwo = MakeLegacyDay(2);
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Days = {CampaignDayOne, CampaignDayTwo};
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->ContentCatalog = Catalog;
	Campaign->MaxDays = 2;

	Flow->DayDefinitions = {LegacyDay};
	Flow->MaxDays = 1;
	TestTrue(TEXT("Campaign can configure a day flow before it starts"), Flow->ConfigureCampaign(Campaign));
	TestEqual(TEXT("Campaign supplies the effective maximum day"), Flow->GetEffectiveMaxDays(), 2);
	TestTrue(TEXT("Configured flow starts from the campaign catalog"), Flow->StartDayFlow(1));
	TestEqual(TEXT("Campaign day overrides the conflicting legacy day"),
		Flow->GetCurrentDefinition(), CampaignDayOne);
	TestFalse(TEXT("A running flow rejects switching its campaign source"), Flow->ConfigureCampaign(Campaign));
	TestTrue(TEXT("Campaign day can request end"), Flow->TryEndCurrentDay());
	TestTrue(TEXT("Campaign maximum allows atomic sleep past the legacy maximum"), Flow->TrySleepAndAdvanceDay());
	TestEqual(TEXT("Transition loads the next campaign catalog day"),
		Flow->GetCurrentDefinition(), CampaignDayTwo);
	TestEqual(TEXT("Campaign transition advances exactly once"), Flow->CurrentDay, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDayFlowDueReturnTest,
	"Dispatch.Story.DayFlow.CommissionDueReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDayFlowDueReturnTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::DailyWritingFlowTests;
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	ADayFlowManager* Flow = World ? World->SpawnActor<ADayFlowManager>() : nullptr;
	AStoryDirector* Director = World ? World->SpawnActor<AStoryDirector>() : nullptr;
	ANPCCharacter* NPC = World ? World->SpawnActor<ANPCCharacter>() : nullptr;
	UCommissionSubsystem* Commissions = GameInstance->GetSubsystem<UCommissionSubsystem>();
	if (!Flow || !Director || !NPC || !Commissions)
	{
		return false;
	}

	Flow->DayDefinitions = {MakeLegacyDay(1), MakeLegacyDay(2), MakeLegacyDay(3)};
	Flow->MaxDays = 3;
	TestTrue(TEXT("Day flow starts on day one"), Flow->StartDayFlow(1));
	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.DayFlow.Returner");
	UCommissionDefinition* Definition = NewObject<UCommissionDefinition>();
	Definition->CommissionID = TEXT("Commission.DayFlow.Return");
	Definition->Display.QuestTitle = FText::FromString(TEXT("Day flow return"));
	Definition->AllowedPreparationTypes = {ECommissionPreparationType::Item};
	Definition->ExecutionDays = 2;
	Definition->DefaultOutcomeID = TEXT("Outcome.DayFlow.Return");
	FCommissionBranchRule Branch;
	Branch.OutcomeID = Definition->DefaultOutcomeID;
	Branch.Outcome.OutcomeID = Definition->DefaultOutcomeID;
	Definition->Branches.Add(Branch);
	TestTrue(TEXT("Day-flow commission draft begins"),
		Commissions->BeginDraftFromDefinition(Definition, NPC));
	FCommissionInstance Dispatched;
	TestTrue(TEXT("Day-flow commission dispatches"), Commissions->ConfirmDispatch(Dispatched));

	TestTrue(TEXT("Day one can request end"), Flow->TryEndCurrentDay());
	TestTrue(TEXT("First sleep reaches day two"), Flow->TrySleepAndAdvanceDay());
	FCommissionInstance Stored;
	TestTrue(TEXT("Day-two commission remains queryable"),
		Commissions->FindCommissionInstance(Dispatched.InstanceID, Stored));
	TestEqual(TEXT("Day-two commission remains active"), Stored.State, ECommissionInstanceState::Active);
	TestTrue(TEXT("Day two can request end"), Flow->TryEndCurrentDay());
	TestTrue(TEXT("Second sleep reaches day three"), Flow->TrySleepAndAdvanceDay());
	TestTrue(TEXT("Day-three commission remains queryable"),
		Commissions->FindCommissionInstance(Dispatched.InstanceID, Stored));
	TestEqual(TEXT("DayFlow processes due returns before play resumes"),
		Stored.State, ECommissionInstanceState::ReadyToResolve);
	TestEqual(TEXT("DayFlow exposes the returned commission for report"),
		Commissions->GetAwaitingReportInstances().Num(), 1);

	NPC->Destroy();
	Director->Destroy();
	Flow->Destroy();
	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
