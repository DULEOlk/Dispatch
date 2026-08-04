#pragma once

#include "AITypes.h"
#include "CoreMinimal.h"
#include "Navigation/PathFollowingComponent.h"
#include "NPC/NPCSceneTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "NPCSceneSubsystem.generated.h"

class AAIController;
class ANPCCharacter;
class ANPCSceneAnchor;
class APawn;
class UDataTable;
class UDialogueSubsystem;
struct FPathFollowingResult;
enum class ENPCBehaviorMode : uint8;

UCLASS(BlueprintType)
class DISPATCH_API UNPCSceneSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "NPC|Scene")
	bool PlayNPCScene(FName SceneID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Scene")
	bool StopNPCScene(FName NPCID, bool bRestorePreviousState);

	UFUNCTION(BlueprintCallable, Category = "NPC|Scene")
	bool AbortNPCScene(FName NPCID);

	UFUNCTION(BlueprintPure, Category = "NPC|Scene")
	bool IsNPCSceneActive(FName NPCID) const;

	UFUNCTION(BlueprintPure, Category = "NPC|Scene")
	FName GetActiveSceneID(FName NPCID) const;

	UFUNCTION(BlueprintPure, Category = "NPC|Scene")
	ENPCSceneStatus GetNPCSceneStatus(FName NPCID) const;

	FName GetNPCIDForScene(FName SceneID) const;
	void RegisterAnchor(ANPCSceneAnchor* Anchor);
	void UnregisterAnchor(ANPCSceneAnchor* Anchor);

#if WITH_DEV_AUTOMATION_TESTS
	void SetNPCSceneTableForTesting(UDataTable* Table);
	void SetDialogueSubsystemForTesting(UDialogueSubsystem* Dialogue);
	void SetDeferMovesForTesting(bool bDefer) { bDeferMovesForTesting = bDefer; }
	void CompleteMoveForTesting(FName NPCID, bool bSuccess);
	void EvaluateWaitingEntryDialoguesForTesting(APawn* PlayerPawn, bool bHasLineOfSight);
#endif

private:
	struct FActiveNPCScene
	{
		FName SceneID;
		FName NPCID;
		TWeakObjectPtr<ANPCCharacter> NPC;
		TWeakObjectPtr<ANPCSceneAnchor> Anchor;
		FNPCSceneRow Row;
		FTransform PreviousTransform;
		ENPCBehaviorMode PreviousBehaviorMode;
		ENPCRoutineState PreviousRoutineState = ENPCRoutineState::Idle;
		FName PreviousInteractionDialogueTreeID;
		FName PreviousSceneInteractionSetID;
		FName StartedEntryDialogueID;
		ENPCSceneStatus Status = ENPCSceneStatus::Inactive;
		TWeakObjectPtr<AAIController> MoveController;
		uint32 MoveRequestID = 0;
	};

	const UDataTable* ResolveSceneTable() const;
	ANPCCharacter* ResolveNPC(FName NPCID) const;
	ANPCSceneAnchor* ResolveAnchor(FName AnchorID);
	bool ValidateRow(FName SceneID, const FNPCSceneRow& Row) const;
	bool FinalizeArrival(FActiveNPCScene& Record);
	bool TryStartEntryDialogue(FActiveNPCScene& Record);
	void EvaluateWaitingEntryDialogues();
	void EvaluateWaitingEntryDialogues(APawn* PlayerPawn, const bool* LineOfSightOverride);
	bool CanNPCSeePlayer(const FActiveNPCScene& Record, APawn* PlayerPawn, const bool* LineOfSightOverride) const;
	void FinishMove(FActiveNPCScene& Record, bool bSuccess);
	void FailScene(FActiveNPCScene& Record, const TCHAR* Reason);
	void RestorePreviousState(FActiveNPCScene& Record);
	void EnsureDialogueBindings();
	UDialogueSubsystem* ResolveDialogueSubsystem() const;
	void HandleMoveCompleted(AAIController* Controller, FAIRequestID RequestID, const FPathFollowingResult& Result);
	void HandleDialogueStarted(FName DialogueTreeID, ANPCCharacter* NPC);
	void HandleDialogueEnded(FName DialogueTreeID, ANPCCharacter* NPC);

	TMap<FName, FActiveNPCScene> ActiveScenes;
	TMap<FName, TArray<TWeakObjectPtr<ANPCSceneAnchor>>> AnchorsByID;
	TMap<TWeakObjectPtr<AAIController>, FDelegateHandle> BoundMoveControllers;
	FDelegateHandle DialogueStartedHandle;
	FDelegateHandle DialogueEndedHandle;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> SceneTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueSubsystem> DialogueSubsystemForTesting;
	bool bUseSceneTableForTesting = false;
	bool bDeferMovesForTesting = false;
	FTimerHandle EntryDialogueEvaluationTimer;
};
