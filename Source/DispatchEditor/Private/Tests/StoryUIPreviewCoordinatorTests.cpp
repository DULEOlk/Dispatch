#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "PlayInEditorDataTypes.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryUIPreviewCoordinator.h"
#include "UObject/Package.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Writing/DailyWritingSubsystem.h"
#include "UnrealEdGlobals.h"

namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests
{
constexpr double PreviewTimeoutSeconds = 60.0;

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

void MakeValidDay(UDayDefinition* Day)
{
	Day->DayNumber = 7;
	Day->DayTitle = FText::FromString(TEXT("Coordinator Preview Day"));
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

UGameInstance* FindPIEGameInstance()
{
	if (GEngine == nullptr)
	{
		return nullptr;
	}

	for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
	{
		if (WorldContext.WorldType != EWorldType::PIE || WorldContext.OwningGameInstance == nullptr
			|| WorldContext.RunAsDedicated)
		{
			continue;
		}

		UGameInstance* GameInstance = WorldContext.OwningGameInstance;
		UWorld* World = GameInstance->GetWorld();
		if (World == nullptr)
		{
			continue;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PlayerController = It->Get();
			if (PlayerController != nullptr && PlayerController->IsLocalController())
			{
				return GameInstance;
			}
		}
	}
	return nullptr;
}

struct FPreviewTestContext
{
	UPackage* Package = nullptr;
	UStoryCampaignDefinition* Campaign = nullptr;
	UStoryContentCatalog* Catalog = nullptr;
	UDayDefinition* Day = nullptr;
	UClueDefinition* ClueA = nullptr;
	UClueDefinition* ClueB = nullptr;
	TUniquePtr<FStoryUIPreviewCoordinator> Coordinator;
	TArray<EStoryUIPreviewState> ObservedStates;

	FPreviewTestContext()
	{
		const FString PackageName = FString::Printf(
			TEXT("/Temp/DispatchStoryUIPreviewCoordinatorTests_%llu"),
			static_cast<uint64>(FPlatformTime::Cycles64()));
		Package = CreatePackage(*PackageName);
		Package->AddToRoot();

		Campaign = NewObject<UStoryCampaignDefinition>(
			Package, TEXT("Campaign"), RF_Public | RF_Standalone | RF_Transient);
		Catalog = NewObject<UStoryContentCatalog>(
			Package, TEXT("Catalog"), RF_Public | RF_Standalone | RF_Transient);
		Day = NewObject<UDayDefinition>(
			Package, TEXT("Day"), RF_Public | RF_Standalone | RF_Transient);
		ClueA = NewObject<UClueDefinition>(
			Package, TEXT("ClueA"), RF_Public | RF_Standalone | RF_Transient);
		ClueB = NewObject<UClueDefinition>(
			Package, TEXT("ClueB"), RF_Public | RF_Standalone | RF_Transient);

		Campaign->ContentCatalog = Catalog;
		MakeValidDay(Day);
		MakeValidClue(ClueA, TEXT("Clue.Preview.A"), TEXT("Preview A"));
		MakeValidClue(ClueB, TEXT("Clue.Preview.B"), TEXT("Preview B"));
		Catalog->Days = {Day};
		Catalog->Clues = {ClueA, ClueB};
		Package->SetDirtyFlag(false);

		Coordinator = MakeUnique<FStoryUIPreviewCoordinator>();
		Coordinator->OnPreviewStateChanged().AddLambda([this](const EStoryUIPreviewState State)
		{
			ObservedStates.Add(State);
		});
	}

	~FPreviewTestContext()
	{
		Coordinator.Reset();
		Package->RemoveFromRoot();
	}

	FStoryCluePreviewRequest MakeValidRequest() const
	{
		FStoryCluePreviewRequest Request;
		Request.Campaign = Campaign;
		Request.Day = Day;
		Request.CollectedClues = {ClueA, ClueB};
		Request.NotebookWidgetClass = UPlayerNotebookWidget::StaticClass();
		Request.PreviewMap = FSoftObjectPath(
			TEXT("/Game/Developers/StoryPreview/L_StoryUIPreview.L_StoryUIPreview"));
		return Request;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStartPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStartPreviewCommand::Update()
{
	if (GUnrealEd == nullptr || GUnrealEd->IsPlaySessionInProgress())
	{
		Test->AddError(TEXT("Lifecycle test requires an idle editor play session."));
		return true;
	}

	const FStoryCluePreviewRequest Request = Context->MakeValidRequest();
	Test->TestTrue(TEXT("Preview starts"), Context->Coordinator->StartCluePreview(Request));
	Test->TestEqual(
		TEXT("Start enters Starting state"),
		Context->Coordinator->GetState(),
		EStoryUIPreviewState::Starting);
	Test->TestTrue(TEXT("Starting counts as an owned preview run"), Context->Coordinator->IsPreviewRunning());
	Test->TestFalse(
		TEXT("A duplicate start is refused"),
		Context->Coordinator->StartCluePreview(Request));
	Test->TestEqual(
		TEXT("Duplicate refusal does not take the active run out of Starting"),
		Context->Coordinator->GetState(),
		EStoryUIPreviewState::Starting);
	Test->TestFalse(
		TEXT("Request assets remain clean while PIE is requested"),
		Context->Campaign->GetOutermost()->IsDirty());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForPreviewRunningCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForPreviewRunningCommand::Update()
{
	if (Context->Coordinator->GetState() == EStoryUIPreviewState::Running)
	{
		return true;
	}
	if (Context->Coordinator->GetState() == EStoryUIPreviewState::Failed)
	{
		Test->AddError(FString::Printf(
			TEXT("Preview failed while waiting to run: %s"),
			*Context->Coordinator->GetLastError().ToString()));
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for the isolated PIE preview to reach Running."));
		Context->Coordinator->StopPreview();
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FInspectPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FInspectPreviewCommand::Update()
{
	UGameInstance* PIEGameInstance = FindPIEGameInstance();
	Test->TestNotNull(TEXT("A PIE GameInstance exists"), PIEGameInstance);
	if (PIEGameInstance == nullptr)
	{
		return true;
	}

	UClueSubsystem* PIEClues = PIEGameInstance->GetSubsystem<UClueSubsystem>();
	UDailyWritingSubsystem* PIEWriting = PIEGameInstance->GetSubsystem<UDailyWritingSubsystem>();
	Test->TestNotNull(TEXT("PIE owns a clue subsystem"), PIEClues);
	Test->TestNotNull(TEXT("PIE owns a writing subsystem"), PIEWriting);
	if (PIEClues != nullptr)
	{
		Test->TestTrue(TEXT("PIE clue A is collected"), PIEClues->HasClue(TEXT("Clue.Preview.A")));
		Test->TestTrue(TEXT("PIE clue B is collected"), PIEClues->HasClue(TEXT("Clue.Preview.B")));

		const TArray<FCollectedClueRecord> Records = PIEClues->GetCollectedClueRecords();
		const bool bEveryRecordHasPreviewContext = Records.Num() == 2
			&& Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
			{
				return Record.ClueID == TEXT("Clue.Preview.A")
					&& Record.AcquiredDay == 7
					&& Record.SourceID == TEXT("Editor.UIPreview")
					&& Record.CommissionID.IsNone();
			})
			&& Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
			{
				return Record.ClueID == TEXT("Clue.Preview.B")
					&& Record.AcquiredDay == 7
					&& Record.SourceID == TEXT("Editor.UIPreview")
					&& Record.CommissionID.IsNone();
			});
		Test->TestTrue(TEXT("Only the selected clues receive preview acquisition context"), bEveryRecordHasPreviewContext);
	}
	if (PIEWriting != nullptr)
	{
		Test->TestEqual(TEXT("PIE writing day"), PIEWriting->GetCurrentDay(), 7);
	}

	UPlayerNotebookWidget* Notebook = Context->Coordinator->GetActiveNotebookForTesting();
	Test->TestNotNull(TEXT("Real notebook is in the PIE viewport"), Notebook);
	if (Notebook != nullptr)
	{
		Test->TestTrue(TEXT("Notebook was added to a viewport"), Notebook->IsInViewport());
		Test->TestTrue(TEXT("Notebook belongs to the PIE world"), Notebook->GetWorld() != nullptr
			&& Notebook->GetWorld()->WorldType == EWorldType::PIE);
	}

	Test->TestEqual(TEXT("Coordinator reaches Running"), Context->Coordinator->GetState(), EStoryUIPreviewState::Running);
	Test->TestFalse(TEXT("Editor/request assets were not modified"), Context->Campaign->GetOutermost()->IsDirty());
	Test->TestTrue(TEXT("Starting was broadcast"), Context->ObservedStates.Contains(EStoryUIPreviewState::Starting));
	Test->TestTrue(TEXT("Running was broadcast"), Context->ObservedStates.Contains(EStoryUIPreviewState::Running));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStopPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStopPreviewCommand::Update()
{
	Context->Coordinator->StopPreview();
	Test->TestEqual(TEXT("Stop enters Stopping state"), Context->Coordinator->GetState(), EStoryUIPreviewState::Stopping);
	Test->TestTrue(TEXT("Stopping still counts as an owned preview run"), Context->Coordinator->IsPreviewRunning());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(
	FEndPreviewExternallyCommand,
	FAutomationTestBase*, Test);

bool FEndPreviewExternallyCommand::Update()
{
	if (GUnrealEd == nullptr || !GUnrealEd->IsPlayingSessionInEditor())
	{
		Test->AddError(TEXT("External EndPIE test requires an active editor play session."));
		return true;
	}
	GUnrealEd->RequestEndPlayMap();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForPreviewStoppedCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForPreviewStoppedCommand::Update()
{
	const bool bEditorSessionIdle = GUnrealEd == nullptr || !GUnrealEd->IsPlaySessionInProgress();
	if (!Context->Coordinator->IsPreviewRunning() && bEditorSessionIdle)
	{
		Test->TestEqual(TEXT("EndPIE returns coordinator to Stopped"), Context->Coordinator->GetState(), EStoryUIPreviewState::Stopped);
		Test->TestNull(TEXT("EndPIE clears the active notebook"), Context->Coordinator->GetActiveNotebookForTesting());
		Test->TestTrue(TEXT("Stopped was broadcast"), Context->ObservedStates.Contains(EStoryUIPreviewState::Stopped));
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for isolated PIE preview cleanup."));
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FRestartPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FRestartPreviewCommand::Update()
{
	Test->TestTrue(
		TEXT("A second preview starts cleanly after EndPIE"),
		Context->Coordinator->StartCluePreview(Context->MakeValidRequest()));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FVerifyLifecycleTransitionsCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FVerifyLifecycleTransitionsCommand::Update()
{
	const TArray<EStoryUIPreviewState> ExpectedStates = {
		EStoryUIPreviewState::Starting,
		EStoryUIPreviewState::Running,
		EStoryUIPreviewState::Stopped,
		EStoryUIPreviewState::Starting,
		EStoryUIPreviewState::Running,
		EStoryUIPreviewState::Stopping,
		EStoryUIPreviewState::Stopped
	};
	Test->TestTrue(
		TEXT("External EndPIE and owned stop broadcast exact lifecycle transitions"),
		Context->ObservedStates == ExpectedStates);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStartFailingPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStartFailingPreviewCommand::Update()
{
	Test->TestTrue(
		TEXT("Failure fixture preview request starts"),
		Context->Coordinator->StartCluePreview(Context->MakeValidRequest()));
	Context->Catalog->Clues.Remove(Context->ClueB);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForFailedPreviewCleanupCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForFailedPreviewCleanupCommand::Update()
{
	const bool bEditorSessionIdle = GUnrealEd == nullptr || !GUnrealEd->IsPlaySessionInProgress();
	if (!Context->Coordinator->IsPreviewRunning() && bEditorSessionIdle)
	{
		Test->TestEqual(
			TEXT("Post-start failure remains Failed after EndPIE"),
			Context->Coordinator->GetState(),
			EStoryUIPreviewState::Failed);
		Test->TestTrue(
			TEXT("Post-start failure remains actionable after a reentrant StopPreview"),
			Context->Coordinator->GetLastError().ToString().Contains(
				Context->ClueB->GetPathName()));
		Test->TestNull(
			TEXT("Failed EndPIE clears the active notebook"),
			Context->Coordinator->GetActiveNotebookForTesting());

		Context->Catalog->Clues = {Context->ClueA, Context->ClueB};
		Test->TestTrue(
			TEXT("A clean preview can restart after post-start failure cleanup"),
			Context->Coordinator->StartCluePreview(Context->MakeValidRequest()));
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for failed preview cleanup."));
		Context->Catalog->Clues = {Context->ClueA, Context->ClueB};
		Context->Coordinator->StopPreview();
		return true;
	}
	return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorRefusalTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.Refusals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorRefusalTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	if (GUnrealEd == nullptr)
	{
		AddError(TEXT("GUnrealEd is required for coordinator tests."));
		return false;
	}
	if (GUnrealEd->IsPlaySessionInProgress())
	{
		AddError(TEXT("Refusal test requires an idle editor play session."));
		return false;
	}

	FStoryUIPreviewCoordinator Coordinator;
	FStoryCluePreviewRequest InvalidRequest;
	TestFalse(TEXT("Invalid requests are refused"), Coordinator.StartCluePreview(InvalidRequest));
	TestEqual(TEXT("Invalid request enters Failed"), Coordinator.GetState(), EStoryUIPreviewState::Failed);
	TestFalse(TEXT("Invalid request never becomes owned"), Coordinator.IsPreviewRunning());
	TestTrue(TEXT("Invalid request reports an actionable error"), !Coordinator.GetLastError().IsEmpty());
	TestFalse(TEXT("Invalid request does not queue PIE"), GUnrealEd->IsPlaySessionInProgress());

	FPreviewTestContext Fixture;
	FRequestPlaySessionParams UnrelatedParams;
	UnrelatedParams.SessionDestination = EPlaySessionDestinationType::InProcess;
	UnrelatedParams.WorldType = EPlaySessionWorldType::PlayInEditor;
	UnrelatedParams.GlobalMapOverride = Fixture.MakeValidRequest().PreviewMap.GetLongPackageName();
	UnrelatedParams.bAllowOnlineSubsystem = false;
	GUnrealEd->RequestPlaySession(UnrelatedParams);
	TestTrue(TEXT("Unrelated PIE request is queued"), GUnrealEd->IsPlaySessionRequestQueued());

	FStoryUIPreviewCoordinator RefusingCoordinator;
	TestFalse(
		TEXT("An unrelated requested PIE session is refused"),
		RefusingCoordinator.StartCluePreview(Fixture.MakeValidRequest()));
	TestEqual(
		TEXT("Unrelated PIE refusal enters Failed"),
		RefusingCoordinator.GetState(),
		EStoryUIPreviewState::Failed);
	TestTrue(
		TEXT("Unrelated PIE refusal explains ownership"),
		RefusingCoordinator.GetLastError().ToString().Contains(TEXT("play session")));
	TestFalse(TEXT("Coordinator does not take ownership of unrelated PIE"), RefusingCoordinator.IsPreviewRunning());

	GUnrealEd->CancelRequestPlaySession();
	TestFalse(TEXT("Test cleanup cancels the unrelated request"), GUnrealEd->IsPlaySessionInProgress());

	{
		FPreviewTestContext ReentrantFixture;
		ReentrantFixture.Coordinator->OnPreviewStateChanged().AddLambda(
			[&ReentrantFixture](const EStoryUIPreviewState State)
			{
				if (State == EStoryUIPreviewState::Starting)
				{
					ReentrantFixture.Coordinator->StopPreview();
				}
			});
		TestFalse(
			TEXT("A reentrant stop cancels StartCluePreview"),
			ReentrantFixture.Coordinator->StartCluePreview(ReentrantFixture.MakeValidRequest()));
		TestEqual(
			TEXT("Reentrant stop leaves the coordinator Stopped"),
			ReentrantFixture.Coordinator->GetState(),
			EStoryUIPreviewState::Stopped);
		TestFalse(
			TEXT("Reentrant stop releases preview ownership"),
			ReentrantFixture.Coordinator->IsPreviewRunning());
		TestFalse(
			TEXT("Reentrant stop leaves no queued PIE request"),
			GUnrealEd->IsPlaySessionInProgress());
	}

	{
		FPreviewTestContext CanceledFixture;
		TestTrue(
			TEXT("Cancelable preview request starts"),
			CanceledFixture.Coordinator->StartCluePreview(CanceledFixture.MakeValidRequest()));
		GUnrealEd->CancelRequestPlaySession();
		TestEqual(
			TEXT("External PIE cancellation enters Failed"),
			CanceledFixture.Coordinator->GetState(),
			EStoryUIPreviewState::Failed);
		TestFalse(
			TEXT("External PIE cancellation releases preview ownership"),
			CanceledFixture.Coordinator->IsPreviewRunning());
		TestTrue(
			TEXT("External PIE cancellation reports an actionable error"),
			CanceledFixture.Coordinator->GetLastError().ToString().Contains(TEXT("canceled")));
		TestTrue(
			TEXT("Preview can restart after external request cancellation"),
			CanceledFixture.Coordinator->StartCluePreview(CanceledFixture.MakeValidRequest()));
		CanceledFixture.Coordinator->StopPreview();
		TestFalse(
			TEXT("Restarted queued preview stops without residue"),
			GUnrealEd->IsPlaySessionInProgress());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorLifecycleTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();

	ADD_LATENT_AUTOMATION_COMMAND(FStartPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPreviewExternallyCommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FRestartPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FVerifyLifecycleTransitionsCommand(Context, this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorFailureCleanupTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.FailureCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorFailureCleanupTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->Coordinator->OnPreviewStateChanged().AddLambda(
		[RawContext = &Context.Get()](const EStoryUIPreviewState State)
		{
			if (State == EStoryUIPreviewState::Failed)
			{
				RawContext->Coordinator->StopPreview();
			}
		});

	ADD_LATENT_AUTOMATION_COMMAND(FStartFailingPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForFailedPreviewCleanupCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	return true;
}

#endif
