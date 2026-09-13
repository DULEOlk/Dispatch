#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Narrative/StoryGameplayBridgeComponent.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/StoryDirector.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryGameplayBridgeClueTest, "Dispatch.Narrative.GameplayBridge.Clue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryGameplayBridgeClueTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->InitializeStandalone();
	UWorld* World = GI->GetWorld();
	if (!TestNotNull(TEXT("Standalone world"), World)) return false;
	AActor* Owner = World->SpawnActor<AActor>();
	UStoryGameplayBridgeComponent* Bridge = NewObject<UStoryGameplayBridgeComponent>(Owner);
	Owner->AddInstanceComponent(Bridge);
	Bridge->RegisterComponent();
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->CampaignID = TEXT("Bridge");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>();
	UClueDefinition* Clue = NewObject<UClueDefinition>();
	Clue->ClueID = TEXT("Evidence");
	Clue->Title = FText::FromString(TEXT("Evidence"));
	Campaign->ContentCatalog->Clues.Add(Clue);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>();
	Episode->EpisodeID = TEXT("FirstDay");
	Episode->DayNumber = 1;
	Episode->DefaultEntryID = TEXT("Wait");
	FNarrativeNodeDefinition Wait;
	Wait.NodeID = TEXT("Wait");
	Wait.Action.Type = ENarrativeActionType::WaitForClue;
	Wait.Action.ContentAsset = Clue;
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("ToEnd"); Next.NextNodeID = TEXT("End"); Next.bDefault = true;
	Wait.Transitions.Add(Next);
	FNarrativeNodeDefinition End;
	End.NodeID = TEXT("End"); End.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {Wait, End};
	FNarrativeEpisodeExitDefinition Exit; Exit.ExitID = TEXT("Done"); Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode; Campaign->Episodes.Add(Episode);
	FNarrativeTriggerDefinition Trigger;
	Trigger.RuleID = TEXT("Observed");
	Trigger.EventKey.Type = EStoryFactType::ClueCollected; Trigger.EventKey.SourceAsset = Clue;
	FNarrativeEffect Effect;
	Effect.Key.SourceAsset = Episode; Effect.Key.SubID = TEXT("Investigated");
	Effect.Value = FStoryFactValue::MakeBool(true);
	Trigger.Effects.Add(Effect); Episode->Triggers.Add(Trigger);
	FText Error;
	TestTrue(TEXT("Campaign bridge starts"), Bridge->StartCampaign(Campaign, Error));
	UNarrativeRuntimeSubsystem* Runtime = GI->GetSubsystem<UNarrativeRuntimeSubsystem>();
	UClueSubsystem* Clues = GI->GetSubsystem<UClueSubsystem>();
	TestTrue(TEXT("Await actual clue"), Runtime->IsWaitingForAction());
	TestTrue(TEXT("Real clue operation reads campaign catalog"), Clues->CollectClueWithContext(TEXT("Evidence"), 1, NAME_None, NAME_None));
	TestTrue(TEXT("Source transaction finishes before story advances"), Runtime->IsWaitingForAction());
	TestTrue(TEXT("Gameplay event flush succeeds"), Bridge->FlushGameplayEvents());
	TestTrue(TEXT("Actual collection fires configured trigger"), Runtime->GetFactLedger().HasFact(Effect.Key));
	TestEqual(TEXT("Wait completes without manual action result"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	const int32 History = Runtime->GetFactLedger().GetHistory().Num();
	Clues->CollectClue(TEXT("Evidence"));
	Bridge->FlushGameplayEvents();
	TestEqual(TEXT("Repeated collection does not replay event"), Runtime->GetFactLedger().GetHistory().Num(), History);
	Bridge->StopCampaign();
	TestNull(TEXT("Stopping restores prior catalog"), Clues->GetContentCatalog());
	TestEqual(TEXT("Stopping invalidates runtime"), Runtime->GetRunState(), ENarrativeNodeRunState::Idle);
	FNarrativeCondition HasExisting;
	HasExisting.Key = Trigger.EventKey;
	FNarrativeConditionSet ExistingSet; ExistingSet.AllConditions.Add(HasExisting);
	Episode->Nodes[0].EntryConditionAlternatives.Add(ExistingSet);
	TestTrue(TEXT("Restart observes already collected clue"), Bridge->StartCampaign(Campaign, Error));
	TestEqual(TEXT("Existing clue does not deadlock wait"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	TestFalse(TEXT("Snapshot does not replay trigger rewards"), Runtime->GetFactLedger().HasFact(Effect.Key));
	Bridge->StopCampaign();
	UClueDefinition* ClueB = NewObject<UClueDefinition>();
	ClueB->ClueID = TEXT("EvidenceB"); ClueB->Title = FText::FromString(TEXT("B"));
	Campaign->ContentCatalog->Clues.Add(ClueB);
	FNarrativeNodeDefinition WaitB = Wait;
	WaitB.NodeID = TEXT("WaitB"); WaitB.Action.ContentAsset = ClueB;
	Episode->Nodes[0].Transitions[0].NextNodeID = TEXT("WaitB");
	Episode->Nodes.Add(WaitB);
	Episode->Triggers[0].EventKey.SourceAsset = ClueB;
	const FDelegateHandle RequestHandle = Runtime->OnNarrativeActionRequestedNative().AddLambda(
		[Clues](const FNarrativeActionRequest& Request)
		{
			if (Request.NodeID == TEXT("WaitB")) Clues->CollectClueWithContext(TEXT("EvidenceB"), 1, NAME_None, NAME_None);
		});
	TestTrue(TEXT("Reentrant collection at next wait starts"), Bridge->StartCampaign(Campaign, Error));
	TestTrue(TEXT("New occurrence waits for its trigger processing"), Runtime->IsWaitingForAction());
	TestTrue(TEXT("Deferred reentrant event flushes"), Bridge->FlushGameplayEvents());
	TestTrue(TEXT("Reentrant discovery trigger is not skipped"), Runtime->GetFactLedger().HasFact(Effect.Key));
	TestEqual(TEXT("Both waits complete"), Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	Runtime->OnNarrativeActionRequestedNative().Remove(RequestHandle);
	Bridge->StopCampaign();
	FNarrativeCondition Missing;
	Missing.Key = Effect.Key; Missing.Key.SubID = TEXT("NotYetKnown");
	FNarrativeConditionSet MissingSet; MissingSet.AllConditions.Add(Missing);
	Episode->Nodes[1].EntryConditionAlternatives.Add(MissingSet);
	TestFalse(TEXT("Unsatisfied continuation fails startup honestly"), Bridge->StartCampaign(Campaign, Error));
	TestFalse(TEXT("Startup failure has a diagnostic"), Error.IsEmpty());
	TestFalse(TEXT("Failed start rolls back active bridge"), Bridge->IsCampaignActive());
	TestFalse(TEXT("Inactive flush cannot erase diagnostic"), Bridge->FlushGameplayEvents());
	TestFalse(TEXT("Diagnostic retained"), Bridge->GetLastError().IsEmpty());
	Episode->Nodes[1].EntryConditionAlternatives.Reset();
	UDayDefinition* CampaignDay = NewObject<UDayDefinition>();
	CampaignDay->DayNumber = 1;
	CampaignDay->bAllowLegacyDayWithoutWriting = true;
	Campaign->ContentCatalog->Days.Add(CampaignDay);
	Campaign->MaxDays = 2;
	ADayFlowManager* DayFlow = World->SpawnActor<ADayFlowManager>();
	DayFlow->MaxDays = 1;
	AStoryDirector* Director = World->SpawnActor<AStoryDirector>();
	Director->Campaign = Campaign;
	TestTrue(TEXT("Director starts campaign without legacy root"), Director->StartStoryFlow());
	TestEqual(TEXT("Director configures day flow from the campaign"), DayFlow->GetEffectiveMaxDays(), 2);
	TestTrue(TEXT("Director starts the campaign-authored day"), Director->StartStoryDay(1));
	TestEqual(TEXT("Director day flow uses the campaign catalog"), DayFlow->GetCurrentDefinition(), CampaignDay);
	TestFalse(TEXT("Second bridge cannot take over active runtime"), Bridge->StartCampaign(Campaign, Error));
	Bridge->StopCampaign();
	TestTrue(TEXT("Non-owner stop preserves director session"), Director->IsStoryFlowRunning());
	Director->StopStoryFlow();
	TestFalse(TEXT("Director stop closes campaign"), Director->IsStoryFlowRunning());
	Director->Destroy();
	Owner->Destroy();
	GI->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDirectorCampaignRollbackTest,
	"Dispatch.Narrative.GameplayBridge.DirectorCampaignRollback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDirectorCampaignRollbackTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->InitializeStandalone();
	UWorld* World = GI->GetWorld();
	if (!TestNotNull(TEXT("Standalone world"), World)) return false;
	ADayFlowManager* DayFlow = World->SpawnActor<ADayFlowManager>();
	AStoryDirector* Director = World->SpawnActor<AStoryDirector>();
	UStoryCampaignDefinition* InvalidCampaign = NewObject<UStoryCampaignDefinition>();
	InvalidCampaign->CampaignID = TEXT("InvalidRollback");
	InvalidCampaign->ContentCatalog = NewObject<UStoryContentCatalog>();
	InvalidCampaign->MaxDays = 2;
	DayFlow->MaxDays = 1;
	Director->Campaign = InvalidCampaign;
	AddExpectedError(TEXT("Campaign did not start:"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Invalid Campaign startup fails"), Director->StartStoryFlow());
	TestEqual(TEXT("Failed startup restores the legacy day limit"), DayFlow->GetEffectiveMaxDays(), 1);
	Director->Destroy();
	DayFlow->Destroy();
	GI->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
