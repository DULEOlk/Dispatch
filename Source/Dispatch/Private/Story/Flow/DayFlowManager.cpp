#include "Story/Flow/DayFlowManager.h"

#include "Engine/GameInstance.h"
#include "Writing/DailyWritingSubsystem.h"

ADayFlowManager::ADayFlowManager() { PrimaryActorTick.bCanEverTick = false; }
bool ADayFlowManager::LoadDay(const int32 Day)
{
	for (const TSoftObjectPtr<UDayDefinition>& Asset : DayDefinitions)
		if (UDayDefinition* Definition = Asset.LoadSynchronous()) if (Definition->DayNumber == Day) { CurrentDefinition = Definition; return true; }
	return false;
}
bool ADayFlowManager::StartDayFlow(const int32 FirstDay)
{
	if (Phase != EStoryDayPhase::NotStarted || !LoadDay(FirstDay)) return false;
	if (!ActivateDailyWriting()) { CurrentDefinition = nullptr; return false; }
	CurrentDay = FirstDay; CompletedWork.Empty(); Phase = EStoryDayPhase::PlayingDay; OnDayStarted.Broadcast(CurrentDay); return true;
}
void ADayFlowManager::RegisterCompletedWork(const FName WorkID) { if (Phase == EStoryDayPhase::PlayingDay && !WorkID.IsNone()) CompletedWork.Add(WorkID); }
bool ADayFlowManager::CanEndCurrentDay() const
{
	if (Phase != EStoryDayPhase::PlayingDay || !CurrentDefinition
		|| CompletedWork.Num() < CurrentDefinition->RequiredWorkCount)
	{
		return false;
	}
	if (CurrentDefinition->DailyWriting.Sections.IsEmpty())
	{
		return CurrentDefinition->bAllowLegacyDayWithoutWriting;
	}
	const UDailyWritingSubsystem* Writing = ResolveWritingSubsystem();
	return Writing && Writing->HasSubmittedDay(CurrentDay);
}
bool ADayFlowManager::TryEndCurrentDay() { if (!CanEndCurrentDay()) return false; Phase = EStoryDayPhase::Transitioning; OnDayEnding.Broadcast(CurrentDay); return true; }
bool ADayFlowManager::CompleteDayTransition()
{
	if (Phase != EStoryDayPhase::Transitioning) return false;
	if (CurrentDay >= MaxDays) { Phase = EStoryDayPhase::EndingGame; OnSevenDaysFinished.Broadcast(); return true; }
	UDayDefinition* PreviousDefinition = CurrentDefinition;
	if (!LoadDay(CurrentDay + 1) || !ActivateDailyWriting())
	{
		CurrentDefinition = PreviousDefinition;
		return false;
	}
	CurrentDay++; CompletedWork.Empty(); Phase = EStoryDayPhase::PlayingDay; OnDayStarted.Broadcast(CurrentDay); return true;
}
UDayDefinition* ADayFlowManager::GetCurrentDefinition() const { return CurrentDefinition; }

bool ADayFlowManager::ActivateDailyWriting() const
{
	if (!CurrentDefinition || CurrentDefinition->DailyWriting.Sections.IsEmpty())
	{
		return CurrentDefinition && CurrentDefinition->bAllowLegacyDayWithoutWriting;
	}
	UDailyWritingSubsystem* Writing = ResolveWritingSubsystem();
	return Writing && Writing->BeginDay(CurrentDefinition);
}

UDailyWritingSubsystem* ADayFlowManager::ResolveWritingSubsystem() const
{
	if (WritingForTesting) return WritingForTesting;
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UDailyWritingSubsystem>() : nullptr;
}
