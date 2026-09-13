#include "Story/StoryDirector.h"
#include "Story/Narrative/StoryGameplayBridgeComponent.h"
#include "Story/Narrative/StoryActionExecutorComponent.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/Narrative/StoryCampaignDefinition.h"

#include "Components/StateTreeComponent.h"
#include "Component/GuideCommentSystemComponent.h"
#include "Controller/DispatchPlayerController.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "StateTree.h"
#include "StateTreeExecutionTypes.h"
#include "Story/Debug/StoryDebugPreset.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Flow/StoryObjectiveDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryEventBase.h"
#include "TimerManager.h"
#include "Widget/PlayerHUDWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryDirector, Log, All);

AStoryDirector::AStoryDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	StoryStateTreeComponent = CreateDefaultSubobject<UStateTreeComponent>(TEXT("StoryStateTreeComponent"));
	StoryStateTreeComponent->SetStartLogicAutomatically(false);
	GameplayBridge = CreateDefaultSubobject<UStoryGameplayBridgeComponent>(TEXT("GameplayBridge"));
	ActionExecutor = CreateDefaultSubobject<UStoryActionExecutorComponent>(TEXT("ActionExecutor"));
}

void AStoryDirector::BeginPlay()
{
	Super::BeginPlay();
	if (ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		Flow->OnDayStarted.AddUniqueDynamic(this, &AStoryDirector::HandleDayStarted);
		Flow->OnDayEnding.AddUniqueDynamic(this, &AStoryDirector::HandleDayEnding);
		Flow->OnSevenDaysFinished.AddUniqueDynamic(this, &AStoryDirector::HandleSevenDaysFinished);
	}

	if (!Campaign && IsDebugStartEnabled())
	{
		GetWorldTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				StartDebugFromPreset();
			}));
	}
	else if (bStartStoryFlowAutomatically)
	{
		StartStoryFlow();
	}
}

void AStoryDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		Flow->OnDayStarted.RemoveDynamic(this, &AStoryDirector::HandleDayStarted);
		Flow->OnDayEnding.RemoveDynamic(this, &AStoryDirector::HandleDayEnding);
		Flow->OnSevenDaysFinished.RemoveDynamic(this, &AStoryDirector::HandleSevenDaysFinished);
	}
	StopStoryFlow();
	Super::EndPlay(EndPlayReason);
}

bool AStoryDirector::StartStoryFlow()
{
	if (Campaign)
	{
		if (!GameplayBridge) return false;
		if (GameplayBridge->IsCampaignActive()) return true;
		ADayFlowManager* CampaignDayFlow = ResolveDayFlowManager();
		if (CampaignDayFlow && !CampaignDayFlow->ConfigureCampaign(Campaign))
		{
			UE_LOG(LogStoryDirector, Error,
				TEXT("Campaign did not start: DayFlow must be configured before the day begins."));
			return false;
		}
		FText Error;
		UNarrativeRuntimeSubsystem* Runtime = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNarrativeRuntimeSubsystem>() : nullptr;
		if (!Runtime || Runtime->GetActiveCampaign() || !ActionExecutor || !ActionExecutor->StartExecutor(Runtime))
		{
			if (CampaignDayFlow) CampaignDayFlow->ClearCampaignConfiguration(Campaign);
			return false;
		}
		ActionExecutor->AddTickPrerequisiteComponent(GameplayBridge);
		if (!GameplayBridge->StartCampaign(Campaign, Error))
		{
			ActionExecutor->StopExecutor();
			if (CampaignDayFlow) CampaignDayFlow->ClearCampaignConfiguration(Campaign);
			UE_LOG(LogStoryDirector, Error, TEXT("Campaign did not start: %s"), *Error.ToString());
			return false;
		}
		if (StoryStateTreeComponent && StoryStateTreeComponent->IsRunning())
		{
			StoryStateTreeComponent->StopLogic(TEXT("Campaign entry selected"));
		}
		if (!Campaign->RootStateTree.IsNull())
		{
			UStateTree* CampaignRoot = Campaign->RootStateTree.LoadSynchronous();
			if (!StoryStateTreeComponent || !CampaignRoot)
			{
				UE_LOG(LogStoryDirector, Error, TEXT("Campaign did not start: RootStateTree could not be loaded."));
				StopStoryFlow();
				return false;
			}
			StoryStateTreeComponent->SetStateTree(CampaignRoot);
			StoryStateTreeComponent->StartLogic();
			const EStateTreeRunStatus RootStatus = StoryStateTreeComponent->GetStateTreeRunStatus();
			if (RootStatus != EStateTreeRunStatus::Running && RootStatus != EStateTreeRunStatus::Succeeded)
			{
				UE_LOG(LogStoryDirector, Error,
					TEXT("Campaign did not start: RootStateTree ended with status %s."),
					*UEnum::GetValueAsString(RootStatus));
				StopStoryFlow();
				return false;
			}
		}
		return true;
	}
	if (!IsValid(StoryStateTreeComponent) || !IsValid(RootStoryTree))
	{
		UE_LOG(LogStoryDirector, Warning,
			TEXT("Story flow did not start: ComponentValid=%s RootStoryTree=%s."),
			IsValid(StoryStateTreeComponent) ? TEXT("true") : TEXT("false"),
			*GetNameSafe(RootStoryTree));
		return false;
	}
	if (StoryStateTreeComponent->IsRunning())
	{
		StoryStateTreeComponent->StopLogic(TEXT("Restarting story flow"));
	}
	StoryStateTreeComponent->SetStateTree(RootStoryTree);
	StoryStateTreeComponent->StartLogic();
	const bool bRunning = StoryStateTreeComponent->IsRunning();
	if (bRunning)
	{
		UE_LOG(LogStoryDirector, Display,
			TEXT("StartStoryFlow Tree=%s Running=true CurrentDay=%d"),
			*GetNameSafe(RootStoryTree),
			GetCurrentStoryDay());
	}
	else
	{
		UE_LOG(LogStoryDirector, Error,
			TEXT("StartStoryFlow Tree=%s Running=false CurrentDay=%d"),
			*GetNameSafe(RootStoryTree),
			GetCurrentStoryDay());
	}
	return bRunning;
}

void AStoryDirector::StopStoryFlow()
{
	if (ActionExecutor) ActionExecutor->StopExecutor();
	if (GameplayBridge) GameplayBridge->StopCampaign();
	if (IsValid(StoryStateTreeComponent) && StoryStateTreeComponent->IsRunning())
	{
		StoryStateTreeComponent->StopLogic(TEXT("Story flow stopped"));
	}
	if (Campaign)
	{
		if (ADayFlowManager* Flow = ResolveDayFlowManager())
		{
			Flow->ClearCampaignConfiguration(Campaign);
		}
	}
}

bool AStoryDirector::IsStoryFlowRunning() const
{
	return (GameplayBridge && GameplayBridge->IsCampaignActive())
		|| (IsValid(StoryStateTreeComponent) && StoryStateTreeComponent->IsRunning());
}

bool AStoryDirector::SubmitStorySignal(const FStorySignal& Signal)
{
	if (!Signal.Trigger.IsValid())
	{
		UE_LOG(LogStoryDirector, Warning,
			TEXT("SubmitStorySignal rejected an invalid trigger from Source=%s."),
			*Signal.SourceID.ToString());
		return false;
	}

	++SubmittedSignalSerial;
	SubmittedSignalHistory.Emplace(SubmittedSignalSerial, Signal);
	if (SubmittedSignalHistory.Num() > 64)
	{
		SubmittedSignalHistory.RemoveAt(0, SubmittedSignalHistory.Num() - 64);
	}
	LastSubmittedSignal = Signal;
	OnStorySignalSubmitted.Broadcast(Signal);

	if (ADispatchPlayerController* Controller = Cast<ADispatchPlayerController>(
		UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (Controller->GuideCommentSystemComponent)
		{
			Controller->GuideCommentSystemComponent->HandleStorySignal(Signal, this);
		}
	}

	const bool bTreeRunning = StoryStateTreeComponent && StoryStateTreeComponent->IsRunning();
	UE_LOG(LogStoryDirector, Display,
		TEXT("SubmitStorySignal Trigger=%s Source=%s TreeRunning=%s CurrentDay=%d"),
		*Signal.Trigger.ToString(),
		*Signal.SourceID.ToString(),
		bTreeRunning ? TEXT("true") : TEXT("false"),
		GetCurrentStoryDay());

	if (bTreeRunning)
	{
		StoryStateTreeComponent->SendStateTreeEvent(Signal.Trigger, FConstStructView::Make(Signal), Signal.SourceID);
	}

	if (!Campaign) TryStartMatchingSpecialEvent(Signal);
	return true;
}

bool AStoryDirector::HasMatchingSignalSince(
	const uint64 StartingSerial,
	const FGameplayTag Trigger,
	const FName SourceID,
	const FName ContextName,
	const bool bMatchContextValue,
	const int32 ContextValue) const
{
	for (const TPair<uint64, FStorySignal>& Entry : SubmittedSignalHistory)
	{
		const FStorySignal& Signal = Entry.Value;
		if (Entry.Key > StartingSerial
			&& Signal.Trigger == Trigger
			&& (SourceID.IsNone() || Signal.SourceID == SourceID)
			&& (ContextName.IsNone() || Signal.ContextName == ContextName)
			&& (!bMatchContextValue || Signal.ContextValue == ContextValue))
		{
			return true;
		}
	}
	return false;
}

bool AStoryDirector::HasMatchingSignalSince(
	const uint64 StartingSerial,
	const UStoryObjectiveDefinition* Objective) const
{
	if (!IsValid(Objective))
	{
		return false;
	}

	for (const TPair<uint64, FStorySignal>& Entry : SubmittedSignalHistory)
	{
		if (Entry.Key > StartingSerial && Objective->MatchesSignal(Entry.Value))
		{
			return true;
		}
	}
	return false;
}

bool AStoryDirector::StartStoryDay(const int32 Day)
{
	ADayFlowManager* Flow = ResolveDayFlowManager();
	if (!Flow)
	{
		return false;
	}
	if (Flow->Phase == EStoryDayPhase::PlayingDay && Flow->CurrentDay == Day)
	{
		return true;
	}
	return Flow->Phase == EStoryDayPhase::NotStarted && Flow->StartDayFlow(Day);
}

bool AStoryDirector::TryEndStoryDay()
{
	if (ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->RequestEndCurrentDay();
	}
	return false;
}

bool AStoryDirector::CompleteStoryDayTransition()
{
	if (ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->TrySleepAndAdvanceDay();
	}
	return false;
}

bool AStoryDirector::TrySleepAndAdvanceStoryDay()
{
	if (ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->TrySleepAndAdvanceDay();
	}
	return false;
}

bool AStoryDirector::CanStartDailyWritingSession() const
{
	if (const ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->Phase == EStoryDayPhase::ResolvingDay;
	}
	return true;
}

int32 AStoryDirector::GetCurrentStoryDay() const
{
	if (const ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->CurrentDay;
	}
	return 0;
}

int32 AStoryDirector::GetMaxStoryDays() const
{
	if (const ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->GetEffectiveMaxDays();
	}
	return 0;
}

void AStoryDirector::SetCurrentObjective(const FText& Objective)
{
	CurrentObjective = Objective;
	if (ADispatchPlayerController* Controller = Cast<ADispatchPlayerController>(
		UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UPlayerHUDWidget* HUD = Controller->GetPlayerHUDWidget())
		{
			HUD->SetCurrentObjective(CurrentObjective);
		}
	}
}

void AStoryDirector::ClearCurrentObjective()
{
	CurrentObjectiveID = NAME_None;
	CurrentObjective = FText::GetEmpty();
	if (ADispatchPlayerController* Controller = Cast<ADispatchPlayerController>(
		UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UPlayerHUDWidget* HUD = Controller->GetPlayerHUDWidget())
		{
			HUD->ClearCurrentObjective();
		}
	}
}

bool AStoryDirector::BeginObjective(const UStoryObjectiveDefinition* Objective)
{
	if (!IsValid(Objective) || !Objective->IsDefinitionValid())
	{
		return false;
	}

	SetCurrentObjective(Objective->ObjectiveText);
	if (Objective->bShowMarker)
	{
		SetObjectiveMarkerTarget(Objective->TargetID);
	}
	else
	{
		ClearObjectiveMarkerTarget();
	}
	CurrentObjectiveID = Objective->ObjectiveID;
	return true;
}

void AStoryDirector::EndObjective(const FName ObjectiveID)
{
	if (ObjectiveID.IsNone() || CurrentObjectiveID != ObjectiveID)
	{
		return;
	}

	ClearObjectiveMarkerTarget();
	ClearCurrentObjective();
}

void AStoryDirector::SetObjectiveMarkerTarget(const FName TargetID)
{
	CurrentObjectiveMarkerTarget = TargetID;
}

void AStoryDirector::ClearObjectiveMarkerTarget()
{
	CurrentObjectiveMarkerTarget = NAME_None;
}

void AStoryDirector::ShowDayCountdown()
{
	bDayCountdownVisible = true;
	if (ADispatchPlayerController* Controller = Cast<ADispatchPlayerController>(
		UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UPlayerHUDWidget* HUD = Controller->GetPlayerHUDWidget())
		{
			HUD->ShowDayCountdown();
		}
	}
}

void AStoryDirector::HideDayCountdown()
{
	bDayCountdownVisible = false;
	if (ADispatchPlayerController* Controller = Cast<ADispatchPlayerController>(
		UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UPlayerHUDWidget* HUD = Controller->GetPlayerHUDWidget())
		{
			HUD->HideDayCountdown();
		}
	}
}

UStoryWorldStateSubsystem* AStoryDirector::GetStoryWorldState() const
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UStoryWorldStateSubsystem>();
	}
	return nullptr;
}

bool AStoryDirector::IsDebugStartEnabled() const
{
#if WITH_EDITORONLY_DATA
	return bEnableDebugStart && IsValid(DebugPreset);
#else
	return false;
#endif
}

bool AStoryDirector::ShouldSkipOpeningForDebug() const
{
#if WITH_EDITORONLY_DATA
	return IsDebugStartEnabled() && DebugPreset->bSkipOpening;
#else
	return false;
#endif
}

bool AStoryDirector::StartDebugFromPreset()
{
#if WITH_EDITOR
	if (bDebugStartApplied)
	{
		return true;
	}
	if (!IsDebugStartEnabled())
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("Debug story start requires Enable Debug Start and a Debug Preset."));
		return false;
	}

	UStoryWorldStateSubsystem* WorldState = GetStoryWorldState();
	ADayFlowManager* Flow = ResolveDayFlowManager();
	if (!IsValid(WorldState) || !IsValid(Flow))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("Debug story start requires world state and one DayFlowManager."));
		return false;
	}
	if (DebugPreset->bSkipOpening && Flow->Phase != EStoryDayPhase::NotStarted)
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("Debug story start can only choose a day before DayFlow has started."));
		return false;
	}

	WorldState->ResetState();
	DebugPreset->ApplyWorldState(WorldState);

	CompletedStoryEventIDs.Reset();
	for (const FName EventID : DebugPreset->CompletedStoryEventIDs)
	{
		if (!EventID.IsNone())
		{
			CompletedStoryEventIDs.AddUnique(EventID);
		}
	}

	if (DebugPreset->bSkipOpening)
	{
		const int32 StartDay = FMath::Clamp(DebugPreset->StartDay, 1, Flow->MaxDays);
		if (!Flow->StartDayFlow(StartDay))
		{
			UE_LOG(LogStoryDirector, Warning,
				TEXT("Debug story start could not load day %d. Check BP_DayFlowManager Day Definitions."),
				StartDay);
			return false;
		}

		for (const FName WorkID : DebugPreset->CompletedWorkIDs)
		{
			Flow->RegisterCompletedWork(WorkID);
		}
	}

	bDebugStartApplied = true;
	UE_LOG(LogStoryDirector, Log, TEXT("Applied story debug preset '%s' (Day %d, SkipOpening=%s)."),
		*DebugPreset->GetName(),
		DebugPreset->StartDay,
		DebugPreset->bSkipOpening ? TEXT("true") : TEXT("false"));

	return !bStartStoryFlowAutomatically || StartStoryFlow();
#else
	return false;
#endif
}

void AStoryDirector::HandleDayStarted(const int32 Day)
{
	SubmitBuiltInSignal(TEXT("Story.Trigger.DayStarted"), TEXT("DayFlow"), TEXT("Day"), Day);
}

void AStoryDirector::HandleDayEnding(const int32 Day)
{
	SubmitBuiltInSignal(TEXT("Story.Trigger.DayEnding"), TEXT("DayFlow"), TEXT("Day"), Day);
}

void AStoryDirector::HandleSevenDaysFinished()
{
	SubmitBuiltInSignal(TEXT("Story.Trigger.GameFinished"), TEXT("DayFlow"), TEXT("Day"), GetCurrentStoryDay());
}

ADayFlowManager* AStoryDirector::ResolveDayFlowManager() const
{
	return Cast<ADayFlowManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ADayFlowManager::StaticClass()));
}

bool AStoryDirector::SubmitBuiltInSignal(const FName TagName, const FName SourceID, const FName ContextName, const int32 ContextValue)
{
	FStorySignal Signal;
	Signal.Trigger = FGameplayTag::RequestGameplayTag(TagName, false);
	Signal.SourceID = SourceID;
	Signal.ContextName = ContextName;
	Signal.ContextValue = ContextValue;
	return SubmitStorySignal(Signal);
}

bool AStoryDirector::TryStartMatchingSpecialEvent(const FStorySignal& Signal)
{
	FStoryEvaluationContext Context;
	Context.Signal = Signal;
	Context.WorldState = GetStoryWorldState();
	Context.CurrentDay = GetCurrentStoryDay();

	TArray<UStoryEventRuleAsset*> Matches;
	for (const TSoftObjectPtr<UStoryEventRuleAsset>& Asset : EventRuleCatalog)
	{
		if (UStoryEventRuleAsset* Rule = Asset.LoadSynchronous())
		{
			if (Rule->Matches(Context) && !(Rule->bRunOnce && IsStoryEventCompleted(Rule->EventID)))
			{
				Matches.Add(Rule);
			}
		}
	}

	Matches.Sort([](const UStoryEventRuleAsset& A, const UStoryEventRuleAsset& B)
	{
		return A.Priority != B.Priority ? A.Priority > B.Priority : A.EventID.LexicalLess(B.EventID);
	});

	if (Matches.IsEmpty())
	{
		return false;
	}

	UStoryEventRuleAsset* Rule = Matches[0];
	UClass* EventClass = Rule->EventClass.LoadSynchronous();
	if (!EventClass)
	{
		return false;
	}

	if (!FindStoryEventDefinition(Rule->EventID))
	{
		FStoryEventDefinition Definition;
		Definition.EventID = Rule->EventID;
		Definition.EventClass = EventClass;
		Definition.bRunOnce = Rule->bRunOnce;
		StoryEventDefinitions.Add(Definition);
	}
	return TryStartStoryEvent(Rule->EventID);
}

bool AStoryDirector::TryStartStoryEvent(const FName EventID)
{
	if (EventID.IsNone())
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: EventID is None."));
		return false;
	}

	const FStoryEventDefinition* Definition = FindStoryEventDefinition(EventID);
	if (!Definition)
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: no definition for EventID '%s'."), *EventID.ToString());
		return false;
	}
	if (!Definition->EventClass)
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: EventID '%s' has no EventClass."), *EventID.ToString());
		return false;
	}
	if (Definition->bRunOnce && IsStoryEventCompleted(EventID))
	{
		return false;
	}
	if (const TWeakObjectPtr<AStoryEventBase>* Running = RunningStoryEvents.Find(EventID))
	{
		if (Running->IsValid())
		{
			return false;
		}
		RunningStoryEvents.Remove(EventID);
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: no valid World for EventID '%s'."), *EventID.ToString());
		return false;
	}

	FActorSpawnParameters Parameters;
	Parameters.Owner = this;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStoryEventBase* Event = World->SpawnActor<AStoryEventBase>(Definition->EventClass, GetActorTransform(), Parameters);
	if (!IsValid(Event))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("TryStartStoryEvent failed: could not spawn EventID '%s'."), *EventID.ToString());
		return false;
	}

	Event->InitializeStoryEvent(this, EventID);
	if (!Event->CanStartStoryEvent() || !IsValid(Event))
	{
		if (IsValid(Event)) Event->Destroy();
		return false;
	}

	RunningStoryEvents.Add(EventID, Event);
	Event->StartStoryEvent();
	return true;
}

bool AStoryDirector::IsStoryEventCompleted(const FName EventID) const
{
	return CompletedStoryEventIDs.Contains(EventID);
}

void AStoryDirector::MarkStoryEventCompleted(const FName EventID)
{
	if (!EventID.IsNone()) CompletedStoryEventIDs.AddUnique(EventID);
}

void AStoryDirector::NotifyStoryEventCompleted(AStoryEventBase* CompletedEvent)
{
	if (!IsValid(CompletedEvent))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("NotifyStoryEventCompleted ignored an invalid completed event."));
		return;
	}
	const FName EventID = CompletedEvent->GetStoryEventID();
	const FStoryEventDefinition* Definition = FindStoryEventDefinition(EventID);
	if (Definition && Definition->bRunOnce) CompletedStoryEventIDs.AddUnique(EventID);
	RunningStoryEvents.Remove(EventID);
	UE_LOG(LogStoryDirector, Log, TEXT("Story event '%s' completed."), *EventID.ToString());
}

const FStoryEventDefinition* AStoryDirector::FindStoryEventDefinition(const FName EventID) const
{
	return StoryEventDefinitions.FindByPredicate([EventID](const FStoryEventDefinition& Definition)
	{
		return Definition.EventID == EventID;
	});
}
