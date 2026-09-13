#include "NPC/NPCSceneSubsystem.h"

#include "AIController.h"
#include "Characters/NPCCharacter.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "NPC/NPCSceneAnchor.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogNPCScene, Log, All);

namespace
{
FRotator GetUprightAnchorRotation(const ANPCSceneAnchor& Anchor)
{
	return FRotator(0.0, Anchor.GetActorRotation().Yaw, 0.0);
}

FVector GetActorLocationForFootAnchor(const ANPCCharacter& NPC, const ANPCSceneAnchor& Anchor)
{
	const UCapsuleComponent* Capsule = NPC.GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
	return Anchor.GetActorLocation() + FVector::UpVector * HalfHeight;
}
}

void UNPCSceneSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	EnsureDialogueBindings();
	if (UWorld* World = GetWorld(); World && World->IsGameWorld())
	{
		World->GetTimerManager().SetTimer(
			EntryDialogueEvaluationTimer,
			this,
			&UNPCSceneSubsystem::EvaluateWaitingEntryDialogues,
			0.1f,
			true);
	}
}

void UNPCSceneSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EntryDialogueEvaluationTimer);
	}
	TArray<FName> NPCIDs;
	ActiveScenes.GetKeys(NPCIDs);
	for (const FName NPCID : NPCIDs)
	{
		StopNPCScene(NPCID, true);
	}

	for (const TPair<TWeakObjectPtr<AAIController>, FDelegateHandle>& Pair : BoundMoveControllers)
	{
		if (Pair.Key.IsValid() && Pair.Key->GetPathFollowingComponent())
		{
			Pair.Key->GetPathFollowingComponent()->OnRequestFinished.Remove(Pair.Value);
		}
	}
	BoundMoveControllers.Empty();

	if (UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem())
	{
		Dialogue->OnDialogueStartedForNPCNative.Remove(DialogueStartedHandle);
		Dialogue->OnDialogueEndedForNPCNative.Remove(DialogueEndedHandle);
	}
	AnchorsByID.Empty();
	Super::Deinitialize();
}

bool UNPCSceneSubsystem::PlayNPCScene(const FName SceneID)
{
	if (SceneID.IsNone())
	{
		UE_LOG(LogNPCScene, Warning, TEXT("PlayNPCScene failed: SceneID is empty."));
		return false;
	}

	const UDataTable* Table = ResolveSceneTable();
	if (!Table || Table->GetRowStruct() != FNPCSceneRow::StaticStruct())
	{
		UE_LOG(LogNPCScene, Warning, TEXT("PlayNPCScene '%s' failed: NPC scene table is missing or has the wrong row type."), *SceneID.ToString());
		return false;
	}

	const FNPCSceneRow* Row = Table->FindRow<FNPCSceneRow>(SceneID, TEXT("PlayNPCScene"), false);
	if (!Row || !ValidateRow(SceneID, *Row))
	{
		return false;
	}

	ANPCCharacter* NPC = ResolveNPC(Row->NPCID);
	if (!NPC)
	{
		UE_LOG(LogNPCScene, Warning, TEXT("PlayNPCScene '%s' failed: NPCID '%s' was not found uniquely."), *SceneID.ToString(), *Row->NPCID.ToString());
		return false;
	}

	ANPCSceneAnchor* Anchor = nullptr;
	if (!Row->AnchorID.IsNone())
	{
		Anchor = ResolveAnchor(Row->AnchorID);
		if (!Anchor)
		{
			UE_LOG(LogNPCScene, Warning, TEXT("PlayNPCScene '%s' failed: AnchorID '%s' was not found uniquely."), *SceneID.ToString(), *Row->AnchorID.ToString());
			return false;
		}
	}

	if (FActiveNPCScene* Existing = ActiveScenes.Find(Row->NPCID))
	{
		const bool bRestore = Existing->Row.ExitPolicy == ENPCSceneExitPolicy::RestorePrevious;
		StopNPCScene(Row->NPCID, bRestore);
	}

	FActiveNPCScene Record;
	Record.SceneID = SceneID;
	Record.NPCID = Row->NPCID;
	Record.NPC = NPC;
	Record.Anchor = Anchor;
	Record.Row = *Row;
	Record.PreviousTransform = NPC->GetActorTransform();
	Record.PreviousBehaviorMode = NPC->BehaviorMode;
	Record.PreviousRoutineState = NPC->NPCRoutineComponent ? NPC->NPCRoutineComponent->GetRoutineState() : ENPCRoutineState::Idle;
	Record.PreviousInteractionDialogueTreeID = NPC->NPCDialogueComponent ? NPC->NPCDialogueComponent->GetSceneInteractionDialogueTreeID() : NAME_None;
	Record.PreviousSceneInteractionSetID = NPC->NPCDialogueComponent ? NPC->NPCDialogueComponent->GetSceneInteractionSetID() : NAME_None;
	ActiveScenes.Add(Row->NPCID, Record);
	FActiveNPCScene& Active = ActiveScenes.FindChecked(Row->NPCID);

	if (AAIController* Controller = Cast<AAIController>(NPC->GetController()))
	{
		Controller->StopMovement();
	}
	if (NPC->NPCRoutineComponent)
	{
		NPC->NPCRoutineComponent->StopRoutineMovement();
		NPC->NPCRoutineComponent->SetRoutinePaused(true);
	}
	NPC->SetBehaviorMode(ENPCBehaviorMode::StoryLocked);

	switch (Row->ArrivalMode)
	{
	case ENPCSceneArrivalMode::KeepPosition:
		return FinalizeArrival(Active);
	case ENPCSceneArrivalMode::Teleport:
		if (!Anchor || !NPC->SetActorLocationAndRotation(
			GetActorLocationForFootAnchor(*NPC, *Anchor),
			GetUprightAnchorRotation(*Anchor),
			false,
			nullptr,
			ETeleportType::TeleportPhysics))
		{
			FailScene(Active, TEXT("teleport failed"));
			return false;
		}
		return FinalizeArrival(Active);
	case ENPCSceneArrivalMode::Move:
		Active.Status = ENPCSceneStatus::Moving;
		if (NPC->NPCRoutineComponent)
		{
			NPC->NPCRoutineComponent->SetRoutineState(ENPCRoutineState::GoingToPoint);
			NPC->NPCRoutineComponent->NotifyMoveStarted();
		}
#if WITH_DEV_AUTOMATION_TESTS
		if (bDeferMovesForTesting)
		{
			return true;
		}
#endif
		if (AAIController* Controller = Cast<AAIController>(NPC->GetController()))
		{
			if (!BoundMoveControllers.Contains(Controller))
			{
				UPathFollowingComponent* PathFollowing = Controller->GetPathFollowingComponent();
				if (!PathFollowing)
				{
					FailScene(Active, TEXT("AI controller has no path-following component"));
					NPC->NPCRoutineComponent->NotifyMoveFailed();
					return false;
				}
				const TWeakObjectPtr<AAIController> WeakController = Controller;
				const FDelegateHandle Handle = PathFollowing->OnRequestFinished.AddWeakLambda(
					this,
					[this, WeakController](const FAIRequestID RequestID, const FPathFollowingResult& Result)
					{
						HandleMoveCompleted(WeakController.Get(), RequestID, Result);
					});
				BoundMoveControllers.Add(Controller, Handle);
			}
			const EPathFollowingRequestResult::Type RequestResult = Controller->MoveToLocation(
				Anchor->GetActorLocation(),
				FMath::Max(0.0f, Row->AcceptanceRadius),
				false,
				true,
				true,
				true,
				nullptr,
				false);
			if (RequestResult == EPathFollowingRequestResult::AlreadyAtGoal)
			{
				FinishMove(Active, true);
				return Active.Status != ENPCSceneStatus::Failed;
			}
			if (RequestResult == EPathFollowingRequestResult::RequestSuccessful)
			{
				Active.MoveController = Controller;
				Active.MoveRequestID = Controller->GetCurrentMoveRequestID().GetID();
				return true;
			}
		}
		FailScene(Active, TEXT("AI move request failed"));
		if (NPC->NPCRoutineComponent)
		{
			NPC->NPCRoutineComponent->NotifyMoveFailed();
		}
		return false;
	}

	FailScene(Active, TEXT("unsupported arrival mode"));
	return false;
}

bool UNPCSceneSubsystem::StopNPCScene(const FName NPCID, const bool bRestorePreviousState)
{
	FActiveNPCScene* Found = ActiveScenes.Find(NPCID);
	if (!Found)
	{
		return false;
	}
	FActiveNPCScene Record = *Found;
	ActiveScenes.Remove(NPCID);

	if (Record.Status == ENPCSceneStatus::Failed)
	{
		return true;
	}

	if (Record.MoveController.IsValid())
	{
		Record.MoveController->StopMovement();
	}
	if (ANPCCharacter* NPC = Record.NPC.Get())
	{
		if (NPC->NPCRoutineComponent)
		{
			NPC->NPCRoutineComponent->StopRoutineMovement();
			NPC->NPCRoutineComponent->SetRoutinePaused(false);
		}
		if (UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem();
			Dialogue && Dialogue->GetCurrentDialogueNPC() == NPC
			&& !Record.StartedEntryDialogueID.IsNone()
			&& Dialogue->GetActiveDialogueID() == Record.StartedEntryDialogueID)
		{
			Dialogue->EndDialogue();
		}
		if (bRestorePreviousState)
		{
			RestorePreviousState(Record);
		}
		else
		{
			NPC->SetBehaviorMode(ENPCBehaviorMode::StoryLocked);
			if (NPC->NPCRoutineComponent)
			{
				NPC->NPCRoutineComponent->SetRoutineState(Record.Row.RoutineState);
			}
		}
	}
	return true;
}

bool UNPCSceneSubsystem::AbortNPCScene(const FName NPCID)
{
	const FActiveNPCScene* Record = ActiveScenes.Find(NPCID);
	return Record && StopNPCScene(NPCID, Record->Row.ExitPolicy == ENPCSceneExitPolicy::RestorePrevious);
}

bool UNPCSceneSubsystem::IsNPCSceneActive(const FName NPCID) const
{
	const ENPCSceneStatus Status = GetNPCSceneStatus(NPCID);
	return Status == ENPCSceneStatus::Moving
		|| Status == ENPCSceneStatus::WaitingForPlayer
		|| Status == ENPCSceneStatus::WaitingForEntryDialogue
		|| Status == ENPCSceneStatus::Active;
}

FName UNPCSceneSubsystem::GetActiveSceneID(const FName NPCID) const
{
	const FActiveNPCScene* Record = ActiveScenes.Find(NPCID);
	return Record ? Record->SceneID : NAME_None;
}

ENPCSceneStatus UNPCSceneSubsystem::GetNPCSceneStatus(const FName NPCID) const
{
	const FActiveNPCScene* Record = ActiveScenes.Find(NPCID);
	return Record ? Record->Status : ENPCSceneStatus::Inactive;
}

FName UNPCSceneSubsystem::GetNPCIDForScene(const FName SceneID) const
{
	for (const TPair<FName, FActiveNPCScene>& Pair : ActiveScenes)
	{
		if (Pair.Value.SceneID == SceneID)
		{
			return Pair.Key;
		}
	}
	const UDataTable* Table = ResolveSceneTable();
	if (!Table || Table->GetRowStruct() != FNPCSceneRow::StaticStruct())
	{
		return NAME_None;
	}
	const FNPCSceneRow* Row = Table->FindRow<FNPCSceneRow>(SceneID, TEXT("GetNPCIDForScene"), false);
	return Row ? Row->NPCID : NAME_None;
}

void UNPCSceneSubsystem::RegisterAnchor(ANPCSceneAnchor* Anchor)
{
	if (!IsValid(Anchor) || Anchor->AnchorID.IsNone())
	{
		UE_LOG(LogNPCScene, Warning, TEXT("NPC scene anchor registration ignored: actor or AnchorID is invalid."));
		return;
	}
	if (const TArray<TWeakObjectPtr<ANPCSceneAnchor>>* Existing = AnchorsByID.Find(Anchor->AnchorID))
	{
		const bool bHasOtherValidAnchor = Existing->ContainsByPredicate(
			[Anchor](const TWeakObjectPtr<ANPCSceneAnchor>& Entry)
			{
				return Entry.IsValid() && Entry.Get() != Anchor;
			});
		if (bHasOtherValidAnchor)
		{
			UE_LOG(LogNPCScene, Warning, TEXT("Duplicate NPC scene AnchorID '%s' registered; scenes using it will fail until it is unique."), *Anchor->AnchorID.ToString());
		}
	}
	AnchorsByID.FindOrAdd(Anchor->AnchorID).AddUnique(Anchor);
}

void UNPCSceneSubsystem::UnregisterAnchor(ANPCSceneAnchor* Anchor)
{
	if (!Anchor)
	{
		return;
	}
	if (TArray<TWeakObjectPtr<ANPCSceneAnchor>>* Anchors = AnchorsByID.Find(Anchor->AnchorID))
	{
		Anchors->RemoveAll([Anchor](const TWeakObjectPtr<ANPCSceneAnchor>& Entry) { return !Entry.IsValid() || Entry.Get() == Anchor; });
		if (Anchors->IsEmpty())
		{
			AnchorsByID.Remove(Anchor->AnchorID);
		}
	}
}

const UDataTable* UNPCSceneSubsystem::ResolveSceneTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseSceneTableForTesting)
	{
		return SceneTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadNPCSceneTable();
}

ANPCCharacter* UNPCSceneSubsystem::ResolveNPC(const FName NPCID) const
{
	ANPCCharacter* Match = nullptr;
	for (TActorIterator<ANPCCharacter> It(GetWorld()); It; ++It)
	{
		ANPCCharacter* Candidate = *It;
		if (Candidate->NPCInfoComponent && Candidate->NPCInfoComponent->NPCInfo.NPCID == NPCID)
		{
			if (Match)
			{
				return nullptr;
			}
			Match = Candidate;
		}
	}
	return Match;
}

ANPCSceneAnchor* UNPCSceneSubsystem::ResolveAnchor(const FName AnchorID)
{
	for (TActorIterator<ANPCSceneAnchor> It(GetWorld()); It; ++It)
	{
		if (It->AnchorID == AnchorID)
		{
			RegisterAnchor(*It);
		}
	}
	TArray<TWeakObjectPtr<ANPCSceneAnchor>>* Anchors = AnchorsByID.Find(AnchorID);
	if (!Anchors)
	{
		return nullptr;
	}
	Anchors->RemoveAll([](const TWeakObjectPtr<ANPCSceneAnchor>& Entry) { return !Entry.IsValid(); });
	return Anchors->Num() == 1 ? (*Anchors)[0].Get() : nullptr;
}

bool UNPCSceneSubsystem::ValidateRow(const FName SceneID, const FNPCSceneRow& Row) const
{
	if (Row.NPCID.IsNone())
	{
		UE_LOG(LogNPCScene, Warning, TEXT("PlayNPCScene '%s' failed: NPCID is empty."), *SceneID.ToString());
		return false;
	}
	if ((Row.ArrivalMode == ENPCSceneArrivalMode::Teleport || Row.ArrivalMode == ENPCSceneArrivalMode::Move) && Row.AnchorID.IsNone())
	{
		UE_LOG(LogNPCScene, Warning, TEXT("PlayNPCScene '%s' failed: arrival mode requires AnchorID."), *SceneID.ToString());
		return false;
	}
	if (Row.AcceptanceRadius < 0.0f || Row.IdleRadius < 0.0f)
	{
		UE_LOG(
			LogNPCScene,
			Warning,
			TEXT("PlayNPCScene '%s' failed: AcceptanceRadius (%g) and IdleRadius (%g) must be non-negative."),
			*SceneID.ToString(),
			Row.AcceptanceRadius,
			Row.IdleRadius);
		return false;
	}
	if (!Row.EntryDialogueTreeID.IsNone()
		&& Row.EntryDialoguePolicy == ENPCSceneEntryDialoguePolicy::OnSeePlayer
		&& (Row.EntryDialogueRadius <= 0.0f || Row.EntryDialogueHalfAngle <= 0.0f || Row.EntryDialogueHalfAngle > 180.0f))
	{
		UE_LOG(
			LogNPCScene,
			Warning,
			TEXT("PlayNPCScene '%s' failed: entry dialogue radius (%g) and half angle (%g) are invalid."),
			*SceneID.ToString(),
			Row.EntryDialogueRadius,
			Row.EntryDialogueHalfAngle);
		return false;
	}
	return true;
}

bool UNPCSceneSubsystem::FinalizeArrival(FActiveNPCScene& Record)
{
	ANPCCharacter* NPC = Record.NPC.Get();
	if (!NPC)
	{
		FailScene(Record, TEXT("NPC was destroyed"));
		return false;
	}
	if (Record.Row.ArrivalMode != ENPCSceneArrivalMode::Teleport && Record.Anchor.IsValid())
	{
		NPC->SetActorRotation(GetUprightAnchorRotation(*Record.Anchor));
	}
	if (NPC->NPCRoutineComponent)
	{
		const FVector Center = Record.Anchor.IsValid() ? Record.Anchor->GetActorLocation() : NPC->GetActorLocation();
		const float Radius = Record.Anchor.IsValid() && Record.Anchor->IdleRadiusOverride > 0.0f
			? Record.Anchor->IdleRadiusOverride : Record.Row.IdleRadius;
		NPC->NPCRoutineComponent->ConfigureRoutineArea(Center, Radius);
		NPC->NPCRoutineComponent->SetRoutinePaused(false);
		NPC->NPCRoutineComponent->SetRoutineState(Record.Row.RoutineState);
	}
	if (NPC->NPCDialogueComponent)
	{
		NPC->NPCDialogueComponent->SetSceneInteractionDialogueTreeID(Record.Row.InteractionDialogueTreeID);
		if (!Record.Row.InteractionSetID.IsNone())
		{
			NPC->NPCDialogueComponent->SetSceneInteractionSetID(Record.Row.InteractionSetID);
		}
	}

	Record.Status = ENPCSceneStatus::Active;
	if (!Record.Row.EntryDialogueTreeID.IsNone())
	{
		switch (Record.Row.EntryDialoguePolicy)
		{
		case ENPCSceneEntryDialoguePolicy::Immediate:
			return TryStartEntryDialogue(Record);
		case ENPCSceneEntryDialoguePolicy::OnSeePlayer:
			Record.Status = ENPCSceneStatus::WaitingForPlayer;
			break;
		case ENPCSceneEntryDialoguePolicy::ManualInteraction:
			break;
		default:
			FailScene(Record, TEXT("unsupported entry dialogue policy"));
			return false;
		}
	}
	return true;
}

bool UNPCSceneSubsystem::TryStartEntryDialogue(FActiveNPCScene& Record)
{
	ANPCCharacter* NPC = Record.NPC.Get();
	if (!NPC)
	{
		FailScene(Record, TEXT("NPC was destroyed while waiting for entry dialogue"));
		return false;
	}

	EnsureDialogueBindings();
	UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem();
	if (!Dialogue)
	{
		FailScene(Record, TEXT("dialogue subsystem is unavailable"));
		return false;
	}
	if (Dialogue->IsDialogueSessionActive() || Dialogue->IsDialogueActive())
	{
		FailScene(Record, TEXT("another dialogue is already active"));
		return false;
	}
	if (!Dialogue->StartStoryDialogueForNPC(NPC, Record.Row.EntryDialogueTreeID))
	{
		FailScene(Record, TEXT("entry dialogue failed to start"));
		return false;
	}

	Record.StartedEntryDialogueID = Record.Row.EntryDialogueTreeID;
	Record.Status = Record.Row.bWaitForEntryDialogue ? ENPCSceneStatus::WaitingForEntryDialogue : ENPCSceneStatus::Active;
	return true;
}

void UNPCSceneSubsystem::EvaluateWaitingEntryDialogues()
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	EvaluateWaitingEntryDialogues(PlayerPawn, nullptr);
}

void UNPCSceneSubsystem::EvaluateWaitingEntryDialogues(APawn* PlayerPawn, const bool* LineOfSightOverride)
{
	if (!IsValid(PlayerPawn))
	{
		return;
	}

	UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem();
	if (Dialogue && (Dialogue->IsDialogueSessionActive() || Dialogue->IsDialogueActive()))
	{
		return;
	}

	for (TPair<FName, FActiveNPCScene>& Pair : ActiveScenes)
	{
		FActiveNPCScene& Record = Pair.Value;
		if (Record.Status != ENPCSceneStatus::WaitingForPlayer)
		{
			continue;
		}
		if (!Record.NPC.IsValid() || (Record.Anchor.IsStale() && !Record.Row.AnchorID.IsNone()))
		{
			FailScene(Record, TEXT("NPC or anchor was destroyed while waiting for player"));
			continue;
		}
		if (!CanNPCSeePlayer(Record, PlayerPawn, LineOfSightOverride))
		{
			continue;
		}

		ANPCCharacter* NPC = Record.NPC.Get();
		const FVector ToPlayer = PlayerPawn->GetActorLocation() - NPC->GetActorLocation();
		NPC->SetActorRotation(FRotator(0.0, ToPlayer.Rotation().Yaw, 0.0));
		TryStartEntryDialogue(Record);
		return;
	}
}

bool UNPCSceneSubsystem::CanNPCSeePlayer(
	const FActiveNPCScene& Record,
	APawn* PlayerPawn,
	const bool* LineOfSightOverride) const
{
	const ANPCCharacter* NPC = Record.NPC.Get();
	if (!NPC || !IsValid(PlayerPawn))
	{
		return false;
	}

	const FVector ToPlayer = PlayerPawn->GetActorLocation() - NPC->GetActorLocation();
	if (ToPlayer.SizeSquared() > FMath::Square(Record.Row.EntryDialogueRadius))
	{
		return false;
	}

	FVector HorizontalDirection(ToPlayer.X, ToPlayer.Y, 0.0);
	if (!HorizontalDirection.Normalize())
	{
		return true;
	}
	FVector HorizontalForward = NPC->GetActorForwardVector();
	HorizontalForward.Z = 0.0;
	HorizontalForward.Normalize();
	const float MinimumDot = FMath::Cos(FMath::DegreesToRadians(Record.Row.EntryDialogueHalfAngle));
	if (FVector::DotProduct(HorizontalForward, HorizontalDirection) < MinimumDot)
	{
		return false;
	}

	if (!Record.Row.bRequireLineOfSight)
	{
		return true;
	}
	if (LineOfSightOverride)
	{
		return *LineOfSightOverride;
	}

	FVector NPCEyes;
	FRotator IgnoredRotation;
	NPC->GetActorEyesViewPoint(NPCEyes, IgnoredRotation);
	FVector PlayerEyes;
	PlayerPawn->GetActorEyesViewPoint(PlayerEyes, IgnoredRotation);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NPCSceneEntryDialogueSight), false);
	QueryParams.AddIgnoredActor(NPC);
	QueryParams.AddIgnoredActor(PlayerPawn);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, NPCEyes, PlayerEyes, ECC_Visibility, QueryParams);
}

void UNPCSceneSubsystem::FinishMove(FActiveNPCScene& Record, const bool bSuccess)
{
	if (ANPCCharacter* NPC = Record.NPC.Get(); NPC && NPC->NPCRoutineComponent)
	{
		bSuccess ? NPC->NPCRoutineComponent->NotifyMoveCompleted() : NPC->NPCRoutineComponent->NotifyMoveFailed();
	}
	if (!bSuccess)
	{
		FailScene(Record, TEXT("AI move did not reach the anchor"));
		return;
	}
	FinalizeArrival(Record);
}

void UNPCSceneSubsystem::FailScene(FActiveNPCScene& Record, const TCHAR* Reason)
{
	UE_LOG(LogNPCScene, Warning, TEXT("NPC scene '%s' for NPC '%s' failed: %s."), *Record.SceneID.ToString(), *Record.NPCID.ToString(), Reason);
	if (Record.MoveController.IsValid())
	{
		Record.MoveController->StopMovement();
	}
	Record.Status = ENPCSceneStatus::Failed;
	RestorePreviousState(Record);
}

void UNPCSceneSubsystem::RestorePreviousState(FActiveNPCScene& Record)
{
	if (ANPCCharacter* NPC = Record.NPC.Get())
	{
		NPC->SetActorTransform(Record.PreviousTransform, false, nullptr, ETeleportType::TeleportPhysics);
		NPC->SetBehaviorMode(Record.PreviousBehaviorMode);
		if (NPC->NPCRoutineComponent)
		{
			NPC->NPCRoutineComponent->SetRoutinePaused(false);
			NPC->NPCRoutineComponent->SetRoutineState(Record.PreviousRoutineState);
		}
		if (NPC->NPCDialogueComponent)
		{
			NPC->NPCDialogueComponent->SetSceneInteractionDialogueTreeID(Record.PreviousInteractionDialogueTreeID);
			NPC->NPCDialogueComponent->SetSceneInteractionSetID(Record.PreviousSceneInteractionSetID);
		}
	}
}

void UNPCSceneSubsystem::EnsureDialogueBindings()
{
	if (DialogueStartedHandle.IsValid() && DialogueEndedHandle.IsValid())
	{
		return;
	}
	if (UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem())
	{
		DialogueStartedHandle = Dialogue->OnDialogueStartedForNPCNative.AddUObject(this, &UNPCSceneSubsystem::HandleDialogueStarted);
		DialogueEndedHandle = Dialogue->OnDialogueEndedForNPCNative.AddUObject(this, &UNPCSceneSubsystem::HandleDialogueEnded);
	}
}

UDialogueSubsystem* UNPCSceneSubsystem::ResolveDialogueSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (DialogueSubsystemForTesting)
	{
		return DialogueSubsystemForTesting;
	}
#endif
	UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
}

void UNPCSceneSubsystem::HandleMoveCompleted(AAIController* Controller, const FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	for (TPair<FName, FActiveNPCScene>& Pair : ActiveScenes)
	{
		FActiveNPCScene& Record = Pair.Value;
		if (Record.Status == ENPCSceneStatus::Moving && Record.MoveController.Get() == Controller && Record.MoveRequestID == RequestID.GetID())
		{
			FinishMove(Record, Result.IsSuccess());
			return;
		}
	}
}

void UNPCSceneSubsystem::HandleDialogueStarted(const FName DialogueTreeID, ANPCCharacter* NPC)
{
	if (NPC && NPC->NPCInfoComponent)
	{
		if (FActiveNPCScene* Record = ActiveScenes.Find(NPC->NPCInfoComponent->NPCInfo.NPCID))
		{
			if (Record->NPC.Get() != NPC)
			{
				return;
			}
			if (NPC->NPCRoutineComponent)
			{
				NPC->NPCRoutineComponent->SetRoutinePaused(true);
			}
		}
	}
}

void UNPCSceneSubsystem::HandleDialogueEnded(const FName DialogueTreeID, ANPCCharacter* NPC)
{
	if (!NPC || !NPC->NPCInfoComponent)
	{
		return;
	}
	if (FActiveNPCScene* Record = ActiveScenes.Find(NPC->NPCInfoComponent->NPCInfo.NPCID))
	{
		if (Record->NPC.Get() != NPC)
		{
			return;
		}
		if (NPC->NPCRoutineComponent)
		{
			NPC->NPCRoutineComponent->SetRoutinePaused(false);
		}
		if (Record->StartedEntryDialogueID == DialogueTreeID)
		{
			Record->StartedEntryDialogueID = NAME_None;
			if (Record->Status == ENPCSceneStatus::WaitingForEntryDialogue)
			{
				Record->Status = ENPCSceneStatus::Active;
			}
		}
	}
}

#if WITH_DEV_AUTOMATION_TESTS
void UNPCSceneSubsystem::SetNPCSceneTableForTesting(UDataTable* Table)
{
	bUseSceneTableForTesting = true;
	SceneTableForTesting = Table;
}

void UNPCSceneSubsystem::SetDialogueSubsystemForTesting(UDialogueSubsystem* Dialogue)
{
	if (UDialogueSubsystem* Existing = ResolveDialogueSubsystem())
	{
		Existing->OnDialogueStartedForNPCNative.Remove(DialogueStartedHandle);
		Existing->OnDialogueEndedForNPCNative.Remove(DialogueEndedHandle);
	}
	DialogueStartedHandle.Reset();
	DialogueEndedHandle.Reset();
	DialogueSubsystemForTesting = Dialogue;
	EnsureDialogueBindings();
}

void UNPCSceneSubsystem::CompleteMoveForTesting(const FName NPCID, const bool bSuccess)
{
	if (FActiveNPCScene* Record = ActiveScenes.Find(NPCID); Record && Record->Status == ENPCSceneStatus::Moving)
	{
		if (bSuccess && Record->NPC.IsValid() && Record->Anchor.IsValid())
		{
			Record->NPC->SetActorLocation(
				GetActorLocationForFootAnchor(*Record->NPC, *Record->Anchor),
				false,
				nullptr,
				ETeleportType::TeleportPhysics);
		}
		FinishMove(*Record, bSuccess);
	}
}

void UNPCSceneSubsystem::EvaluateWaitingEntryDialoguesForTesting(APawn* PlayerPawn, const bool bHasLineOfSight)
{
	EvaluateWaitingEntryDialogues(PlayerPawn, &bHasLineOfSight);
}
#endif
