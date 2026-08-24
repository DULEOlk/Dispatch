#pragma once

#include "CoreMinimal.h"
#include "Story/Narrative/NarrativeFactLedger.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "NarrativeRuntimeSubsystem.generated.h"

class UStoryCampaignDefinition;
class UStoryEpisodeDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FNarrativeActionRequestedDynamic,
	const FNarrativeActionRequest&,
	Request);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FNarrativeActionRequestedNative,
	const FNarrativeActionRequest&);

UENUM(BlueprintType)
enum class ENarrativeNodeRunState : uint8
{
	Idle,
	Running,
	WaitingForAction,
	EpisodeCompleted,
	Failed
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNarrativeEpisodeResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly)
	FName CompletedEpisodeID = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	FName ExitID = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<UStoryEpisodeDefinition> NextEpisode = nullptr;

	UPROPERTY(BlueprintReadOnly)
	FName NextEntryID = NAME_None;
};

UCLASS()
class DISPATCH_API UNarrativeRuntimeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Narrative")
	FNarrativeActionRequestedDynamic OnNarrativeActionRequested;

	bool StartCampaign(UStoryCampaignDefinition* Campaign, FText& OutError);
	bool StartEpisode(UStoryEpisodeDefinition* Episode, FName EntryID, FText& OutError);
	bool RestoreCompletedEpisodeFromHistory(
		UStoryCampaignDefinition* Campaign,
		const TArray<FStoryFactRecord>& History,
		FText& OutError);
	bool RecordExternalFact(const FStoryFactRecord& Fact);
	FNarrativeActionRequestedNative& OnNarrativeActionRequestedNative();

	UFUNCTION(BlueprintCallable, Category = "Narrative")
	bool CompleteAction(const FNarrativeActionResult& Result, FText& OutError);

	UFUNCTION(BlueprintCallable, Category = "Narrative")
	bool FailAction(FGuid RequestID, FName ErrorCode, FText& OutError);

	UFUNCTION(BlueprintPure, Category = "Narrative")
	bool IsWaitingForAction() const;

	ENarrativeNodeRunState GetRunState() const;
	UStoryCampaignDefinition* GetActiveCampaign() const;
	UStoryEpisodeDefinition* GetActiveEpisode() const;
	FName GetActiveNodeID() const;
	const FNarrativeFactLedger& GetFactLedger() const;
	const FNarrativeEpisodeResult& GetLastEpisodeResult() const;

private:
	bool CheckTraversalLimit(FText& OutError);
	bool EnterNode(FName NodeID, FText& OutError);
	bool ProcessActionResult(const FNarrativeActionResult& Result, FText& OutError);
	bool CompleteSynchronousNode(FText& OutError);
	bool FinishEpisode(const FNarrativeNodeDefinition& Node, bool bApplyExitEffects, FText& OutError);
	bool AdvanceFromCurrentNode(FText& OutError);
	void FailRuntime(const FText& Error);

	UPROPERTY(Transient)
	TObjectPtr<UStoryCampaignDefinition> ActiveCampaign = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UStoryEpisodeDefinition> ActiveEpisode = nullptr;

	UPROPERTY(Transient)
	FNarrativeEpisodeResult LastEpisodeResult;

	UPROPERTY(Transient)
	FNarrativeActionRequest ActiveRequest;

	FNarrativeFactLedger FactLedger;
	FNarrativeActionRequestedNative NarrativeActionRequestedNative;
	FNarrativeActionResult DeferredActionResult;
	ENarrativeNodeRunState RunState = ENarrativeNodeRunState::Idle;
	FName ActiveNodeID = NAME_None;
	int32 SynchronousStepCount = 0;
	bool bPublishingActionRequest = false;
	bool bHasDeferredActionResult = false;
};
