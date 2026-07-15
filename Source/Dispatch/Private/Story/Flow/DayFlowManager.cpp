#include "Story/Flow/DayFlowManager.h"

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
	CurrentDay = FirstDay; CompletedWork.Empty(); Phase = EStoryDayPhase::PlayingDay; OnDayStarted.Broadcast(CurrentDay); return true;
}
void ADayFlowManager::RegisterCompletedWork(const FName WorkID) { if (Phase == EStoryDayPhase::PlayingDay && !WorkID.IsNone()) CompletedWork.Add(WorkID); }
bool ADayFlowManager::CanEndCurrentDay() const { return Phase == EStoryDayPhase::PlayingDay && CurrentDefinition && CompletedWork.Num() >= CurrentDefinition->RequiredWorkCount; }
bool ADayFlowManager::TryEndCurrentDay() { if (!CanEndCurrentDay()) return false; Phase = EStoryDayPhase::Transitioning; OnDayEnding.Broadcast(CurrentDay); return true; }
bool ADayFlowManager::CompleteDayTransition()
{
	if (Phase != EStoryDayPhase::Transitioning) return false;
	if (CurrentDay >= MaxDays) { Phase = EStoryDayPhase::EndingGame; OnSevenDaysFinished.Broadcast(); return true; }
	return LoadDay(CurrentDay + 1) ? (CurrentDay++, CompletedWork.Empty(), Phase = EStoryDayPhase::PlayingDay, OnDayStarted.Broadcast(CurrentDay), true) : false;
}
UDayDefinition* ADayFlowManager::GetCurrentDefinition() const { return CurrentDefinition; }
