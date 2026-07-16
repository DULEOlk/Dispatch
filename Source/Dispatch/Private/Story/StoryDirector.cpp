#include "Story/StoryDirector.h"

#include "Components/StateTreeComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "StateTree.h"
#include "StateTreeExecutionTypes.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryEventBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryDirector, Log, All);

AStoryDirector::AStoryDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	StoryStateTreeComponent = CreateDefaultSubobject<UStateTreeComponent>(TEXT("StoryStateTreeComponent"));
	StoryStateTreeComponent->SetStartLogicAutomatically(false);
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

	if (bStartStoryFlowAutomatically)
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
	if (!IsValid(StoryStateTreeComponent) || !IsValid(RootStoryTree))
	{
		UE_LOG(LogStoryDirector, Warning, TEXT("Story flow did not start: RootStoryTree is not assigned."));
		return false;
	}
	if (StoryStateTreeComponent->IsRunning())
	{
		StoryStateTreeComponent->StopLogic(TEXT("Restarting story flow"));
	}
	StoryStateTreeComponent->SetStateTree(RootStoryTree);
	StoryStateTreeComponent->StartLogic();
	return true;
}

void AStoryDirector::StopStoryFlow()
{
	if (IsValid(StoryStateTreeComponent) && StoryStateTreeComponent->IsRunning())
	{
		StoryStateTreeComponent->StopLogic(TEXT("Story flow stopped"));
	}
}

bool AStoryDirector::IsStoryFlowRunning() const
{
	return IsValid(StoryStateTreeComponent) && StoryStateTreeComponent->IsRunning();
}

bool AStoryDirector::SubmitStorySignal(const FStorySignal& Signal)
{
	if (!Signal.Trigger.IsValid())
	{
		return false;
	}

	LastSubmittedSignal = Signal;
	OnStorySignalSubmitted.Broadcast(Signal);

	if (IsStoryFlowRunning())
	{
		StoryStateTreeComponent->SendStateTreeEvent(Signal.Trigger, FConstStructView::Make(Signal), Signal.SourceID);
	}

	TryStartMatchingSpecialEvent(Signal);
	return true;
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
		return Flow->TryEndCurrentDay();
	}
	return false;
}

bool AStoryDirector::CompleteStoryDayTransition()
{
	if (ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->CompleteDayTransition();
	}
	return false;
}

int32 AStoryDirector::GetCurrentStoryDay() const
{
	if (const ADayFlowManager* Flow = ResolveDayFlowManager())
	{
		return Flow->CurrentDay;
	}
	return 0;
}

UStoryWorldStateSubsystem* AStoryDirector::GetStoryWorldState() const
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UStoryWorldStateSubsystem>();
	}
	return nullptr;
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
