#pragma once

#include "CoreMinimal.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DialogueSubsystem.generated.h"

class UDataTable;
class UClueSubsystem;
class UStoryWorldStateSubsystem;
class ANPCCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnDialogueNodeStarted, FName, NodeID, const FDialogueNodeRow&, Node);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDialogueEnded, FName, DialogueTreeID);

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

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool StartDialogue(FName DialogueTreeID);

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool AdvanceDialogue(int32 ChoiceIndex = 0);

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
	TArray<FDialogueChoiceOption> GetAvailableChoices() const;

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool EvaluateConditions(const TArray<FDialogueCondition>& Conditions) const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetDialogueTableForTesting(UDataTable* InTable);
	void SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem);
	void SetWorldStateForTesting(UStoryWorldStateSubsystem* InState);
#endif

private:
	const UDataTable* ResolveDialogueTable() const;
	UClueSubsystem* ResolveClueSubsystem() const;
	UStoryWorldStateSubsystem* ResolveWorldState() const;
	const FDialogueNodeRow* FindNodeRow(FName NodeID) const;

	FName ActiveDialogueID;
	FName CurrentNodeID;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> DialogueTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UClueSubsystem> ClueSubsystemForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UStoryWorldStateSubsystem> WorldStateForTesting;

	bool bUseDialogueTableForTesting = false;
};
