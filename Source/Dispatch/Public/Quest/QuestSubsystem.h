#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Quest/QuestTypes.h"
#include "QuestSubsystem.generated.h"

UCLASS(BlueprintType)
class DISPATCH_API UQuestSubsystem : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool PublishQuest(const FQuestDefinition& Quest);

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

private:
	const FQuestWritingSection* FindWritingSection(FName SectionID) const;
	bool IsOptionUnlocked(const FQuestWritingOption& Option) const;
	bool IsQuestDefinitionValid(const FQuestDefinition& Quest) const;

	UPROPERTY(Transient)
	FQuestDefinition ActiveQuest;

	UPROPERTY(Transient)
	EQuestRuntimeState ActiveQuestState = EQuestRuntimeState::None;

	UPROPERTY(Transient)
	TMap<FName, int32> SelectedWritingOptions;

	UPROPERTY(Transient)
	TSet<FName> CollectedClueIDs;
};
