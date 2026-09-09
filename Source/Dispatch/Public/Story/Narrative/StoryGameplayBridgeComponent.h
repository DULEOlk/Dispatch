#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Story/Narrative/NarrativeTypes.h"
#include "StoryGameplayBridgeComponent.generated.h"

class UStoryCampaignDefinition;
class UNarrativeRuntimeSubsystem;
class UClueSubsystem;
class ADayFlowManager;
class UStoryContentCatalog;
class UCommissionSubsystem;
class UDailyWritingSubsystem;
class UDialogueSubsystem;
class UDayDefinition;
class UInferenceDefinition;
struct FCommissionInstance;
struct FSubmittedDailyRecord;
struct FUnlockedInferenceRecord;

UCLASS(ClassGroup=(Story), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UStoryGameplayBridgeComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UStoryGameplayBridgeComponent();
	UFUNCTION(BlueprintCallable, Category="Story|Campaign")
	bool StartCampaign(UStoryCampaignDefinition* Campaign, FText& OutError);
	UFUNCTION(BlueprintCallable, Category="Story|Campaign") void StopCampaign();
	UFUNCTION(BlueprintCallable, Category="Story|Campaign") bool FlushGameplayEvents();
	UFUNCTION(BlueprintPure, Category="Story|Campaign") bool IsCampaignActive() const { return bActive; }
	UFUNCTION(BlueprintPure, Category="Story|Campaign") FText GetLastError() const { return LastError; }
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	void HandleClue(FName ClueID);
	void HandleCommission(const FCommissionInstance& Instance);
	void BuildCommissionFacts(const FCommissionInstance& Instance, TArray<FStoryFactRecord>& OutFacts) const;
	void HandleWriting(UDayDefinition* Day, const FSubmittedDailyRecord& Record);
	void BuildWritingFacts(UDayDefinition* Day, const FSubmittedDailyRecord& Record, TArray<FStoryFactRecord>& OutFacts) const;
	void HandleInference(UInferenceDefinition* Definition, const FUnlockedInferenceRecord& Record);
	void HandleDialogue(const FNarrativeTriggerEvent& Event);
	bool IsFormalFact(const FStoryFactRecord& Fact) const;
	void QueueFact(const FStoryFactRecord& Fact, FGuid InstanceID);
	void CheckClueWait();
	int32 ResolveDay() const;
	UPROPERTY(Transient) TObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
	UPROPERTY(Transient) TObjectPtr<UClueSubsystem> Clues;
	UPROPERTY(Transient) TObjectPtr<UCommissionSubsystem> Commissions;
	UPROPERTY(Transient) TObjectPtr<UDailyWritingSubsystem> Writing;
	UPROPERTY(Transient) TObjectPtr<UDialogueSubsystem> Dialogue;
	UPROPERTY(Transient) TObjectPtr<UStoryCampaignDefinition> ActiveCampaign;
	UPROPERTY(Transient) TObjectPtr<UStoryContentCatalog> PreviousCatalog;
	UPROPERTY(Transient) TArray<FNarrativeTriggerEvent> PendingEvents;
	TWeakObjectPtr<ADayFlowManager> DayFlow;
	FDelegateHandle ClueHandle;
	FDelegateHandle CommissionHandle;
	FDelegateHandle WritingHandle;
	FDelegateHandle InferenceHandle;
	FDelegateHandle DialogueHandle;
	FText LastError;
	bool bActive = false;
	bool bFlushing = false;
};
