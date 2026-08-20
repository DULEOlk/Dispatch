#include "Story/Flow/StoryStateTreeNodes.h"

#include "Component/StoryHUDMessageComponent.h"
#include "Commission/CommissionDefinition.h"
#include "Controller/DispatchPlayerController.h"
#include "DayNight/ADayNightManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Items/Mailbox.h"
#include "Items/NoticeBoard.h"
#include "Characters/NPCCharacter.h"
#include "Component/NPCRoutineComponent.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "NPC/NPCSceneSubsystem.h"
#include "Quest/LetterDefinition.h"
#include "Sound/SoundBase.h"
#include "StateTreeExecutionContext.h"
#include "Story/Flow/StoryObjectiveDefinition.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"
#include "Writing/DailyWritingSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryStateTreeNodes, Log, All);

namespace
{
AStoryDirector* GetDirector(FStateTreeExecutionContext& Context)
{
	return Cast<AStoryDirector>(Context.GetOwner());
}

UStoryHUDMessageComponent* GetHUDMessageComponent(AStoryDirector* Director)
{
	ADispatchPlayerController* Controller = Director
		? Cast<ADispatchPlayerController>(UGameplayStatics::GetPlayerController(Director, 0))
		: nullptr;
	return Controller ? Controller->StoryHUDMessageComponent.Get() : nullptr;
}

bool CompareNumber(const int32 Left, const int32 Right, const EStoryNumberComparison Comparison)
{
	switch (Comparison)
	{
	case EStoryNumberComparison::Equal: return Left == Right;
	case EStoryNumberComparison::NotEqual: return Left != Right;
	case EStoryNumberComparison::Less: return Left < Right;
	case EStoryNumberComparison::LessOrEqual: return Left <= Right;
	case EStoryNumberComparison::Greater: return Left > Right;
	case EStoryNumberComparison::GreaterOrEqual: return Left >= Right;
	default: return false;
	}
}
}

EStateTreeRunStatus FStoryStateTreeSetTagTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!State || !Data.Tag.IsValid()) return EStateTreeRunStatus::Failed;
	if (Data.bAdd) State->AddTag(Data.Tag); else State->RemoveTag(Data.Tag);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSetValueTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!State || Data.Key.IsNone()) return EStateTreeRunStatus::Failed;
	if (Data.bAddToExisting) State->AddValue(Data.Key, Data.Value); else State->SetValue(Data.Key, Data.Value);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSendSignalTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	return Director && Director->SubmitStorySignal(Data.Signal) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeStartDayTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	const bool bStarted = Director && Director->StartStoryDay(Data.Day);
	return bStarted ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeWaitTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	Data.ElapsedTime = 0.0f;
	return Data.Duration <= 0.0f ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStoryStateTreeWaitTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	Data.ElapsedTime += FMath::Max(0.0f, DeltaTime);
	return Data.ElapsedTime >= Data.Duration
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStoryStateTreeWaitForSignalTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || !Data.Trigger.IsValid())
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.StartingSignalSerial = Director->GetSubmittedSignalSerial();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStoryStateTreeWaitForSignalTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director)
	{
		return EStateTreeRunStatus::Failed;
	}
	return Director->HasMatchingSignalSince(
		Data.StartingSignalSerial, Data.Trigger, Data.SourceID, Data.ContextName,
		Data.bMatchContextValue, Data.ContextValue)
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Running;
}

bool FStoryStateTreeWaitForSignalTask::Matches(
	const FStorySignal& Signal,
	const FInstanceDataType& Filter)
{
	return Signal.Trigger == Filter.Trigger
		&& (Filter.SourceID.IsNone() || Signal.SourceID == Filter.SourceID)
		&& (Filter.ContextName.IsNone() || Signal.ContextName == Filter.ContextName)
		&& (!Filter.bMatchContextValue || Signal.ContextValue == Filter.ContextValue);
}

EStateTreeRunStatus FStoryStateTreeTryEndDayTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	return Director && Director->TryEndStoryDay() ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeCompleteDayTransitionTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	return Director && Director->CompleteStoryDayTransition() ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeRunObjectiveTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	Data.StartingSignalSerial = 0;
	Data.StartedObjectiveID = NAME_None;
	if (!Director || !IsValid(Data.Objective) || !Data.Objective->IsDefinitionValid())
	{
		UE_LOG(LogStoryStateTreeNodes, Warning,
			TEXT("RunObjective task failed: Director=%s Objective=%s."),
			*GetNameSafe(Director), *GetNameSafe(Data.Objective));
		return EStateTreeRunStatus::Failed;
	}

	Data.StartingSignalSerial = Director->GetSubmittedSignalSerial();
	if (!Director->BeginObjective(Data.Objective))
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.StartedObjectiveID = Data.Objective->ObjectiveID;
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStoryStateTreeRunObjectiveTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || Data.StartedObjectiveID.IsNone() || !IsValid(Data.Objective))
	{
		return EStateTreeRunStatus::Failed;
	}

	return Director->HasMatchingSignalSince(Data.StartingSignalSerial, Data.Objective)
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Running;
}

void FStoryStateTreeRunObjectiveTask::ExitState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (AStoryDirector* Director = GetDirector(Context); Director && !Data.StartedObjectiveID.IsNone())
	{
		Director->EndObjective(Data.StartedObjectiveID);
	}
	Data.StartedObjectiveID = NAME_None;
}

EStateTreeRunStatus FStoryStateTreeSetObjectiveTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || Data.Objective.IsEmpty())
	{
		return EStateTreeRunStatus::Failed;
	}
	Director->SetCurrentObjective(Data.Objective);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeClearObjectiveTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	if (!Director)
	{
		return EStateTreeRunStatus::Failed;
	}
	Director->ClearCurrentObjective();
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeShowObjectiveMarkerTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || Data.TargetID.IsNone())
	{
		return EStateTreeRunStatus::Failed;
	}
	Director->SetObjectiveMarkerTarget(Data.TargetID);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeHideObjectiveMarkerTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	if (!Director)
	{
		return EStateTreeRunStatus::Failed;
	}
	Director->ClearObjectiveMarkerTarget();
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeShowDayCountdownTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	if (!Director)
	{
		return EStateTreeRunStatus::Failed;
	}
	Director->ShowDayCountdown();
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeHideDayCountdownTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	if (!Director)
	{
		return EStateTreeRunStatus::Failed;
	}
	Director->HideDayCountdown();
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSetDayNightTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	ADayNightManager* Manager = Director
		? Cast<ADayNightManager>(
			UGameplayStatics::GetActorOfClass(Director, ADayNightManager::StaticClass()))
		: nullptr;
	if (!Manager)
	{
		return EStateTreeRunStatus::Failed;
	}
	Manager->SetDayNight(Data.bIsDay);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreePlaySoundTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || !Data.Sound)
	{
		UE_LOG(LogStoryStateTreeNodes, Warning,
			TEXT("PlaySound task failed: Director=%s Sound=%s"),
			*GetNameSafe(Director),
			*GetNameSafe(Data.Sound));
		return EStateTreeRunStatus::Failed;
	}

	UE_LOG(LogStoryStateTreeNodes, Display,
		TEXT("PlaySound task executing Sound=%s LocationMode=%d"),
		*GetNameSafe(Data.Sound),
		static_cast<int32>(Data.LocationMode));

	switch (Data.LocationMode)
	{
	case EStorySoundLocationMode::TwoDimensional:
		UGameplayStatics::PlaySound2D(Director, Data.Sound, Data.Volume, Data.Pitch);
		break;
	case EStorySoundLocationMode::StoryDirector:
		UGameplayStatics::PlaySoundAtLocation(Director, Data.Sound, Director->GetActorLocation(), Data.Volume, Data.Pitch);
		break;
	case EStorySoundLocationMode::TargetActor:
		if (!Data.TargetActor) return EStateTreeRunStatus::Failed;
		UGameplayStatics::PlaySoundAtLocation(Director, Data.Sound, Data.TargetActor->GetActorLocation(), Data.Volume, Data.Pitch);
		break;
	case EStorySoundLocationMode::WorldLocation:
		UGameplayStatics::PlaySoundAtLocation(Director, Data.Sound, Data.WorldLocation, Data.Volume, Data.Pitch);
		break;
	default:
		return EStateTreeRunStatus::Failed;
	}
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeShowTutorialTextTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryHUDMessageComponent* Component = GetHUDMessageComponent(Director);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Component || Data.Text.IsEmpty())
	{
		return EStateTreeRunStatus::Failed;
	}

	Data.RequestHandle = Component->ShowTutorialText(Data.Text, Data.DurationOverride);
	if (Data.RequestHandle <= 0)
	{
		return EStateTreeRunStatus::Failed;
	}
	return Data.bWaitForCompletion ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeShowTutorialTextTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryHUDMessageComponent* Component = GetHUDMessageComponent(Director);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Component)
	{
		return EStateTreeRunStatus::Failed;
	}
	return Component->IsRequestPending(Data.RequestHandle)
		? EStateTreeRunStatus::Running
		: EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeShowEventBannerTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryHUDMessageComponent* Component = GetHUDMessageComponent(Director);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Component || Data.Text.IsEmpty())
	{
		return EStateTreeRunStatus::Failed;
	}

	Data.RequestHandle = Component->ShowStoryBanner(Data.Text, Data.Sound, Data.DurationOverride);
	if (Data.RequestHandle <= 0)
	{
		return EStateTreeRunStatus::Failed;
	}
	return Data.bWaitForCompletion ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeShowEventBannerTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	AStoryDirector* Director = GetDirector(Context);
	UStoryHUDMessageComponent* Component = GetHUDMessageComponent(Director);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Component)
	{
		return EStateTreeRunStatus::Failed;
	}
	return Component->IsRequestPending(Data.RequestHandle)
		? EStateTreeRunStatus::Running
		: EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeSetActorEnabledTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Data.TargetActor) return EStateTreeRunStatus::Failed;
	Data.TargetActor->SetActorHiddenInGame(!Data.bVisible);
	Data.TargetActor->SetActorEnableCollision(Data.bCollisionEnabled);
	Data.TargetActor->SetActorTickEnabled(Data.bTickEnabled);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreeDeliverLetterTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	AMailbox* Mailbox = Director
		? Cast<AMailbox>(UGameplayStatics::GetActorOfClass(Director, AMailbox::StaticClass()))
		: nullptr;
	if (!Mailbox)
	{
		UE_LOG(LogStoryStateTreeNodes, Warning,
			TEXT("DeliverLetter task failed: no Mailbox found."));
		return EStateTreeRunStatus::Failed;
	}

	if (!IsValid(Data.Letter))
	{
		UE_LOG(LogStoryStateTreeNodes, Warning,
			TEXT("DeliverLetter task failed: no Letter definition is configured."));
		return EStateTreeRunStatus::Failed;
	}

	return Mailbox->DeliverLetter(Data.Letter)
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeSetNoticeQuestTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	ANoticeBoard* NoticeBoard = Director
		? Cast<ANoticeBoard>(UGameplayStatics::GetActorOfClass(Director, ANoticeBoard::StaticClass()))
		: nullptr;

	if (!NoticeBoard)
	{
		UE_LOG(LogStoryStateTreeNodes, Warning, TEXT("SetNoticeQuest task failed: no NoticeBoard found."));
		return EStateTreeRunStatus::Failed;
	}

	return NoticeBoard->SetCommissionSlot(Data.SlotIndex, Data.Commission, Data.State)
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreePublishWritingTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Data.DayDefinition)
	{
		UE_LOG(LogStoryStateTreeNodes, Warning, TEXT("BeginDailyWriting task failed: DayDefinition is null."));
		return EStateTreeRunStatus::Failed;
	}

	UWorld* World = Director ? Director->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UDailyWritingSubsystem* Writing = GameInstance ? GameInstance->GetSubsystem<UDailyWritingSubsystem>() : nullptr;
	if (!Writing)
	{
		UE_LOG(LogStoryStateTreeNodes, Warning, TEXT("BeginDailyWriting task failed: UDailyWritingSubsystem not available."));
		return EStateTreeRunStatus::Failed;
	}

	return Writing->BeginDay(Data.DayDefinition)
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeStartDialogueTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || !Data.Dialogue)
	{
		return EStateTreeRunStatus::Failed;
	}

	UWorld* World = Director->GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UDialogueSubsystem* DialogueSubsystem = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (!DialogueSubsystem)
	{
		return EStateTreeRunStatus::Failed;
	}

	ANPCCharacter* NPC = Cast<ANPCCharacter>(Data.TargetNPC);
	const bool bStarted = NPC
		? DialogueSubsystem->StartDialogueDefinitionForNPC(NPC, Data.Dialogue)
		: DialogueSubsystem->StartDialogueDefinition(Data.Dialogue);
	return bStarted
		? EStateTreeRunStatus::Succeeded
		: EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FStoryStateTreeSetNPCBehaviorTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	ANPCCharacter* NPC = Cast<ANPCCharacter>(Data.TargetNPC);
	if (!NPC)
	{
		return EStateTreeRunStatus::Failed;
	}

	NPC->SetBehaviorMode(Data.BehaviorMode);
	return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FStoryStateTreePlayNPCSceneTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	if (!Director || Data.SceneID.IsNone())
	{
		return EStateTreeRunStatus::Failed;
	}
	UNPCSceneSubsystem* Scenes = Director->GetWorld() ? Director->GetWorld()->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	if (!Scenes)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (!Scenes->PlayNPCScene(Data.SceneID))
	{
		Data.ActiveNPCID = Scenes->GetNPCIDForScene(Data.SceneID);
		if (!Data.ActiveNPCID.IsNone())
		{
			Scenes->AbortNPCScene(Data.ActiveNPCID);
		}
		return EStateTreeRunStatus::Failed;
	}
	Data.ActiveNPCID = Scenes->GetNPCIDForScene(Data.SceneID);
	return Data.ActiveNPCID.IsNone()
		? EStateTreeRunStatus::Failed
		: MapSceneStatus(Scenes->GetNPCSceneStatus(Data.ActiveNPCID));
}

EStateTreeRunStatus FStoryStateTreePlayNPCSceneTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	UNPCSceneSubsystem* Scenes = Director && Director->GetWorld()
		? Director->GetWorld()->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	if (!Scenes || Data.ActiveNPCID.IsNone() || Scenes->GetActiveSceneID(Data.ActiveNPCID) != Data.SceneID)
	{
		return EStateTreeRunStatus::Failed;
	}
	return MapSceneStatus(Scenes->GetNPCSceneStatus(Data.ActiveNPCID));
}

void FStoryStateTreePlayNPCSceneTask::ExitState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	if (Transition.CurrentRunStatus == EStateTreeRunStatus::Succeeded)
	{
		return;
	}
	AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	UNPCSceneSubsystem* Scenes = Director && Director->GetWorld()
		? Director->GetWorld()->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
	if (Scenes && !Data.ActiveNPCID.IsNone() && Scenes->GetActiveSceneID(Data.ActiveNPCID) == Data.SceneID)
	{
		Scenes->AbortNPCScene(Data.ActiveNPCID);
	}
}

EStateTreeRunStatus FStoryStateTreePlayNPCSceneTask::MapSceneStatus(const ENPCSceneStatus Status) const
{
	switch (Status)
	{
	case ENPCSceneStatus::Moving:
	case ENPCSceneStatus::WaitingForPlayer:
	case ENPCSceneStatus::WaitingForEntryDialogue:
		return EStateTreeRunStatus::Running;
	case ENPCSceneStatus::Active:
		return EStateTreeRunStatus::Succeeded;
	case ENPCSceneStatus::Inactive:
	case ENPCSceneStatus::Failed:
	default:
		return EStateTreeRunStatus::Failed;
	}
}

EStateTreeRunStatus FStoryStateTreeWaitForDialogueEndTask::EnterState(
	FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	AStoryDirector* Director = GetDirector(Context);
	UWorld* World = Director ? Director->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UDialogueSubsystem* DialogueSubsystem = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (!DialogueSubsystem)
	{
		return EStateTreeRunStatus::Failed;
	}

	if (!DialogueSubsystem->IsDialogueActive())
	{
		return EStateTreeRunStatus::Succeeded;
	}

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStoryStateTreeWaitForDialogueEndTask::Tick(
	FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	AStoryDirector* Director = GetDirector(Context);
	UWorld* World = Director ? Director->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UDialogueSubsystem* DialogueSubsystem = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (!DialogueSubsystem)
	{
		return EStateTreeRunStatus::Failed;
	}

	return DialogueSubsystem->IsDialogueActive()
		? EStateTreeRunStatus::Running
		: EStateTreeRunStatus::Succeeded;
}

bool FStoryStateTreeDayCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	const int32 CurrentDay = Director ? Director->GetCurrentStoryDay() : INDEX_NONE;
	return Director && Evaluate(CurrentDay, Data);
}

bool FStoryStateTreeDayCondition::Evaluate(const int32 CurrentDay, const FInstanceDataType& Data) const
{
	return CompareNumber(CurrentDay, Data.ExpectedDay, Data.Comparison);
}

bool FStoryStateTreeTagCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	const bool bHasTag = State && State->HasTag(Data.Tag);
	return Data.bMustBePresent ? bHasTag : !bHasTag;
}

bool FStoryStateTreeValueCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	return State && !Data.Key.IsNone()
		&& CompareNumber(State->GetValue(Data.Key), Data.ExpectedValue, Data.Comparison);
}

bool FStoryStateTreeNamedResultCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const AStoryDirector* Director = GetDirector(Context);
	const UStoryWorldStateSubsystem* State = Director ? Director->GetStoryWorldState() : nullptr;
	const FInstanceDataType& Data = Context.GetInstanceData<FInstanceDataType>(*this);
	const bool bMatches = State && !Data.Key.IsNone()
		&& State->GetNamedResult(Data.Key) == Data.ExpectedResult;
	return Data.bInvert ? !bMatches : bMatches;
}
