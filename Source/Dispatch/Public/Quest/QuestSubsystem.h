#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Quest/QuestTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestSubsystem.generated.h"

class UClueSubsystem;

UCLASS(BlueprintType)
class DISPATCH_API UQuestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool PublishQuest(const FQuestDefinition& Quest);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool PublishQuestByID(FName QuestID);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool AcceptActiveQuest();

	UFUNCTION(BlueprintPure, Category = "Quest|Writing")
	bool CanWriteActiveQuest() const;

	UFUNCTION(BlueprintCallable, Category = "Quest|Writing")
	bool SelectWritingOption(FName SectionID, int32 OptionIndex);

	UFUNCTION(BlueprintCallable, Category = "Quest|Clue")
	bool CollectClue(FName ClueID);

	UFUNCTION(BlueprintPure, Category = "Quest|Clue")
	bool HasClue(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Quest|Writing")
	TArray<FQuestWritingOption> GetAvailableWritingOptions(FName SectionID) const;

	UFUNCTION(BlueprintCallable, Category = "Quest|Writing")
	bool SealActiveReport();

	UFUNCTION(BlueprintPure, Category = "Quest")
	EQuestRuntimeState GetActiveQuestState() const { return ActiveQuestState; }

	UFUNCTION(BlueprintPure, Category = "Quest|Writing")
	int32 GetSelectedOption(FName SectionID) const;

	UFUNCTION(BlueprintPure, Category = "Quest|Writing")
	bool BuildWrittenLetter(FWrittenLetter& OutWrittenLetter) const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem);
	void SetWritingDefinitionTableForTesting(UDataTable* InTable);
#endif

private:
	const FQuestWritingSection* FindWritingSection(FName SectionID) const;
	bool IsOptionUnlocked(const FQuestWritingOption& Option) const;
	bool IsQuestDefinitionValid(const FQuestDefinition& Quest) const;
	UClueSubsystem* ResolveClueSubsystem() const;

	UPROPERTY(Transient)
	FQuestDefinition ActiveQuest;

	UPROPERTY(Transient)
	EQuestRuntimeState ActiveQuestState = EQuestRuntimeState::None;

	UPROPERTY(Transient)
	TMap<FName, int32> SelectedWritingOptions;

	UPROPERTY(Transient)
	TObjectPtr<UClueSubsystem> ClueSubsystemForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> WritingDefinitionTableForTesting;
};

