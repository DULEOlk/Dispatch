#include "StoryWorkspace/StoryUIPreviewCoordinator.h"

#include "Blueprint/UserWidget.h"
#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "UObject/Package.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Writing/DailyWritingSubsystem.h"
#include "UnrealEdGlobals.h"

namespace
{
FText JoinValidationErrors(const TArray<FText>& Errors)
{
	TArray<FString> Messages;
	Messages.Reserve(Errors.Num());
	for (const FText& Error : Errors)
	{
		Messages.Add(Error.ToString());
	}
	return FText::FromString(FString::Join(Messages, TEXT("\n")));
}

struct FPlayablePIEContext
{
	UGameInstance* GameInstance = nullptr;
	APlayerController* PlayerController = nullptr;
};

FPlayablePIEContext FindPlayablePIEContext()
{
	if (GEngine == nullptr)
	{
		return {};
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
		if (World == nullptr || World->WorldType != EWorldType::PIE)
		{
			continue;
		}

		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PlayerController = It->Get();
			if (PlayerController != nullptr && PlayerController->IsLocalController())
			{
				return {GameInstance, PlayerController};
			}
		}
	}
	return {};
}

}

FStoryUIPreviewCoordinator::~FStoryUIPreviewCoordinator()
{
	UnbindPIEDelegates();
	bStopRequested = true;
	if (bOwnsPreviewRun && GUnrealEd != nullptr)
	{
		if (OwnsActivePlaySession())
		{
			if (!HasUnrelatedQueuedPlaySessionRequest())
			{
				GUnrealEd->RequestEndPlayMap();
			}
		}
		else if (!GUnrealEd->IsPlayingSessionInEditor() && OwnsQueuedPlaySessionRequest())
		{
			GUnrealEd->CancelRequestPlaySession();
		}
	}

	ActiveNotebook.Reset();
	PendingRequest.Reset();
	bOwnsPreviewRun = false;
	OwnedPlaySettings.Reset();
}

bool FStoryUIPreviewCoordinator::StartCluePreview(const FStoryCluePreviewRequest& Request)
{
	if (bOwnsPreviewRun)
	{
		if (!bRunFailed)
		{
			LastError = FText::FromString(TEXT("This Story UI preview already owns an active or requested play session."));
		}
		return false;
	}

	TArray<FText> ValidationErrors;
	if (!Request.Validate(ValidationErrors))
	{
		FailBeforeStart(JoinValidationErrors(ValidationErrors));
		return false;
	}

	if (GUnrealEd == nullptr)
	{
		FailBeforeStart(FText::FromString(TEXT("Story UI preview requires a running Unreal Editor instance.")));
		return false;
	}
	if (GUnrealEd->IsPlaySessionInProgress())
	{
		FailBeforeStart(FText::FromString(
			TEXT("Story UI preview cannot start while another editor play session is active or requested.")));
		return false;
	}

	PendingRequest = Request;
	ActiveNotebook.Reset();
	LastError = FText::GetEmpty();
	bOwnsPreviewRun = true;
	bRunFailed = false;
	bStopRequested = false;
	BindPIEDelegates();

	FRequestPlaySessionParams Params;
	Params.SessionDestination = EPlaySessionDestinationType::InProcess;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.GlobalMapOverride = Request.PreviewMap.GetLongPackageName();
	Params.bAllowOnlineSubsystem = false;
	OwnedPlaySettings.Reset(NewObject<ULevelEditorPlaySettings>(GetTransientPackage()));
	OwnedPlaySettings->SetPlayNetMode(EPlayNetMode::PIE_Standalone);
	OwnedPlaySettings->SetRunUnderOneProcess(true);
	OwnedPlaySettings->SetPlayNumberOfClients(1);
	OwnedPlaySettings->bLaunchSeparateServer = false;
	Params.EditorPlaySettings = OwnedPlaySettings.Get();
	GUnrealEd->RequestPlaySession(Params);

	const TOptional<FRequestPlaySessionParams> QueuedRequest = GUnrealEd->GetPlaySessionRequest();
	if (!QueuedRequest.IsSet() || QueuedRequest->EditorPlaySettings == nullptr)
	{
		LastError = FText::FromString(
			TEXT("Story UI preview could not establish a unique identity for its PIE request."));
		bRunFailed = true;
		ClearOwnedRun(true);
		return false;
	}
	// RequestPlaySession duplicates the supplied settings object. That engine-owned duplicate
	// is the identity copied into OriginalRequestParams when this exact request starts.
	OwnedPlaySettings.Reset(QueuedRequest->EditorPlaySettings);
	SetState(EStoryUIPreviewState::Starting);
	return bOwnsPreviewRun && State == EStoryUIPreviewState::Starting;
}

void FStoryUIPreviewCoordinator::StopPreview()
{
	if (!bOwnsPreviewRun || bStopRequested)
	{
		return;
	}

	bStopRequested = true;
	if (!bRunFailed)
	{
		SetState(EStoryUIPreviewState::Stopping);
	}
	if (GUnrealEd == nullptr)
	{
		ClearOwnedRun(bRunFailed);
		return;
	}

	if (OwnsActivePlaySession())
	{
		if (HasUnrelatedQueuedPlaySessionRequest())
		{
			ClearOwnedRun(bRunFailed);
		}
		else
		{
			GUnrealEd->RequestEndPlayMap();
		}
	}
	else if (!GUnrealEd->IsPlayingSessionInEditor() && OwnsQueuedPlaySessionRequest())
	{
		GUnrealEd->CancelRequestPlaySession();
		if (bOwnsPreviewRun)
		{
			ClearOwnedRun(bRunFailed);
		}
	}
	else
	{
		ClearOwnedRun(bRunFailed);
	}
}

void FStoryUIPreviewCoordinator::BindPIEDelegates()
{
	UnbindPIEDelegates();
	PostPIEStartedHandle = FEditorDelegates::PostPIEStarted.AddRaw(
		this, &FStoryUIPreviewCoordinator::HandlePostPIEStarted);
	EndPIEHandle = FEditorDelegates::EndPIE.AddRaw(
		this, &FStoryUIPreviewCoordinator::HandleEndPIE);
	CancelPIEHandle = FEditorDelegates::CancelPIE.AddRaw(
		this, &FStoryUIPreviewCoordinator::HandlePIECanceled);
}

void FStoryUIPreviewCoordinator::UnbindPIEDelegates()
{
	if (PostPIEStartedHandle.IsValid())
	{
		FEditorDelegates::PostPIEStarted.Remove(PostPIEStartedHandle);
		PostPIEStartedHandle.Reset();
	}
	if (EndPIEHandle.IsValid())
	{
		FEditorDelegates::EndPIE.Remove(EndPIEHandle);
		EndPIEHandle.Reset();
	}
	if (CancelPIEHandle.IsValid())
	{
		FEditorDelegates::CancelPIE.Remove(CancelPIEHandle);
		CancelPIEHandle.Reset();
	}
}

void FStoryUIPreviewCoordinator::HandlePostPIEStarted(const bool bIsSimulating)
{
	if (!bOwnsPreviewRun || State != EStoryUIPreviewState::Starting || !PendingRequest.IsSet())
	{
		return;
	}
	if (!OwnsActivePlaySession())
	{
		FailWithoutEndingPlaySession(FText::FromString(
			TEXT("Story UI preview lost ownership before PIE started; the active play session was left untouched.")));
		return;
	}
	if (bIsSimulating)
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview started as Simulate In Editor instead of Play In Editor.")));
		return;
	}

	TArray<FText> PostStartValidationErrors;
	if (!PendingRequest->Validate(PostStartValidationErrors))
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Story UI preview inputs changed after the PIE request was queued:\n%s"),
			*JoinValidationErrors(PostStartValidationErrors).ToString())));
		return;
	}

	const FPlayablePIEContext PIEContext = FindPlayablePIEContext();
	UGameInstance* PIEGameInstance = PIEContext.GameInstance;
	if (PIEGameInstance == nullptr || PIEContext.PlayerController == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview could not resolve a non-dedicated PIE GameInstance with a local PlayerController.")));
		return;
	}

	UStoryCampaignDefinition* Campaign = PendingRequest->Campaign.LoadSynchronous();
	UStoryContentCatalog* Catalog = Campaign != nullptr ? Campaign->ContentCatalog : nullptr;
	UDayDefinition* Day = PendingRequest->Day.LoadSynchronous();
	UClass* NotebookWidgetClass = PendingRequest->NotebookWidgetClass.LoadSynchronous();
	if (Campaign == nullptr || Catalog == nullptr || Day == nullptr || NotebookWidgetClass == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview inputs became unavailable after validation; reselect the Campaign, Day, and notebook Widget.")));
		return;
	}

	UClueSubsystem* PIEClues = PIEGameInstance->GetSubsystem<UClueSubsystem>();
	UDailyWritingSubsystem* PIEWriting = PIEGameInstance->GetSubsystem<UDailyWritingSubsystem>();
	if (PIEClues == nullptr || PIEWriting == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("The isolated PIE GameInstance is missing the clue or daily writing subsystem.")));
		return;
	}

	PIEClues->SetContentCatalog(Catalog);
	for (const TSoftObjectPtr<UClueDefinition>& ClueReference : PendingRequest->CollectedClues)
	{
		UClueDefinition* Clue = ClueReference.LoadSynchronous();
		const FName ClueID = Clue != nullptr ? Clue->GetStoryContentID() : NAME_None;
		UClueDefinition* ResolvedClue = Clue != nullptr
			? PIEClues->FindClueDefinitionAsset(ClueID)
			: nullptr;
		if (Clue == nullptr || ResolvedClue != Clue)
		{
			FailActivePreview(FText::FromString(FString::Printf(
				TEXT("Story UI preview selected clue %s no longer resolves to that exact asset in Campaign ContentCatalog %s."),
				*ClueReference.ToSoftObjectPath().ToString(),
				*Catalog->GetPathName())));
			return;
		}
		if (!PIEClues->CollectClueWithContext(
			ClueID,
			Day->DayNumber,
			TEXT("Editor.UIPreview"),
			NAME_None))
		{
			FailActivePreview(FText::FromString(FString::Printf(
				TEXT("Story UI preview could not collect clue %s into the isolated PIE GameInstance."),
				*ClueReference.ToSoftObjectPath().ToString())));
			return;
		}
	}

	if (!PIEWriting->BeginDay(Day))
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Story UI preview could not begin Day %s (DayNumber %d) in the isolated PIE GameInstance."),
			*PendingRequest->Day.ToSoftObjectPath().ToString(),
			Day->DayNumber)));
		return;
	}

	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(
		PIEContext.PlayerController, NotebookWidgetClass);
	if (Notebook == nullptr)
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Story UI preview could not create notebook Widget class %s in PIE."),
			*PendingRequest->NotebookWidgetClass.ToSoftObjectPath().ToString())));
		return;
	}

	Notebook->AddToViewport();
	ActiveNotebook = Notebook;
	LastError = FText::GetEmpty();
	SetState(EStoryUIPreviewState::Running);
}

void FStoryUIPreviewCoordinator::HandleEndPIE(const bool bIsSimulating)
{
	if (!bOwnsPreviewRun)
	{
		return;
	}
	if (!OwnsActivePlaySession())
	{
		FailWithoutEndingPlaySession(FText::FromString(
			TEXT("Story UI preview lost ownership before an unrelated PIE session ended.")));
		return;
	}
	if (State == EStoryUIPreviewState::Starting && !bStopRequested)
	{
		LastError = FText::FromString(TEXT("Story UI preview PIE ended before startup completed."));
		bRunFailed = true;
	}
	ClearOwnedRun(bRunFailed);
}

void FStoryUIPreviewCoordinator::HandlePIECanceled()
{
	if (!bOwnsPreviewRun)
	{
		return;
	}
	if (!OwnsQueuedPlaySessionRequest() && !OwnsActivePlaySession())
	{
		FailWithoutEndingPlaySession(FText::FromString(
			TEXT("Story UI preview lost ownership before an unrelated PIE request was canceled.")));
		return;
	}
	if (bStopRequested)
	{
		ClearOwnedRun(bRunFailed);
		return;
	}

	LastError = FText::FromString(TEXT("Story UI preview PIE startup was canceled before it could run."));
	bRunFailed = true;
	ClearOwnedRun(true);
}

void FStoryUIPreviewCoordinator::FailBeforeStart(const FText& Error)
{
	LastError = Error;
	SetState(EStoryUIPreviewState::Failed);
}

void FStoryUIPreviewCoordinator::FailActivePreview(const FText& Error)
{
	LastError = Error;
	bRunFailed = true;
	bStopRequested = true;
	if (bOwnsPreviewRun && GUnrealEd != nullptr && OwnsActivePlaySession())
	{
		SetState(EStoryUIPreviewState::Stopping);
		GUnrealEd->RequestEndPlayMap();
		return;
	}
	ClearOwnedRun(true);
}

void FStoryUIPreviewCoordinator::FailWithoutEndingPlaySession(const FText& Error)
{
	LastError = Error;
	bRunFailed = true;
	ClearOwnedRun(true);
}

void FStoryUIPreviewCoordinator::ClearOwnedRun(const bool bPreserveFailure)
{
	const bool bKeepFailure = bPreserveFailure || bRunFailed;
	ActiveNotebook.Reset();
	PendingRequest.Reset();
	bOwnsPreviewRun = false;
	UnbindPIEDelegates();
	OwnedPlaySettings.Reset();
	bRunFailed = false;
	bStopRequested = false;
	if (bKeepFailure)
	{
		SetState(EStoryUIPreviewState::Failed);
	}
	else
	{
		LastError = FText::GetEmpty();
		SetState(EStoryUIPreviewState::Stopped);
	}
}

void FStoryUIPreviewCoordinator::SetState(const EStoryUIPreviewState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	PreviewStateChanged.Broadcast(State);
}

bool FStoryUIPreviewCoordinator::OwnsQueuedPlaySessionRequest() const
{
	if (GUnrealEd == nullptr || !OwnedPlaySettings.IsValid())
	{
		return false;
	}

	const TOptional<FRequestPlaySessionParams> QueuedRequest = GUnrealEd->GetPlaySessionRequest();
	return QueuedRequest.IsSet()
		&& QueuedRequest->EditorPlaySettings == OwnedPlaySettings.Get();
}

bool FStoryUIPreviewCoordinator::HasUnrelatedQueuedPlaySessionRequest() const
{
	if (GUnrealEd == nullptr || !OwnedPlaySettings.IsValid())
	{
		return false;
	}

	const TOptional<FRequestPlaySessionParams> QueuedRequest = GUnrealEd->GetPlaySessionRequest();
	return QueuedRequest.IsSet()
		&& QueuedRequest->EditorPlaySettings != OwnedPlaySettings.Get();
}

bool FStoryUIPreviewCoordinator::OwnsActivePlaySession() const
{
	if (GUnrealEd == nullptr || !OwnedPlaySettings.IsValid())
	{
		return false;
	}

	const TOptional<FPlayInEditorSessionInfo> SessionInfo = GUnrealEd->GetPlayInEditorSessionInfo();
	return SessionInfo.IsSet()
		&& SessionInfo->OriginalRequestParams.EditorPlaySettings == OwnedPlaySettings.Get();
}
