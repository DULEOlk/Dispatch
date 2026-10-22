#pragma once

#include "CoreMinimal.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "UObject/StrongObjectPtr.h"
#include "Blueprint/UserWidget.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionDispatchUIBase.h"

class UPlayerNotebookWidget;
class UCommissionDefinition;

enum class EStoryUIPreviewState : uint8
{
	Stopped,
	Starting,
	Running,
	Stopping,
	Failed
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnStoryUIPreviewStateChanged, EStoryUIPreviewState);

/** Owns one isolated in-process PIE run used to preview formal Story UI content. */
class DISPATCHEDITOR_API FStoryUIPreviewCoordinator final
{
public:
	FStoryUIPreviewCoordinator() = default;
	~FStoryUIPreviewCoordinator();

	FStoryUIPreviewCoordinator(const FStoryUIPreviewCoordinator&) = delete;
	FStoryUIPreviewCoordinator& operator=(const FStoryUIPreviewCoordinator&) = delete;

	bool StartCluePreview(const FStoryCluePreviewRequest& Request);
	bool StartNotebookPreview(const FStoryNotebookPreviewRequest& Request);
	bool StartCommissionPreview(const FStoryCommissionPreviewRequest& Request);
	void StopPreview();

	bool IsPreviewRunning() const
	{
		return State == EStoryUIPreviewState::Starting
			|| State == EStoryUIPreviewState::Running
			|| State == EStoryUIPreviewState::Stopping;
	}
	EStoryUIPreviewState GetState() const { return State; }
	const FText& GetLastError() const { return LastError; }
	FOnStoryUIPreviewStateChanged& OnPreviewStateChanged() { return PreviewStateChanged; }

	/** Narrow observation for editor automation; production code should use state and delegates. */
	UPlayerNotebookWidget* GetActiveNotebookForTesting() const { return ActiveNotebook.Get(); }
	UCommissionSelectionUIBase* GetActiveCommissionSelectionForTesting() const
	{
		return ActiveCommissionSelection.Get();
	}
	UUserWidget* GetActiveCommissionDispatchForTesting() const
	{
		return ActiveCommissionDispatch.Get();
	}
	const FCommissionDispatchPreviewResult* GetLastCommissionPreviewResultForTesting() const
	{
		return LastCommissionPreviewResult.GetPtrOrNull();
	}

private:
	void BindPIEDelegates();
	void UnbindPIEDelegates();
	bool CanAcceptPreviewRequest();
	bool QueuePreviewSession(const FSoftObjectPath& PreviewMap);
	void HandlePostPIEStarted(bool bIsSimulating);
	bool StartCluePreviewInPIE(
		class UGameInstance* GameInstance,
		class APlayerController* PlayerController);
	bool StartNotebookPreviewInPIE(class UGameInstance* GameInstance, class APlayerController* PlayerController);
	bool StartCommissionPreviewInPIE(class APlayerController* PlayerController);
	void HandleCommissionSelected(UCommissionDefinition* Definition);
	void HandleCommissionDraftReturned();
	void HandleCommissionPreviewConfirmed(const FCommissionDispatchPreviewResult& Result);
	void ResetCommissionPreviewUI();
	void HandleEndPIE(bool bIsSimulating);
	void HandlePIECanceled();
	void FailBeforeStart(const FText& Error);
	void FailActivePreview(const FText& Error);
	void FailWithoutEndingPlaySession(const FText& Error);
	void ClearOwnedRun(bool bPreserveFailure);
	void QueueNotebookWindowSettingsRestore();
	TFunction<void()> RestoreNotebookWindowSettings;
	void SetState(EStoryUIPreviewState NewState);
	bool OwnsQueuedPlaySessionRequest() const;
	bool HasUnrelatedQueuedPlaySessionRequest() const;
	bool OwnsActivePlaySession() const;

	TOptional<FStoryCluePreviewRequest> PendingClueRequest;
	TOptional<FStoryNotebookPreviewRequest> PendingNotebookRequest;
	TOptional<FStoryCommissionPreviewRequest> PendingCommissionRequest;
	TStrongObjectPtr<ULevelEditorPlaySettings> OwnedPlaySettings;
	TWeakObjectPtr<UPlayerNotebookWidget> ActiveNotebook;
	TStrongObjectPtr<UCommissionSelectionUIBase> ActiveCommissionSelection;
	TStrongObjectPtr<UUserWidget> ActiveCommissionDispatch;
	TStrongObjectPtr<UStoryCommissionPreviewSession> ActiveCommissionSession;
	TOptional<FCommissionDispatchPreviewResult> LastCommissionPreviewResult;
	FDelegateHandle PostPIEStartedHandle;
	FDelegateHandle EndPIEHandle;
	FDelegateHandle CancelPIEHandle;
	FOnStoryUIPreviewStateChanged PreviewStateChanged;
	FText LastError;
	EStoryUIPreviewState State = EStoryUIPreviewState::Stopped;
	bool bOwnsPreviewRun = false;
	bool bRunFailed = false;
	bool bStopRequested = false;
};
