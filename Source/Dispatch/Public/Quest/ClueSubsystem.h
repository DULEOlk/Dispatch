#pragma once

#include "CoreMinimal.h"
#include "Quest/ReadableContentTypes.h"
#include "Story/Narrative/NarrativeTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ClueSubsystem.generated.h"

class UDataTable;
class UCommissionDefinition;
class UClueDefinition;
class UInferenceDefinition;
class UStoryContentCatalog;

USTRUCT(BlueprintType)
struct DISPATCH_API FCollectedClueRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue") FGuid CollectionID;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue") FName ClueID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue") int32 AcquiredDay = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue") FName SourceID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue") FName CommissionID = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FUnlockedLeadRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue|Lead") FName LeadID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue|Lead") int32 UnlockedDay = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue|Lead") FName CommissionID = NAME_None;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FUnlockedInferenceRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue|Inference") FName InferenceID = NAME_None;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue|Inference") int32 UnlockedDay = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clue|Inference") FStoryFactRecord ProducedFact;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FClueCollectedSignature, FName, ClueID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLeadUnlockedSignature, FName, LeadID);
DECLARE_MULTICAST_DELEGATE_OneParam(FClueCollectedNativeSignature, FName);
DECLARE_MULTICAST_DELEGATE_TwoParams(
	FInferenceUnlockedNative, UInferenceDefinition*, const FUnlockedInferenceRecord&);

UCLASS(BlueprintType)
class DISPATCH_API UClueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Clue")
	FClueCollectedSignature OnClueCollected;

	UPROPERTY(BlueprintAssignable, Category = "Clue|Lead")
	FLeadUnlockedSignature OnLeadUnlocked;

	FClueCollectedNativeSignature OnClueCollectedNative;
	/** Emitted only when a new formal inference record has been committed. */
	FInferenceUnlockedNative OnInferenceUnlockedNative;

	UFUNCTION(BlueprintCallable, Category = "Clue")
	bool CollectClue(FName ClueID);

	UFUNCTION(BlueprintCallable, Category = "Clue")
	void SetContentCatalog(UStoryContentCatalog* InContentCatalog);
	UStoryContentCatalog* GetContentCatalog() const { return ContentCatalog; }

	UFUNCTION(BlueprintCallable, Category = "Clue")
	bool CollectClueWithContext(FName ClueID, int32 AcquiredDay, FName SourceID, FName CommissionID);

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool HasClue(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool HasClueDefinition(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool FindClueDefinition(FName ClueID, FClueDefinitionRow& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	UClueDefinition* FindClueDefinitionAsset(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	TArray<FName> GetCollectedClueIDs() const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	TArray<FCollectedClueRecord> GetCollectedClueRecords() const;

	UFUNCTION(BlueprintPure, Category = "Clue|Inference")
	UInferenceDefinition* FindInferenceForPair(FName FirstClueID, FName SecondClueID) const;

	UFUNCTION(BlueprintCallable, Category = "Clue|Inference")
	bool TryUnlockInferenceFromPair(FName FirstClueID, FName SecondClueID, int32 UnlockedDay,
		UInferenceDefinition*& OutInference);

	UFUNCTION(BlueprintPure, Category = "Clue|Inference")
	bool HasInference(FName InferenceID) const;

	UFUNCTION(BlueprintPure, Category = "Clue|Inference")
	TArray<FName> GetUnlockedInferenceIDs() const;

	UFUNCTION(BlueprintPure, Category = "Clue|Inference")
	TArray<FUnlockedInferenceRecord> GetUnlockedInferenceRecords() const;

	UFUNCTION(BlueprintCallable, Category = "Clue|Lead")
	bool UnlockLead(FName LeadID, int32 UnlockedDay, FName CommissionID);

	UFUNCTION(BlueprintPure, Category = "Clue|Lead")
	bool HasLead(FName LeadID) const;

	UFUNCTION(BlueprintPure, Category = "Clue|Lead")
	bool HasLeadForCommission(FName CommissionID, FName LeadID) const;

	UFUNCTION(BlueprintPure, Category = "Clue|Lead")
	TArray<FName> GetUnlockedLeadIDs() const;

	UFUNCTION(BlueprintPure, Category = "Clue|Lead")
	TArray<FName> GetUnlockedLeadIDsForCommission(FName CommissionID) const;

	UFUNCTION(BlueprintPure, Category = "Clue|Lead")
	TArray<FUnlockedLeadRecord> GetUnlockedLeadRecords() const;

	UFUNCTION(BlueprintCallable, Category = "Clue|Lead")
	bool TryUnlockLeadFromPair(const UCommissionDefinition* Commission, FName FirstClueID,
		FName SecondClueID, int32 UnlockedDay, FName& OutLeadID);

#if WITH_DEV_AUTOMATION_TESTS
	void SetClueTableForTesting(UDataTable* InClueTable);
#endif

private:
	static FName MakeLeadKey(FName CommissionID, FName LeadID);
	const UDataTable* ResolveClueTable() const;

	UPROPERTY(Transient)
	TMap<FName, FCollectedClueRecord> CollectedClues;

	UPROPERTY(Transient)
	TMap<FName, FUnlockedLeadRecord> UnlockedLeads;

	UPROPERTY(Transient)
	TObjectPtr<UStoryContentCatalog> ContentCatalog;

	UPROPERTY(Transient)
	TMap<FName, FUnlockedInferenceRecord> UnlockedInferences;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ClueTableForTesting;

	bool bUseClueTableForTesting = false;
};

