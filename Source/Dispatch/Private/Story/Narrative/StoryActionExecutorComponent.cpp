#include "Story/Narrative/StoryActionExecutorComponent.h"
#include "Story/Narrative/StoryGameplayBridgeComponent.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/Mailbox.h"
#include "Items/WritingDesk.h"
#include "NPC/NPCDefinition.h"
#include "NPC/NPCSceneSubsystem.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/LetterDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Widget/DialogueUIControllerSubsystem.h"
#include "Widget/DialogueScreenWidget.h"
#include "Widget/LetterWidgetBase.h"
#include "Widget/UCommissionUIBase.h"
#include "Writing/DailyWritingSubsystem.h"

UStoryActionExecutorComponent::UStoryActionExecutorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

bool UStoryActionExecutorComponent::StartExecutor(UNarrativeRuntimeSubsystem* InRuntime)
{
	if (Runtime || !IsValid(InRuntime)) return false;
	Runtime = InRuntime;
	RequestHandle = Runtime->OnNarrativeActionRequestedNative().AddUObject(this, &ThisClass::HandleRequest);
	SetComponentTickEnabled(true);
	return true;
}

void UStoryActionExecutorComponent::StopExecutor()
{
	if (Runtime) Runtime->OnNarrativeActionRequestedNative().Remove(RequestHandle);
	Runtime = nullptr;
	ActiveRequest = FNarrativeActionRequest();
	bPendingResult = false;
	ClearOwnedPresentation();
	SetComponentTickEnabled(false);
}

void UStoryActionExecutorComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopExecutor();
	Super::EndPlay(Reason);
}

ANPCCharacter* UStoryActionExecutorComponent::ResolveNPC(const TSoftObjectPtr<UObject>& Target) const
{
	const UNPCDefinition* Definition = Cast<UNPCDefinition>(Target.LoadSynchronous());
	if (!Definition || Definition->NPCID.IsNone() || !GetWorld()) return nullptr;
	ANPCCharacter* Found = nullptr;
	for (TActorIterator<ANPCCharacter> It(GetWorld()); It; ++It)
	{
		if (It->NPCInfoComponent && It->NPCInfoComponent->NPCInfo.NPCID == Definition->NPCID)
		{
			if (Found) return nullptr; // Ambiguous IDs are configuration errors.
			Found = *It;
		}
	}
	return Found;
}

void UStoryActionExecutorComponent::QueueResult(FGuid ID, bool bSuccess, FName Error)
{
	if (!Runtime || ID != ActiveRequest.RequestID || bPendingResult) return;
	PendingResult = FNarrativeActionResult();
	PendingResult.RequestID = ID;
	PendingResult.bSucceeded = bSuccess;
	PendingResult.ErrorCode = Error;
	bPendingResult = true;
	ResultFrame = GFrameCounter;
}

void UStoryActionExecutorComponent::HandleRequest(const FNarrativeActionRequest& Request)
{
	// Clue waiting is a fact subscription, owned exclusively by the gameplay bridge.
	ActiveRequest = FNarrativeActionRequest();
	ClearOwnedPresentation();
	bPendingResult = false;
	if (Request.Action.Type == ENarrativeActionType::WaitForClue) return;
	ActiveRequest = Request;
	const FGuid ID = Request.RequestID;
	UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	Player = PC ? Cast<APlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!GI) { QueueResult(ID, false, TEXT("MissingWorld")); return; }
	UObject* Content = Request.Action.ContentAsset.LoadSynchronous();
	switch (Request.Action.Type)
	{
	case ENarrativeActionType::PresentLetter:
	{
		ULetterDefinition* Letter = Cast<ULetterDefinition>(Content);
		if (!Letter || !IsValid(Mailbox) || Mailbox->GetWorld() != World || !Mailbox->LetterWidgetClass || !Player.IsValid()
			|| Player->IsWriting() || Player->IsInspecting() || Player->IsInNPCDialogueMode() || Mailbox->bHasLetter) break;
		LetterWidget = CreateWidget<ULetterWidgetBase>(PC, Mailbox->LetterWidgetClass);
		if (!LetterWidget || !Mailbox->DeliverLetter(Letter) || !LetterWidget->InitializeLetter(Letter, Mailbox, Player.Get())) break;
		LetterHandle = LetterWidget->OnReadingFinishedNative.AddWeakLambda(this, [this, ID](bool bRead)
			{ QueueResult(ID, bRead, bRead ? NAME_None : FName(TEXT("LetterCancelled"))); });
		LetterWidget->AddToViewport(120);
		if (LetterWidget->IsInViewport()) return;
		break;
	}
	case ENarrativeActionType::StartDialogue:
	{
		UDialogueDefinition* Definition = Cast<UDialogueDefinition>(Content);
		Dialogue = GI->GetSubsystem<UDialogueSubsystem>();
		if (!Definition || !Dialogue.IsValid() || Dialogue->IsDialogueSessionActive() || !Player.IsValid()
			|| Player->IsWriting() || Player->IsInspecting() || Player->IsInNPCDialogueMode()) break;
		ANPCCharacter* NPC = Request.Action.TargetAsset.IsNull() ? nullptr : ResolveNPC(Request.Action.TargetAsset);
		if (!Request.Action.TargetAsset.IsNull() && !NPC) break;
		DialogueHandle = Dialogue->OnStoryEventNative.AddWeakLambda(this, [this, ID](const FNarrativeTriggerEvent& Event)
		{
			if (!Dialogue.IsValid() || Event.Fact.Key.Type != EStoryFactType::DialogueResult
				|| Event.Fact.Key.SourceAsset != ActiveRequest.Action.ContentAsset) return;
			if (bStartingDialogue) DialogueSessionID = Dialogue->GetNarrativeSessionID();
			if (!DialogueSessionID.IsValid() || Event.InstanceID != DialogueSessionID) return;
			const bool bSuccess = Event.Fact.Value.NameValue == TEXT("Completed");
			QueueResult(ID, bSuccess, bSuccess ? NAME_None : FName(TEXT("DialogueCancelledOrFailed")));
		});
		bStartingDialogue = true;
		const bool bStarted = NPC ? Dialogue->StartDialogueDefinitionForNPC(NPC, Definition) : Dialogue->StartDialogueDefinition(Definition);
		DialogueSessionID = Dialogue->GetNarrativeSessionID();
		bStartingDialogue = false;
		if (bStarted)
		{
			if (bPendingResult) return; // A terminal node may finish synchronously.
			UDialogueUIControllerSubsystem* UI = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UDialogueUIControllerSubsystem>() : nullptr;
			if (UI && UI->GetDialogueWidget() && UI->GetDialogueWidget()->IsInViewport()) return;
		}
		break;
	}
	case ENarrativeActionType::OpenCommission:
	{
		UCommissionDefinition* Definition = Cast<UCommissionDefinition>(Content);
		ANPCCharacter* NPC = ResolveNPC(Request.Action.TargetAsset);
		UCommissionSubsystem* Commissions = GI->GetSubsystem<UCommissionSubsystem>();
		CommissionUI = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UDialogueUIControllerSubsystem>() : nullptr;
		UDialogueSubsystem* CurrentDialogue = GI->GetSubsystem<UDialogueSubsystem>();
		if (!Definition || !NPC || !Commissions || !CommissionUI.IsValid() || !Player.IsValid()
			|| Player->IsWriting() || Player->IsInspecting() || Player->IsInNPCDialogueMode()
			|| CommissionUI->GetCommissionWidget() || Commissions->HasCurrentDraft()
			|| (CurrentDialogue && CurrentDialogue->IsDialogueSessionActive())) break;
		if (!Commissions->SetPendingDispatchCommissionDefinition(Definition) || !CommissionUI->OpenStoryCommission(NPC)) break;
		CommissionWidget = CommissionUI->GetCommissionWidget();
		if (!CommissionWidget || CommissionWidget->CurrentDefinition.Definition != Definition) break;
		CancelHandle = CommissionWidget->OnCommissionCancelledNative.AddWeakLambda(this, [this, ID]() { QueueResult(ID, false, TEXT("CommissionCancelled")); });
		const FName NPCID = NPC->NPCInfoComponent->NPCInfo.NPCID;
		DispatchHandle = CommissionWidget->OnCommissionDispatchedNative.AddWeakLambda(this, [this, ID, Definition, NPCID](const FCommissionInstance& Instance)
			{ if (Instance.Definition == Definition && Instance.NPCID == NPCID) QueueResult(ID, true); });
		return;
	}
	case ENarrativeActionType::OpenWriting:
	{
		UDayDefinition* Day = Cast<UDayDefinition>(Content);
		Writing = GI->GetSubsystem<UDailyWritingSubsystem>();
		if (!Day || !Writing.IsValid() || !Player.IsValid() || Player->IsWriting() || Player->IsInNPCDialogueMode() || !IsValid(WritingDesk)
			|| WritingDesk->GetWorld() != World || Writing->GetActiveDayDefinition() != Day
			|| !WritingDesk->CanStartWritingSession()
			|| Writing->HasSubmittedDay(Writing->GetCurrentDay())) break;
		WritingHandle = Writing->OnSubmittedNative.AddWeakLambda(this, [this, ID, Day](UDayDefinition* SubmittedDay, const FSubmittedDailyRecord&)
			{ if (bOwnsWriting && SubmittedDay == Day && Player.IsValid() && Player->GetCurrentWritingDesk() == WritingDesk) QueueResult(ID, true); });
		WritingExitHandle = Player->OnWritingExitedNative.AddWeakLambda(this, [this, ID]()
		{
			bOwnsWriting = false;
			QueueResult(ID, false, TEXT("WritingCancelled"));
		});
		bOwnsWriting = true;
		if (Player->TryEnterWritingMode(WritingDesk)) return;
		bOwnsWriting = false;
		break;
	}
	case ENarrativeActionType::RequestScene:
	{
		UNPCSceneSubsystem* Scenes = World->GetSubsystem<UNPCSceneSubsystem>();
		SceneNPC = ResolveNPC(Request.Action.TargetAsset);
		if (!Scenes || !SceneNPC.IsValid() || Request.Action.ContextID.IsNone()) break;
		const FName NPCID = SceneNPC->NPCInfoComponent->NPCInfo.NPCID;
		if (Scenes->GetNPCIDForScene(Request.Action.ContextID) != NPCID || !Scenes->GetActiveSceneID(NPCID).IsNone()) break;
		if (!Scenes->PlayNPCScene(Request.Action.ContextID)) break;
		bOwnsScene = true;
		OwnedSceneID = Request.Action.ContextID;
		return;
	}
	default: break;
	}
	QueueResult(ID, false, TEXT("ActionPresentationUnavailable"));
}

void UStoryActionExecutorComponent::ClearOwnedPresentation()
{
	if (LetterWidget) { LetterWidget->OnReadingFinishedNative.Remove(LetterHandle); LetterWidget->RemoveFromParent(); LetterWidget = nullptr; }
	if (CommissionWidget)
	{
		CommissionWidget->OnCommissionCancelledNative.Remove(CancelHandle);
		CommissionWidget->OnCommissionDispatchedNative.Remove(DispatchHandle);
		if (CommissionUI.IsValid()) CommissionUI->CloseStoryCommission(CommissionWidget);
		CommissionWidget = nullptr;
	}
	if (Dialogue.IsValid())
	{
		Dialogue->OnStoryEventNative.Remove(DialogueHandle);
		if (DialogueSessionID.IsValid() && Dialogue->GetNarrativeSessionID() == DialogueSessionID && Dialogue->IsDialogueSessionActive()) Dialogue->CloseDialogueSession();
	}
	if (Writing.IsValid()) Writing->OnSubmittedNative.Remove(WritingHandle);
	if (Player.IsValid())
	{
		Player->OnWritingExitedNative.Remove(WritingExitHandle);
		if (bOwnsWriting && Player->GetCurrentWritingDesk() == WritingDesk) Player->ExitWritingMode();
	}
	if (bOwnsScene && GetWorld())
	{
		if (UNPCSceneSubsystem* Scenes = GetWorld()->GetSubsystem<UNPCSceneSubsystem>())
		{
			const FName SceneNPCID = Scenes->GetNPCIDForScene(OwnedSceneID);
			if (!SceneNPCID.IsNone() && Scenes->GetActiveSceneID(SceneNPCID) == OwnedSceneID)
			{
				Scenes->StopNPCScene(SceneNPCID, true);
			}
		}
	}
	bOwnsScene = false;
	OwnedSceneID = NAME_None;
	bOwnsWriting = false;
	DialogueSessionID.Invalidate();
	Dialogue.Reset(); Writing.Reset(); Player.Reset(); SceneNPC.Reset(); CommissionUI.Reset();
}

void UStoryActionExecutorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!Runtime || !ActiveRequest.RequestID.IsValid()) return;
	if (!Runtime->IsWaitingForAction() || Runtime->GetActiveActionRequest().RequestID != ActiveRequest.RequestID)
	{
		ActiveRequest = FNarrativeActionRequest(); bPendingResult = false; ClearOwnedPresentation(); return;
	}
	if (!bPendingResult)
	{
		if (ActiveRequest.Action.Type == ENarrativeActionType::StartDialogue)
		{
			if (!Dialogue.IsValid() || !Dialogue->IsDialogueSessionActive() || Dialogue->GetNarrativeSessionID() != DialogueSessionID)
				QueueResult(ActiveRequest.RequestID, false, TEXT("DialogueSessionLost"));
			else
			{
				APlayerController* PC = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr;
				UDialogueUIControllerSubsystem* UI = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UDialogueUIControllerSubsystem>() : nullptr;
				if (!UI || !UI->GetDialogueWidget() || !UI->GetDialogueWidget()->IsInViewport())
					QueueResult(ActiveRequest.RequestID, false, TEXT("DialoguePresentationRemoved"));
			}
		}
		if (bOwnsWriting && (!Player.IsValid() || !Player->GetActiveWritingWidget() || !Player->GetActiveWritingWidget()->IsInViewport()))
			QueueResult(ActiveRequest.RequestID, false, TEXT("WritingPresentationRemoved"));
		if (CommissionWidget && !CommissionWidget->IsInViewport()) QueueResult(ActiveRequest.RequestID, false, TEXT("CommissionPresentationRemoved"));
		if (LetterWidget && !LetterWidget->IsInViewport()) QueueResult(ActiveRequest.RequestID, false, TEXT("LetterPresentationRemoved"));
		if (bOwnsScene)
		{
			UNPCSceneSubsystem* Scenes = GetWorld() ? GetWorld()->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
			if (!Scenes || !SceneNPC.IsValid()) QueueResult(ActiveRequest.RequestID, false, TEXT("SceneTargetLost"));
			else
			{
				const FName NPCID = SceneNPC->NPCInfoComponent->NPCInfo.NPCID;
				const ENPCSceneStatus Status = Scenes->GetNPCSceneStatus(NPCID);
				if (Scenes->GetActiveSceneID(NPCID) != ActiveRequest.Action.ContextID || Status == ENPCSceneStatus::Failed || Status == ENPCSceneStatus::Inactive)
					QueueResult(ActiveRequest.RequestID, false, TEXT("SceneFailed"));
				else if (Status == ENPCSceneStatus::Active) { bOwnsScene = false; QueueResult(ActiveRequest.RequestID, true); }
			}
		}
	}
	// Always cross a frame boundary, with the bridge as a tick prerequisite.
	if (bPendingResult && GFrameCounter > ResultFrame)
	{
		if (UStoryGameplayBridgeComponent* Bridge = GetOwner() ? GetOwner()->FindComponentByClass<UStoryGameplayBridgeComponent>() : nullptr)
			if (Bridge->IsCampaignActive() && !Bridge->FlushGameplayEvents()) return;
		const FNarrativeActionResult Result = PendingResult;
		bPendingResult = false;
		ActiveRequest = FNarrativeActionRequest();
		ClearOwnedPresentation();
		FText Error;
		Runtime->CompleteAction(Result, Error);
	}
}
