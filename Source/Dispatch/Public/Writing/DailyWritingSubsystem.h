#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Writing/DailyWritingTypes.h"
#include "DailyWritingSubsystem.generated.h"

class UClueSubsystem;
class UCommissionSubsystem;
class UDayDefinition;
class UStoryWorldStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDailyWritingSubmitted, const FSubmittedDailyRecord&, Record);
DECLARE_MULTICAST_DELEGATE_TwoParams(
	FDailyWritingCommittedNative, UDayDefinition*, const FSubmittedDailyRecord&);

UCLASS(BlueprintType)
class DISPATCH_API UDailyWritingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Emitted once after a successful commit, before presentation callbacks. */
	FDailyWritingCommittedNative OnSubmittedNative;

	UPROPERTY(BlueprintAssignable, Category = "Writing")
	FOnDailyWritingSubmitted OnDailyWritingSubmitted;

	UFUNCTION(BlueprintPure, Category = "Writing|Validation")
	static bool ValidateTemplate(const FDailyWritingTemplate& Template, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "Writing")
	bool BeginDay(UDayDefinition* DayDefinition);

	UFUNCTION(BlueprintPure, Category = "Writing")
	int32 GetCurrentDay() const;

	UFUNCTION(BlueprintPure, Category = "Writing")
	UDayDefinition* GetActiveDayDefinition() const { return ActiveDayDefinition; }

	UFUNCTION(BlueprintPure, Category = "Writing")
	TArray<FDailyWritingOption> GetAvailableOptions(FName SectionID) const;

	UFUNCTION(BlueprintCallable, Category = "Writing")
	bool SelectOption(FName SectionID, FName OptionID);

	UFUNCTION(BlueprintPure, Category = "Writing")
	FName GetSelectedOptionID(FName SectionID) const;

	UFUNCTION(BlueprintPure, Category = "Writing")
	bool CanSubmitCurrentDay() const;

	/** DayFlow uses this gate to keep a draft editable while preventing an early commit. */
	void SetSubmissionEnabled(bool bEnabled) { bSubmissionEnabled = bEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Writing")
	bool SubmitCurrentDay(FSubmittedDailyRecord& OutRecord);

	UFUNCTION(BlueprintPure, Category = "Writing")
	bool HasSubmittedDay(int32 Day) const;

	UFUNCTION(BlueprintPure, Category = "Writing")
	bool FindSubmittedRecord(int32 Day, FSubmittedDailyRecord& OutRecord) const;

	UFUNCTION(BlueprintPure, Category = "Writing")
	TArray<FSubmittedDailyRecord> GetSubmittedRecords() const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetDependenciesForTesting(UClueSubsystem* InClues, UCommissionSubsystem* InCommissions,
		UStoryWorldStateSubsystem* InWorldState);
#endif

private:
	const FDailyWritingSection* FindSection(FName SectionID) const;
	const FDailyWritingOption* FindOption(const FDailyWritingSection& Section, FName OptionID) const;
	bool IsOptionVisible(const FDailyWritingOption& Option) const;
	UClueSubsystem* ResolveClues() const;
	UCommissionSubsystem* ResolveCommissions() const;
	UStoryWorldStateSubsystem* ResolveWorldState() const;

	UPROPERTY(Transient) TObjectPtr<UDayDefinition> ActiveDayDefinition = nullptr;
	UPROPERTY(Transient) TMap<FName, FName> SelectedOptionIDs;
	UPROPERTY(Transient) TMap<int32, FSubmittedDailyRecord> SubmittedRecords;
	bool bSubmissionEnabled = true;

	UPROPERTY(Transient) TObjectPtr<UClueSubsystem> CluesForTesting = nullptr;
	UPROPERTY(Transient) TObjectPtr<UCommissionSubsystem> CommissionsForTesting = nullptr;
	UPROPERTY(Transient) TObjectPtr<UStoryWorldStateSubsystem> WorldStateForTesting = nullptr;
};
