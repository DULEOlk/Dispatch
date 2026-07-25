#pragma once

#include "CoreMinimal.h"
#include "Quest/ReadableContentTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ClueSubsystem.generated.h"

class UDataTable;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FClueCollectedSignature, FName, ClueID);
DECLARE_MULTICAST_DELEGATE_OneParam(FClueCollectedNativeSignature, FName);

UCLASS(BlueprintType)
class DISPATCH_API UClueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Clue")
	FClueCollectedSignature OnClueCollected;

	FClueCollectedNativeSignature OnClueCollectedNative;

	UFUNCTION(BlueprintCallable, Category = "Clue")
	bool CollectClue(FName ClueID);

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool HasClue(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool HasClueDefinition(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool FindClueDefinition(FName ClueID, FClueDefinitionRow& OutDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	TArray<FName> GetCollectedClueIDs() const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetClueTableForTesting(UDataTable* InClueTable);
#endif

private:
	const UDataTable* ResolveClueTable() const;

	UPROPERTY(Transient)
	TSet<FName> CollectedClueIDs;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ClueTableForTesting;

	bool bUseClueTableForTesting = false;
};

