#include "StoryWorkspace/StoryUIPreviewCoordinator.h"

#include "Blueprint/UserWidget.h"
#include "Commission/CommissionDefinition.h"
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
#include "Widget/CommissionCardWidgetBase.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionDispatchUIBase.h"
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
	ResetCommissionPreviewUI();
	bStopRequested = true;
	if (bOwnsPreviewRun && GUnrealEd != nullptr)
	{
		if (OwnsActivePlaySession())
		{
			if (!HasUnrelatedQueuedPlaySessionRequest())
			{
				QueueNotebookWindowSettingsRestore();
				GUnrealEd->RequestEndPlayMap();
			}
		}
		else if (!GUnrealEd->IsPlayingSessionInEditor() && OwnsQueuedPlaySessionRequest())
		{
			GUnrealEd->CancelRequestPlaySession();
		}
	}

	ActiveNotebook.Reset();
	PendingClueRequest.Reset();
	PendingCommissionRequest.Reset();
	PendingNotebookRequest.Reset();
	bOwnsPreviewRun = false;
	OwnedPlaySettings.Reset();
}

bool FStoryUIPreviewCoordinator::StartCluePreview(const FStoryCluePreviewRequest& Request)
{
	if (!CanAcceptPreviewRequest())
	{
		return false;
	}

	TArray<FText> ValidationErrors;
	if (!Request.Validate(ValidationErrors))
	{
		FailBeforeStart(JoinValidationErrors(ValidationErrors));
		return false;
	}

	PendingClueRequest = Request;
	PendingCommissionRequest.Reset();
	PendingNotebookRequest.Reset();
	if (!QueuePreviewSession(Request.PreviewMap))
	{
		PendingClueRequest.Reset();
		return false;
	}
	return true;
}

bool FStoryUIPreviewCoordinator::StartCommissionPreview(
	const FStoryCommissionPreviewRequest& Request)
{
	if (!CanAcceptPreviewRequest())
	{
		return false;
	}

	TArray<FText> ValidationErrors;
	if (!Request.Validate(ValidationErrors))
	{
		FailBeforeStart(JoinValidationErrors(ValidationErrors));
		return false;
	}

	PendingCommissionRequest = Request;
	PendingClueRequest.Reset();
	PendingNotebookRequest.Reset();
	if (!QueuePreviewSession(Request.PreviewMap))
	{
		PendingCommissionRequest.Reset();
		return false;
	}
	return true;
}

bool FStoryUIPreviewCoordinator::StartNotebookPreview(const FStoryNotebookPreviewRequest& Request)
{
	if (!CanAcceptPreviewRequest()) return false;
	TArray<FText> Errors;
	if (!Request.Validate(Errors)) { FailBeforeStart(JoinValidationErrors(Errors)); return false; }
	PendingNotebookRequest = Request;
	PendingClueRequest.Reset(); PendingCommissionRequest.Reset();
	if (!QueuePreviewSession(Request.PreviewMap)) { PendingNotebookRequest.Reset(); return false; }
	return true;
}

bool FStoryUIPreviewCoordinator::CanAcceptPreviewRequest()
{
	if (!bOwnsPreviewRun)
	{
		return true;
	}
	if (!bRunFailed)
	{
		LastError = FText::FromString(TEXT(
			"This Story UI preview already owns an active or requested play session."));
	}
	return false;
}

bool FStoryUIPreviewCoordinator::QueuePreviewSession(
	const FSoftObjectPath& PreviewMap)
{
	if (GUnrealEd == nullptr)
	{
		FailBeforeStart(FText::FromString(
			TEXT("Story UI preview requires a running Unreal Editor instance.")));
		return false;
	}
	if (GUnrealEd->IsPlaySessionInProgress())
	{
		FailBeforeStart(FText::FromString(
			TEXT("Story UI preview cannot start while another editor play session is active or requested.")));
		return false;
	}

	ActiveNotebook.Reset();
	ResetCommissionPreviewUI();
	LastError = FText::GetEmpty();
	bOwnsPreviewRun = true;
	bRunFailed = false;
	bStopRequested = false;
	BindPIEDelegates();

	FRequestPlaySessionParams Params;
	Params.SessionDestination = EPlaySessionDestinationType::InProcess;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.GlobalMapOverride = PreviewMap.GetLongPackageName();
	Params.bAllowOnlineSubsystem = false;
	OwnedPlaySettings.Reset(NewObject<ULevelEditorPlaySettings>(GetTransientPackage()));
	OwnedPlaySettings->SetPlayNetMode(EPlayNetMode::PIE_Standalone);
	OwnedPlaySettings->SetRunUnderOneProcess(true);
	OwnedPlaySettings->SetPlayNumberOfClients(1);
	OwnedPlaySettings->bLaunchSeparateServer = false;
	if (PendingNotebookRequest.IsSet())
	{
		const ULevelEditorPlaySettings* Defaults = GetDefault<ULevelEditorPlaySettings>();
		RestoreNotebookWindowSettings = [Width = Defaults->NewWindowWidth, Height = Defaults->NewWindowHeight,
			Position = Defaults->NewWindowPosition, LastSize = Defaults->LastSize, Positions = Defaults->MultipleInstancePositions]()
		{
			ULevelEditorPlaySettings* Settings = GetMutableDefault<ULevelEditorPlaySettings>();
			Settings->NewWindowWidth = Width; Settings->NewWindowHeight = Height;
			Settings->NewWindowPosition = Position; Settings->LastSize = LastSize;
			Settings->MultipleInstancePositions = Positions;
			Settings->SaveConfig();
		};
		OwnedPlaySettings->NewWindowWidth = 1280;
		OwnedPlaySettings->NewWindowHeight = 720;
		OwnedPlaySettings->LastSize = FIntPoint(1280, 720);
		OwnedPlaySettings->CenterNewWindow = true;
	}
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
	if (!bOwnsPreviewRun || State != EStoryUIPreviewState::Starting
		|| (!PendingClueRequest.IsSet() && !PendingCommissionRequest.IsSet() && !PendingNotebookRequest.IsSet()))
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
	const bool bRequestStillValid = PendingNotebookRequest.IsSet()
		? PendingNotebookRequest->Validate(PostStartValidationErrors)
		: PendingCommissionRequest.IsSet()
		? PendingCommissionRequest->Validate(PostStartValidationErrors)
		: PendingClueRequest->Validate(PostStartValidationErrors);
	if (!bRequestStillValid)
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Story UI preview inputs changed after the PIE request was queued:\n%s"),
			*JoinValidationErrors(PostStartValidationErrors).ToString())));
		return;
	}

	const FPlayablePIEContext PIEContext = FindPlayablePIEContext();
	if (PIEContext.GameInstance == nullptr || PIEContext.PlayerController == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview could not resolve a non-dedicated PIE GameInstance with a local PlayerController.")));
		return;
	}

	const bool bStartedInPIE = PendingNotebookRequest.IsSet()
		? StartNotebookPreviewInPIE(PIEContext.GameInstance, PIEContext.PlayerController)
		: PendingCommissionRequest.IsSet()
		? StartCommissionPreviewInPIE(PIEContext.PlayerController)
		: StartCluePreviewInPIE(
			PIEContext.GameInstance,
			PIEContext.PlayerController);
	if (!bStartedInPIE)
	{
		return;
	}

	LastError = FText::GetEmpty();
	SetState(EStoryUIPreviewState::Running);
}

bool FStoryUIPreviewCoordinator::StartNotebookPreviewInPIE(UGameInstance* GameInstance, APlayerController* PlayerController)
{
	if (!PendingNotebookRequest.IsSet()) return false;
	TArray<FQuestInfo> Quests; TArray<FDispatchItemInfo> Items; TArray<FText> Errors;
	if (!PendingNotebookRequest->BuildContents(Quests, Items, Errors))
	{
		FailActivePreview(JoinValidationErrors(Errors)); return false;
	}
	if (!PendingNotebookRequest->Day.IsNull())
	{
		// Reuse the existing isolated Day/catalog collection path, with zero or more selected clues.
		PendingClueRequest = static_cast<const FStoryCluePreviewRequest&>(*PendingNotebookRequest);
		const bool bCreated = StartCluePreviewInPIE(GameInstance, PlayerController);
		PendingClueRequest.Reset();
		if (!bCreated) return false;
	}
	else
	{
		UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(PlayerController,
			PendingNotebookRequest->NotebookWidgetClass.LoadSynchronous());
		if (!Notebook) { FailActivePreview(FText::FromString(TEXT("无法创建玩家记录本预览。"))); return false; }
		Notebook->bEnableSimpleClueTestOnConstruct = false;
		Notebook->bUseRuntimeCommissionRecords = false;
		Notebook->SetIsFocusable(true);
		Notebook->AddToViewport();
		ActiveNotebook = Notebook;
		Notebook->BuildCluePage(0);
	}
	UPlayerNotebookWidget* Notebook = ActiveNotebook.Get();
	if (!Notebook) return false;
	Notebook->SetIsFocusable(true);
    TArray<FNotebookCommissionRecord> Records;
    Notebook->bUseRuntimeCommissionRecords=false;
    if(!PendingNotebookRequest->BuildAssociatedRecords(Records,Errors) || !Notebook->BuildAssociatedQuestRecords(Records))
    {FailActivePreview(FText::FromString(TEXT("无法读取记录本关联资料，请检查委托与NPC引用。")));return false;}
	Notebook->BuildInventoryGrid(Items);
	PlayerController->bShowMouseCursor = true;
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Notebook->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputMode);
	return true;
}

bool FStoryUIPreviewCoordinator::StartCluePreviewInPIE(
	UGameInstance* PIEGameInstance,
	APlayerController* PlayerController)
{
	if (!PendingClueRequest.IsSet())
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview lost its clue request during PIE startup.")));
		return false;
	}

	UStoryCampaignDefinition* Campaign = PendingClueRequest->Campaign.LoadSynchronous();
	UStoryContentCatalog* Catalog = Campaign != nullptr ? Campaign->ContentCatalog : nullptr;
	UDayDefinition* Day = PendingClueRequest->Day.LoadSynchronous();
	UClass* NotebookWidgetClass = PendingClueRequest->NotebookWidgetClass.LoadSynchronous();
	if (Campaign == nullptr || Catalog == nullptr || Day == nullptr || NotebookWidgetClass == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview inputs became unavailable after validation; reselect the Campaign, Day, and notebook Widget.")));
		return false;
	}

	UClueSubsystem* PIEClues = PIEGameInstance->GetSubsystem<UClueSubsystem>();
	UDailyWritingSubsystem* PIEWriting = PIEGameInstance->GetSubsystem<UDailyWritingSubsystem>();
	if (PIEClues == nullptr || PIEWriting == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("The isolated PIE GameInstance is missing the clue or daily writing subsystem.")));
		return false;
	}

	PIEClues->SetContentCatalog(Catalog);
	for (const TSoftObjectPtr<UClueDefinition>& ClueReference : PendingClueRequest->CollectedClues)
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
			return false;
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
			return false;
		}
	}

	if (!PIEWriting->BeginDay(Day))
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Story UI preview could not begin Day %s (DayNumber %d) in the isolated PIE GameInstance."),
			*PendingClueRequest->Day.ToSoftObjectPath().ToString(),
			Day->DayNumber)));
		return false;
	}

	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(
		PlayerController, NotebookWidgetClass);
	if (Notebook == nullptr)
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Story UI preview could not create notebook Widget class %s in PIE."),
			*PendingClueRequest->NotebookWidgetClass.ToSoftObjectPath().ToString())));
		return false;
	}

	// User-authored widgets may still have the deprecated debug checkbox enabled.
	// Change this instance only, before Construct can inject the legacy A/B/D fixture.
	Notebook->bEnableSimpleClueTestOnConstruct = false;
	Notebook->bUseRuntimeCommissionRecords = false;
	Notebook->SetIsFocusable(true);
	Notebook->AddToViewport();
	ActiveNotebook = Notebook;
	return true;
}

bool FStoryUIPreviewCoordinator::StartCommissionPreviewInPIE(
	APlayerController* PlayerController)
{
	if (!PendingCommissionRequest.IsSet())
	{
		FailActivePreview(FText::FromString(
			TEXT("Story UI preview lost its commission request during PIE startup.")));
		return false;
	}

	UClass* SelectionClass =
		PendingCommissionRequest->SelectionWidgetClass.LoadSynchronous();
	UClass* CardClass = PendingCommissionRequest->CardWidgetClass.LoadSynchronous();
	UClass* DispatchClass =
		PendingCommissionRequest->DispatchWidgetClass.LoadSynchronous();
	if (SelectionClass == nullptr || CardClass == nullptr || DispatchClass == nullptr)
	{
		FailActivePreview(FText::FromString(
			TEXT("Commission preview Widget classes became unavailable after validation.")));
		return false;
	}

	UCommissionSelectionUIBase* Selection =
		CreateWidget<UCommissionSelectionUIBase>(PlayerController, SelectionClass);
	if (Selection == nullptr)
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Commission preview could not create selection Widget class %s in PIE."),
			*PendingCommissionRequest->SelectionWidgetClass.ToSoftObjectPath().ToString())));
		return false;
	}

	Selection->CardWidgetClass = CardClass;
	Selection->SetIsFocusable(true);
	Selection->AddToViewport();
	ActiveCommissionSession.Reset(NewObject<UStoryCommissionPreviewSession>(GetTransientPackage(), NAME_None, RF_Transient));
	FText DataError;
	if (!ActiveCommissionSession->Initialize(PendingCommissionRequest->bUseAssets, PendingCommissionRequest->Assets, DataError))
	{
		Selection->RemoveFromParent();
		FailActivePreview(DataError);
		return false;
	}
	const TArray<UCommissionDefinition*> Definitions = ActiveCommissionSession->GetCommissions();
	if (!Selection->InitializeCommissionSelection(Definitions))
	{
		Selection->RemoveFromParent();
		FailActivePreview(FText::FromString(
			TEXT("Commission preview could not initialize its transient commission choices.")));
		return false;
	}

	Selection->OnCommissionSelectedNative.AddRaw(
		this,
		&FStoryUIPreviewCoordinator::HandleCommissionSelected);
	Selection->OnSelectionReturnRequestedNative.AddRaw(
		this, &FStoryUIPreviewCoordinator::StopPreview);
	ActiveCommissionSelection.Reset(Selection);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Selection->TakeWidget());
	PlayerController->SetInputMode(InputMode);
	PlayerController->bShowMouseCursor = true;
	return true;
}

void FStoryUIPreviewCoordinator::HandleCommissionSelected(
	UCommissionDefinition* Definition)
{
	UCommissionSelectionUIBase* Selection = ActiveCommissionSelection.Get();
	if (!PendingCommissionRequest.IsSet()
		|| !IsValid(Selection)
		|| !IsValid(Definition)
		|| Selection->SelectedCommission != Definition)
	{
		return;
	}

	APlayerController* PlayerController = Selection->GetOwningPlayer();
	UClass* DispatchClass =
		PendingCommissionRequest->DispatchWidgetClass.LoadSynchronous();
	UCommissionDispatchUIBase* DispatchWidget = PlayerController != nullptr && DispatchClass != nullptr
		? CreateWidget<UCommissionDispatchUIBase>(PlayerController, DispatchClass)
		: nullptr;
	if (DispatchWidget == nullptr)
	{
		FailActivePreview(FText::FromString(FString::Printf(
			TEXT("Commission preview could not open dispatch Widget class %s."),
			*PendingCommissionRequest->DispatchWidgetClass.ToSoftObjectPath().ToString())));
		return;
	}

	if (!ActiveCommissionSession.IsValid() || !ActiveCommissionSession->InitializeDraft(Definition, DispatchWidget))
	{
		FailActivePreview(FText::FromString(TEXT("无法找到所选委托对应的预览 NPC 数据。")));
		return;
	}
	Selection->OnCommissionSelectedNative.RemoveAll(this);
	Selection->OnSelectionReturnRequestedNative.RemoveAll(this);
	Selection->RemoveFromParent();
	DispatchWidget->SetIsFocusable(true);
	DispatchWidget->AddToViewport();
	DispatchWidget->OnCommissionDispatchReturnRequestedNative.AddRaw(
		this, &FStoryUIPreviewCoordinator::HandleCommissionDraftReturned);
	DispatchWidget->OnCommissionDispatchPreviewConfirmedNative.AddRaw(
		this, &FStoryUIPreviewCoordinator::HandleCommissionPreviewConfirmed);
	ActiveCommissionDispatch.Reset(DispatchWidget);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(DispatchWidget->TakeWidget());
	PlayerController->SetInputMode(InputMode);
	PlayerController->bShowMouseCursor = true;
}

void FStoryUIPreviewCoordinator::HandleCommissionDraftReturned()
{
	UCommissionDispatchUIBase* DispatchWidget = Cast<UCommissionDispatchUIBase>(ActiveCommissionDispatch.Get());
	UCommissionSelectionUIBase* Selection = ActiveCommissionSelection.Get();
	if (DispatchWidget == nullptr || Selection == nullptr || !PendingCommissionRequest.IsSet())
	{
		return;
	}

	DispatchWidget->OnCommissionDispatchReturnRequestedNative.RemoveAll(this);
	DispatchWidget->OnCommissionDispatchPreviewConfirmedNative.RemoveAll(this);
	DispatchWidget->RemoveFromParent();
	ActiveCommissionDispatch.Reset();

	TArray<UCommissionDefinition*> Choices;
	const int32 PreviousSelectionIndex = Selection->SelectedCommissionIndex;
	for (UCommissionDefinition* Definition : Selection->AvailableCommissions)
	{
		Choices.Add(Definition);
	}
	Selection->InitializeCommissionSelection(Choices);
	Selection->SelectCommissionByIndex(PreviousSelectionIndex);
	Selection->OnCommissionSelectedNative.AddRaw(
		this, &FStoryUIPreviewCoordinator::HandleCommissionSelected);
	Selection->OnSelectionReturnRequestedNative.AddRaw(
		this, &FStoryUIPreviewCoordinator::StopPreview);
	Selection->SetIsFocusable(true);
	Selection->AddToViewport();

	APlayerController* PlayerController = Selection->GetOwningPlayer();
	if (PlayerController != nullptr)
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Selection->TakeWidget());
		PlayerController->SetInputMode(InputMode);
		PlayerController->bShowMouseCursor = true;
	}
}

void FStoryUIPreviewCoordinator::HandleCommissionPreviewConfirmed(
	const FCommissionDispatchPreviewResult& Result)
{
	if (LastCommissionPreviewResult.IsSet())
	{
		return;
	}
	LastCommissionPreviewResult = Result;
}

void FStoryUIPreviewCoordinator::ResetCommissionPreviewUI()
{
	if (UCommissionSelectionUIBase* Selection = ActiveCommissionSelection.Get())
	{
		Selection->OnCommissionSelectedNative.RemoveAll(this);
		Selection->OnSelectionReturnRequestedNative.RemoveAll(this);
		Selection->AvailableCommissions.Reset();
		Selection->SelectedCommission = nullptr;
		Selection->SelectedCommissionIndex = INDEX_NONE;
		Selection->RemoveFromParent();
	}
	if (UUserWidget* DispatchWidget = ActiveCommissionDispatch.Get())
	{
		if (UCommissionDispatchUIBase* Dossier = Cast<UCommissionDispatchUIBase>(DispatchWidget))
		{
			Dossier->OnCommissionDispatchReturnRequestedNative.RemoveAll(this);
			Dossier->OnCommissionDispatchPreviewConfirmedNative.RemoveAll(this);
		}
		DispatchWidget->RemoveFromParent();
	}
	ActiveCommissionDispatch.Reset();
	ActiveCommissionSelection.Reset();
	LastCommissionPreviewResult.Reset();
	if (ActiveCommissionSession.IsValid()) ActiveCommissionSession->Reset();
	ActiveCommissionSession.Reset();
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
	QueueNotebookWindowSettingsRestore();
	ClearOwnedRun(bRunFailed);
}

void FStoryUIPreviewCoordinator::QueueNotebookWindowSettingsRestore()
{
	if (!RestoreNotebookWindowSettings) return;
	// EndPIE fires before the engine persists its cached window size. Restore after that,
	// without capturing this coordinator, which the workspace may already have destroyed.
	const TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
	*Handle = FEditorDelegates::ShutdownPIE.AddLambda(
		[Restore = MoveTemp(RestoreNotebookWindowSettings), Handle](bool) mutable
		{
			Restore();
			FEditorDelegates::ShutdownPIE.Remove(*Handle);
		});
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
	ResetCommissionPreviewUI();
	PendingClueRequest.Reset();
	PendingCommissionRequest.Reset();
	PendingNotebookRequest.Reset();
	bOwnsPreviewRun = false;
	UnbindPIEDelegates();
	OwnedPlaySettings.Reset();
	RestoreNotebookWindowSettings = nullptr;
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
