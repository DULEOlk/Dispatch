#pragma once

#include "CoreMinimal.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Story/Narrative/NarrativeTypes.h"
#include "DialogueSubsystem.generated.h"

class UDataTable;
class UDialogueDefinition;
class UClueSubsystem;
class UCommissionSubsystem;
class UStoryWorldStateSubsystem;
class ANPCCharacter;
enum class ENPCBehaviorMode : uint8;
enum class ENPCRoutineState : uint8;
enum class ENPCInteractionActionType : uint8;
struct FNPCInteractionOption;

UENUM(BlueprintType)
enum class EDialogueSessionMode : uint8
{
	Story,
	PlayerInteraction
};

enum class EDialogueEffectApplyResult : uint8
{
	Succeeded,
	Finished,
	Failed
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnDialogueNodeStarted, FName, NodeID, const FDialogueNodeRow&, Node);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDialogueEnded, FName, DialogueTreeID);

DECLARE_MULTICAST_DELEGATE_TwoParams(
	FOnDialogueForNPCNative, FName, ANPCCharacter*);

DECLARE_MULTICAST_DELEGATE_TwoParams(
	FOnDialogueNodeStartedNative, FName, const FDialogueNodeRow&);

DECLARE_MULTICAST_DELEGATE_OneParam(
	FOnDialogueEndedWithIDNative, FName);

DECLARE_MULTICAST_DELEGATE(FOnInteractionMenuChangedNative);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDialogueModeChangedNative, EDialogueSessionMode);
DECLARE_MULTICAST_DELEGATE_OneParam(FDialogueStoryEventNative, const FNarrativeTriggerEvent&);
DECLARE_MULTICAST_DELEGATE_TwoParams(
	FOnSpecialInteractionRequestedNative, ENPCInteractionActionType, ANPCCharacter*);

UCLASS(BlueprintType)
class DISPATCH_API UDialogueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Dialogue")
	FOnDialogueNodeStarted OnDialogueNodeStarted;

	UPROPERTY(BlueprintAssignable, Category = "Dialogue")
	FOnDialogueEnded OnDialogueEnded;

	FSimpleMulticastDelegate OnDialogueEndedNative;
	FSimpleMulticastDelegate OnDialogueSessionClosedNative;
	FOnDialogueForNPCNative OnDialogueStartedForNPCNative;
	FOnDialogueForNPCNative OnDialogueEndedForNPCNative;
	FOnDialogueNodeStartedNative OnDialogueNodeStartedNative;
	FOnDialogueEndedWithIDNative OnDialogueEndedWithIDNative;
	FOnInteractionMenuChangedNative OnInteractionMenuChanged;
	FOnDialogueModeChangedNative OnDialogueModeChanged;
	FOnSpecialInteractionRequestedNative OnSpecialInteractionRequested;
	FDialogueStoryEventNative OnStoryEventNative;
	FGuid GetNarrativeSessionID() const { return NarrativeSessionID; }
	const TArray<FNarrativeTriggerEvent>& GetNarrativeEventHistory() const { return NarrativeEventHistory; }

	UFUNCTION(BlueprintCallable, Category = "Dialogue", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy Dialogue DataTable lookup. Use StartDialogueDefinition."))
	bool StartDialogue(FName DialogueTreeID);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool StartDialogueDefinition(UDialogueDefinition* Dialogue);

	UFUNCTION(BlueprintCallable, Category = "Dialogue", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy Dialogue DataTable lookup. Use StartDialogueDefinitionForNPC."))
	bool StartDialogueForNPC(ANPCCharacter* TargetNPC, FName DialogueTreeID);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool StartDialogueDefinitionForNPC(ANPCCharacter* TargetNPC, UDialogueDefinition* Dialogue);

	UFUNCTION(BlueprintCallable, Category = "Dialogue", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy Dialogue DataTable lookup. Use StartDialogueDefinitionForNPC."))
	bool StartStoryDialogueForNPC(ANPCCharacter* TargetNPC, FName DialogueTreeID);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool StartNPCInteraction(ANPCCharacter* TargetNPC);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool ContinueDialogue();

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool SelectDialogueChoice(FName ChoiceID);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool SelectInteractionOption(FName OptionID);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool AdvanceDialogue(int32 ChoiceIndex = 0);

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool CanPlayerCloseCurrentSession() const;

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool RequestCloseDialogueSession();

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void CloseDialogueSession();

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void EndDialogue();

	const FDialogueNodeRow* GetCurrentNode() const;

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	FName GetCurrentNodeID() const { return CurrentNodeID; }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	FName GetActiveDialogueID() const { return ActiveDialogueID; }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool IsDialogueActive() const { return !ActiveDialogueID.IsNone(); }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool IsDialogueSessionActive() const { return bSessionActive; }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	EDialogueSessionMode GetSessionMode() const { return SessionMode; }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	ANPCCharacter* GetCurrentDialogueNPC() const { return CurrentDialogueNPC.Get(); }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	TArray<FDialogueChoiceOption> GetAvailableChoices() const;

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	TArray<FNPCInteractionOption> GetAvailableInteractionOptions() const;

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool EvaluateConditions(const TArray<FDialogueCondition>& Conditions) const;

	bool EvaluateConditionsForNPC(const TArray<FDialogueCondition>& Conditions, ANPCCharacter* NPC) const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetDialogueTableForTesting(UDataTable* InTable);
	void SetInteractionTableForTesting(UDataTable* InTable);
	void SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem);
	void SetWorldStateForTesting(UStoryWorldStateSubsystem* InState);
	void SetCommissionSubsystemForTesting(UCommissionSubsystem* InCommissionSubsystem);
#endif

private:
	void PublishNarrativeEvent(const FNarrativeTriggerEvent& Event);
	void PublishDialogueResult(UDialogueDefinition* Definition, FGuid SessionID, FName Result);
	FGuid NarrativeSessionID;
	bool bFinishingDialogue = false;
	bool bDeferringNarrativeEvents = false;
	UPROPERTY(Transient) TArray<FNarrativeTriggerEvent> NarrativeEventHistory;
	UPROPERTY(Transient) TArray<FNarrativeTriggerEvent> DeferredNarrativeEvents;
	void AbortDialogueSession();
	void EndDialogueInternal(bool bBroadcastCompletion);
	bool StartDialogueDefinitionInternal(UDialogueDefinition* Dialogue, ANPCCharacter* TargetNPC);
	bool StartDialogueInternal(
		FName DialogueTreeID,
		ANPCCharacter* TargetNPC,
		EDialogueSessionMode NewMode,
		bool bReuseExistingSession);
	const UDataTable* ResolveDialogueTable() const;
	const UDataTable* ResolveInteractionTable() const;
	UClueSubsystem* ResolveClueSubsystem() const;
	UStoryWorldStateSubsystem* ResolveWorldState() const;
	UCommissionSubsystem* ResolveCommissionSubsystem() const;
	const FDialogueNodeRow* FindNodeRow(FName NodeID) const;
	EDialogueEffectApplyResult ApplyDialogueEffects(const TArray<FDialogueEffect>& Effects);
	EDialogueEffectApplyResult ApplyCurrentNodeEffects();
	int32 ResolveCurrentStoryDay() const;
	TArray<FNPCInteractionOption> EvaluateInteractionOptions(ANPCCharacter* NPC, FName InteractionSetID) const;

	FName ActiveDialogueID;
	FName CurrentNodeID;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueDefinition> ActiveDialogueDefinition = nullptr;
	FName CurrentInteractionSetID;
	EDialogueSessionMode SessionMode = EDialogueSessionMode::Story;
	bool bReturnToMenu = true;
	bool bSessionActive = false;

	UPROPERTY(Transient)
	TWeakObjectPtr<ANPCCharacter> CurrentDialogueNPC;

	ENPCBehaviorMode PreviousNPCBehaviorMode;
	ENPCRoutineState PreviousNPCRoutineState;
	bool bHasNPCStateSnapshot = false;
	uint64 DialogueGeneration = 0;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> DialogueTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> InteractionTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UClueSubsystem> ClueSubsystemForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UStoryWorldStateSubsystem> WorldStateForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UCommissionSubsystem> CommissionSubsystemForTesting;

	bool bUseDialogueTableForTesting = false;
	bool bUseInteractionTableForTesting = false;
};
