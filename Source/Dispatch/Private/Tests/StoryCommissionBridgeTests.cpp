#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Characters/NPCCharacter.h"
#include "Component/NPCInfoComponent.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Quest/ClueDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Narrative/StoryGameplayBridgeComponent.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/StoryDirector.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryCommissionBridgeTest, "Dispatch.Narrative.GameplayBridge.Commission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryCommissionBridgeTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->InitializeStandalone();
	UWorld* World = GI->GetWorld();
	ADayFlowManager* DayFlow = World->SpawnActor<ADayFlowManager>();
	DayFlow->CurrentDay = 1;
	DayFlow->Phase = EStoryDayPhase::PlayingDay;
	AStoryDirector* Director = World->SpawnActor<AStoryDirector>();
	AActor* Owner = World->SpawnActor<AActor>();
	auto* Bridge = NewObject<UStoryGameplayBridgeComponent>(Owner);
	Owner->AddInstanceComponent(Bridge); Bridge->RegisterComponent();
	auto* Runtime = GI->GetSubsystem<UNarrativeRuntimeSubsystem>();
	auto* Commissions = GI->GetSubsystem<UCommissionSubsystem>();
	ANPCCharacter* NPC = World->SpawnActor<ANPCCharacter>();
	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("Hunter");
	auto* Definition = NewObject<UCommissionDefinition>();
	Definition->CommissionID = TEXT("Search");
	Definition->AllowedPreparationTypes = { ECommissionPreparationType::Item };
	Definition->Display.QuestTitle = FText::FromString(TEXT("Search"));
	Definition->DefaultOutcomeID = TEXT("Returned");
	FCommissionBranchRule Branch;
	Branch.OutcomeID = TEXT("Returned"); Branch.Outcome.OutcomeID = TEXT("Returned");
	Definition->Branches.Add(Branch);
	auto* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->CampaignID = TEXT("CommissionBridge");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>();
	Campaign->ContentCatalog->Commissions.Add(Definition);
	auto* Episode = NewObject<UStoryEpisodeDefinition>();
	Episode->EpisodeID = TEXT("Day1"); Episode->DayNumber = 1; Episode->DefaultEntryID = TEXT("Wait");
	auto* Clue = NewObject<UClueDefinition>(); Clue->ClueID = TEXT("Later"); Clue->Title = FText::FromString(TEXT("Later"));
	Campaign->ContentCatalog->Clues.Add(Clue);
	FNarrativeNodeDefinition Wait;
	Wait.NodeID = TEXT("Wait"); Wait.Action.Type = ENarrativeActionType::WaitForClue; Wait.Action.ContentAsset = Clue;
	FNarrativeTransitionDefinition Next; Next.TransitionID = TEXT("ToEnd"); Next.NextNodeID = TEXT("End"); Next.bDefault = true;
	Wait.Transitions.Add(Next);
	Episode->Nodes.Add(Wait);
	FNarrativeNodeDefinition End; End.NodeID = TEXT("End"); End.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes.Add(End);
	FNarrativeEpisodeExitDefinition Exit; Exit.ExitID = TEXT("Done"); Exit.bDefault = true; Episode->Exits.Add(Exit);
	Campaign->Episodes.Add(Episode); Campaign->StartingEpisode = Episode;
	FStoryFactKey StateKey; StateKey.Type = EStoryFactType::CommissionState; StateKey.SourceAsset = Definition;
	FStoryFactKey OutcomeKey; OutcomeKey.Type = EStoryFactType::CommissionOutcome; OutcomeKey.SourceAsset = Definition;
	FStoryFactKey Counter; Counter.Type = EStoryFactType::StoryValue; Counter.SourceAsset = Episode; Counter.SubID = TEXT("Changes");
	FNarrativeTriggerDefinition Rule;
	Rule.RuleID = TEXT("StateChanged"); Rule.EventKey = StateKey; Rule.Repeat = ENarrativeTriggerRepeat::EveryEvent;
	FNarrativeEffect Increment; Increment.Key = Counter; Increment.EffectType = ENarrativeEffectType::AddIntegerFact;
	Increment.Value = FStoryFactValue::MakeInteger(1); Rule.Effects.Add(Increment); Episode->Triggers.Add(Rule);
	FStoryFactKey Returns = Counter; Returns.SubID = TEXT("Returns");
	FNarrativeTriggerDefinition ReturnRule = Rule;
	ReturnRule.RuleID = TEXT("ReturnedOnce"); ReturnRule.EventKey = OutcomeKey;
	ReturnRule.Repeat = ENarrativeTriggerRepeat::OncePerInstance;
	ReturnRule.Effects[0].Key = Returns; Episode->Triggers.Add(ReturnRule);
	FText Error;
	TestTrue(TEXT("Campaign starts"), Bridge->StartCampaign(Campaign, Error));
	AddInfo(Error.ToString());
	TestTrue(TEXT("Real formal draft begins"), Commissions->BeginDraftFromDefinition(Definition, NPC));
	FCommissionInstance Instance;
	TestTrue(TEXT("Real dispatch succeeds"), Commissions->ConfirmDispatch(Instance));
	TestFalse(TEXT("Dispatch notifications are deferred"), Runtime->GetFactLedger().HasFact(StateKey));
	TestTrue(TEXT("Dispatch event flushes"), Bridge->FlushGameplayEvents());
	FStoryFactRecord Fact;
	TestTrue(TEXT("Dispatch publishes state"), Runtime->GetFactLedger().TryGetLatestFact(StateKey, Fact));
	TestEqual(TEXT("Actual active state"), Fact.Value.NameValue, FName(TEXT("Active")));
	TestFalse(TEXT("Locked hidden outcome is not published at departure"), Runtime->GetFactLedger().HasFact(OutcomeKey));
	TestTrue(TEXT("Mark ready succeeds"), Commissions->MarkCommissionReady(Instance.InstanceID));
	TestTrue(TEXT("Ready flush"), Bridge->FlushGameplayEvents());
	Runtime->GetFactLedger().TryGetLatestFact(StateKey, Fact);
	TestEqual(TEXT("Ready is not resolved"), Fact.Value.NameValue, FName(TEXT("ReadyToResolve")));
	TestFalse(TEXT("Ready does not publish outcome"), Runtime->GetFactLedger().HasFact(OutcomeKey));
	FCommissionOutcome Outcome;
	TestTrue(TEXT("Real settlement succeeds"), Commissions->ResolveCommission(Instance.InstanceID, Outcome));
	TestTrue(TEXT("Outcome flush"), Bridge->FlushGameplayEvents());
	Runtime->GetFactLedger().TryGetLatestFact(StateKey, Fact);
	TestEqual(TEXT("Settled state"), Fact.Value.NameValue, FName(TEXT("Resolved")));
	TestTrue(TEXT("Settlement publishes actual outcome"), Runtime->GetFactLedger().TryGetLatestFact(OutcomeKey, Fact));
	TestEqual(TEXT("Outcome identity"), Fact.Value.NameValue, FName(TEXT("Returned")));
	Runtime->GetFactLedger().TryGetLatestFact(Counter, Fact);
	TestEqual(TEXT("Three actual lifecycle transitions fire rules"), Fact.Value.IntegerValue, 3);
	Runtime->GetFactLedger().TryGetLatestFact(Returns, Fact);
	TestEqual(TEXT("Outcome carries a usable dispatch instance identity"), Fact.Value.IntegerValue, 1);
	const int32 HistoryCount = Runtime->GetFactLedger().GetHistory().Num();
	AddExpectedError(TEXT("Instance is not ReadyToResolve"), EAutomationExpectedErrorFlags::Contains, 1);
	TestFalse(TEXT("Duplicate settlement rejected"), Commissions->ResolveCommission(Instance.InstanceID, Outcome));
	Bridge->FlushGameplayEvents();
	TestEqual(TEXT("Duplicate failure produces no story event"), Runtime->GetFactLedger().GetHistory().Num(), HistoryCount);
	ANPCCharacter* SecondNPC = World->SpawnActor<ANPCCharacter>();
	SecondNPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("SecondHunter");
	TestTrue(TEXT("Same commission can have a new executor"), Commissions->BeginDraftFromDefinition(Definition, SecondNPC));
	FCommissionInstance SecondInstance;
	TestTrue(TEXT("Second real dispatch"), Commissions->ConfirmDispatch(SecondInstance));
	Bridge->FlushGameplayEvents();
	Bridge->StopCampaign();
	TestTrue(TEXT("Restart reads actual commission state"), Bridge->StartCampaign(Campaign, Error));
	Runtime->GetFactLedger().TryGetLatestFact(StateKey, Fact);
	TestEqual(TEXT("Snapshot preserves latest transition across instances"), Fact.Value.NameValue, FName(TEXT("Active")));
	TestTrue(TEXT("Existing outcome seeded"), Runtime->GetFactLedger().HasFact(OutcomeKey));
	TestFalse(TEXT("Restart does not replay changes"), Runtime->GetFactLedger().HasFact(Counter));
	TestTrue(TEXT("Second dispatch becomes ready"), Commissions->MarkCommissionReady(SecondInstance.InstanceID));
	TestTrue(TEXT("Second dispatch settles"), Commissions->ResolveCommission(SecondInstance.InstanceID, Outcome));
	Bridge->FlushGameplayEvents();
	Runtime->GetFactLedger().TryGetLatestFact(Returns, Fact);
	TestEqual(TEXT("A new instance still fires once-per-instance rule"), Fact.Value.IntegerValue, 1);
	Bridge->StopCampaign();
	TestTrue(TEXT("Two resolved instances do not invalidate startup"), Bridge->StartCampaign(Campaign, Error));
	TestTrue(TEXT("Repeated outcome snapshot retained"), Runtime->GetFactLedger().HasFact(OutcomeKey));
	TestFalse(TEXT("Repeated snapshots never replay rewards"), Runtime->GetFactLedger().HasFact(Returns));
	ANPCCharacter* ReentrantNPC = World->SpawnActor<ANPCCharacter>();
	ReentrantNPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("ReentrantHunter");
	TestTrue(TEXT("Reentrant commission draft begins"), Commissions->BeginDraftFromDefinition(Definition, ReentrantNPC));
	FCommissionInstance ReentrantInstance;
	TArray<FCommissionInstance> ReentrantDeliveryOrder;
	bool bNestedReadySucceeded = false;
	const FDelegateHandle ReentrantHandle = Commissions->OnStateCommittedNative.AddLambda(
		[Commissions, &ReentrantInstance, &ReentrantDeliveryOrder, &bNestedReadySucceeded](const FCommissionInstance& Committed)
		{
			if (Committed.InstanceID != ReentrantInstance.InstanceID) return;
			if (Committed.State == ECommissionInstanceState::Active)
			{
				bNestedReadySucceeded = Commissions->MarkCommissionReady(Committed.InstanceID);
			}
			ReentrantDeliveryOrder.Add(Committed);
		});
	TestTrue(TEXT("Dispatch can synchronously advance from its Active callback"), Commissions->ConfirmDispatch(ReentrantInstance));
	Commissions->OnStateCommittedNative.Remove(ReentrantHandle);
	TestTrue(TEXT("Nested Ready transition succeeds"), bNestedReadySucceeded);
	TestEqual(TEXT("Observer receives both committed states"), ReentrantDeliveryOrder.Num(), 2);
	if (ReentrantDeliveryOrder.Num() == 2)
	{
		TestEqual(TEXT("Observer receives Active before nested Ready"),
			ReentrantDeliveryOrder[0].State, ECommissionInstanceState::Active);
		TestEqual(TEXT("Observer receives nested Ready second"),
			ReentrantDeliveryOrder[1].State, ECommissionInstanceState::ReadyToResolve);
		TestTrue(TEXT("Observer serials increase with delivery order"),
			ReentrantDeliveryOrder[0].StateChangeSerial < ReentrantDeliveryOrder[1].StateChangeSerial);
	}
	FCommissionInstance LatestInstance;
	TestTrue(TEXT("Source subsystem commits the nested state"),
		Commissions->FindCommissionInstance(ReentrantInstance.InstanceID, LatestInstance));
	TestEqual(TEXT("Source subsystem ends ready"), LatestInstance.State, ECommissionInstanceState::ReadyToResolve);
	TestTrue(TEXT("Reentrant commission events flush"), Bridge->FlushGameplayEvents());
	TestTrue(TEXT("Reentrant state reaches the narrative ledger"), Runtime->GetFactLedger().TryGetLatestFact(StateKey, Fact));
	TestEqual(TEXT("Narrative ledger preserves committed serial order"), Fact.Value.NameValue, FName(TEXT("ReadyToResolve")));
	Bridge->StopCampaign();
	ReentrantNPC->Destroy(); SecondNPC->Destroy(); NPC->Destroy(); Owner->Destroy(); Director->Destroy(); DayFlow->Destroy(); GI->Shutdown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
