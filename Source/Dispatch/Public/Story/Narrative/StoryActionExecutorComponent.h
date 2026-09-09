#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Story/Narrative/NarrativeTypes.h"
#include "StoryActionExecutorComponent.generated.h"

class UNarrativeRuntimeSubsystem;
class AMailbox;
class AWritingDesk;
class APlayerCharacter;
class ANPCCharacter;
class ULetterWidgetBase;
class UCommissionUIBase;
class UDialogueUIControllerSubsystem;
class UDialogueSubsystem;
class UDailyWritingSubsystem;

/** Executes presentation only; gameplay facts remain the bridge's responsibility. */
UCLASS(ClassGroup=(Story), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UStoryActionExecutorComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UStoryActionExecutorComponent();
	bool StartExecutor(UNarrativeRuntimeSubsystem* InRuntime);
	void StopExecutor();
	UPROPERTY(EditInstanceOnly, Category="Narrative|Targets") TObjectPtr<AMailbox> Mailbox;
	UPROPERTY(EditInstanceOnly, Category="Narrative|Targets") TObjectPtr<AWritingDesk> WritingDesk;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	void HandleRequest(const FNarrativeActionRequest& Request);
	void QueueResult(FGuid RequestID, bool bSuccess, FName Error = NAME_None);
	void ClearOwnedPresentation();
	ANPCCharacter* ResolveNPC(const TSoftObjectPtr<UObject>& Target) const;
	UPROPERTY(Transient) TObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
	UPROPERTY(Transient) TObjectPtr<ULetterWidgetBase> LetterWidget;
	UPROPERTY(Transient) TObjectPtr<UCommissionUIBase> CommissionWidget;
	TWeakObjectPtr<UDialogueUIControllerSubsystem> CommissionUI;
	TWeakObjectPtr<UDialogueSubsystem> Dialogue;
	TWeakObjectPtr<UDailyWritingSubsystem> Writing;
	TWeakObjectPtr<APlayerCharacter> Player;
	TWeakObjectPtr<ANPCCharacter> SceneNPC;
	FNarrativeActionRequest ActiveRequest;
	FNarrativeActionResult PendingResult;
	FGuid DialogueSessionID;
	FName OwnedSceneID;
	FDelegateHandle RequestHandle, LetterHandle, DialogueHandle, WritingHandle, WritingExitHandle, CancelHandle, DispatchHandle;
	bool bPendingResult = false;
	bool bStartingDialogue = false;
	bool bOwnsWriting = false;
	bool bOwnsScene = false;
	uint64 ResultFrame = 0;
};
