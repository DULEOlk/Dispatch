#include "Story/Flow/DayFlowManager.h"

#include "Commission/CommissionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Writing/DailyWritingSubsystem.h"

ADayFlowManager::ADayFlowManager() { PrimaryActorTick.bCanEverTick = false; }
bool ADayFlowManager::LoadDay(const int32 Day)
{
	const TArray<TSoftObjectPtr<UDayDefinition>>& AvailableDays = ActiveCampaign
		? ActiveCampaign->ContentCatalog->Days
		: DayDefinitions;
	for (const TSoftObjectPtr<UDayDefinition>& Asset : AvailableDays)
		if (UDayDefinition* Definition = Asset.LoadSynchronous()) if (Definition->DayNumber == Day) { CurrentDefinition = Definition; return true; }
	return false;
}
bool ADayFlowManager::ConfigureCampaign(UStoryCampaignDefinition* Campaign)
{
	if (Phase != EStoryDayPhase::NotStarted || !Campaign || !Campaign->ContentCatalog || Campaign->MaxDays < 1)
	{
		return false;
	}
	ActiveCampaign = Campaign;
	return true;
}
bool ADayFlowManager::ClearCampaignConfiguration(const UStoryCampaignDefinition* Campaign)
{
	if (Phase != EStoryDayPhase::NotStarted || !Campaign || ActiveCampaign != Campaign)
	{
		return false;
	}
	ActiveCampaign = nullptr;
	return true;
}
bool ADayFlowManager::StartDayFlow(const int32 FirstDay)
{
	if (Phase != EStoryDayPhase::NotStarted || !LoadDay(FirstDay)) return false;
	if (!ActivateDailyWriting()) { CurrentDefinition = nullptr; return false; }
	CurrentDay = FirstDay; CompletedWork.Empty(); Phase = EStoryDayPhase::PlayingDay; OnDayStarted.Broadcast(CurrentDay); return true;
}
void ADayFlowManager::RegisterCompletedWork(const FName WorkID) { if (Phase == EStoryDayPhase::PlayingDay && !WorkID.IsNone()) CompletedWork.Add(WorkID); }
bool ADayFlowManager::RequestEndCurrentDay()
{
	if (!CanEndCurrentDay())
	{
		return false;
	}
	UDailyWritingSubsystem* Writing = ResolveWritingSubsystem();
	const bool bAlreadySubmitted = Writing && Writing->HasSubmittedDay(CurrentDay);
	const bool bLegacyWithoutWriting = CurrentDefinition->DailyWriting.Sections.IsEmpty()
		&& CurrentDefinition->bAllowLegacyDayWithoutWriting;
	if (Writing && !bAlreadySubmitted)
	{
		Writing->SetSubmissionEnabled(true);
	}
	Phase = bAlreadySubmitted || bLegacyWithoutWriting
		? EStoryDayPhase::AwaitingSleep
		: EStoryDayPhase::ResolvingDay;
	OnDayEnding.Broadcast(CurrentDay);
	return true;
}
bool ADayFlowManager::CancelEndDayRequest()
{
	if (Phase != EStoryDayPhase::ResolvingDay)
	{
		return false;
	}
	const UDailyWritingSubsystem* Writing = ResolveWritingSubsystem();
	if (Writing && Writing->HasSubmittedDay(CurrentDay))
	{
		return false;
	}
	if (UDailyWritingSubsystem* MutableWriting = ResolveWritingSubsystem())
	{
		MutableWriting->SetSubmissionEnabled(false);
	}
	Phase = EStoryDayPhase::PlayingDay;
	return true;
}
bool ADayFlowManager::TrySleepAndAdvanceDay()
{
	if (Phase != EStoryDayPhase::AwaitingSleep || !CurrentDefinition)
	{
		return false;
	}
	const UDailyWritingSubsystem* Writing = ResolveWritingSubsystem();
	const bool bWritingSubmitted = CurrentDefinition->DailyWriting.Sections.IsEmpty()
		? CurrentDefinition->bAllowLegacyDayWithoutWriting
		: Writing && Writing->HasSubmittedDay(CurrentDay);
	if (!bWritingSubmitted)
	{
		return false;
	}
	Phase = EStoryDayPhase::Transitioning;
	if (CompleteDayTransition())
	{
		return true;
	}
	Phase = EStoryDayPhase::AwaitingSleep;
	return false;
}
bool ADayFlowManager::CanEndCurrentDay() const
{
	return GetEndDayBlockers().IsEmpty();
}
TArray<FDayEndBlocker> ADayFlowManager::GetEndDayBlockers() const
{
	TArray<FDayEndBlocker> Result;
	if (Phase != EStoryDayPhase::PlayingDay)
	{
		FDayEndBlocker& Blocker = Result.AddDefaulted_GetRef();
		Blocker.Type = EDayEndBlockerType::InvalidPhase;
		Blocker.Message = NSLOCTEXT("DispatchDayFlow", "EndDayInvalidPhase",
			"The current day is not accepting an end-day request.");
		return Result;
	}
	if (!CurrentDefinition)
	{
		FDayEndBlocker& Blocker = Result.AddDefaulted_GetRef();
		Blocker.Type = EDayEndBlockerType::MissingDayDefinition;
		Blocker.Message = NSLOCTEXT("DispatchDayFlow", "EndDayMissingDefinition",
			"The current day definition is unavailable.");
		return Result;
	}
	const int32 RemainingWork = FMath::Max(
		0, CurrentDefinition->RequiredWorkCount - CompletedWork.Num());
	if (RemainingWork > 0)
	{
		FDayEndBlocker& Blocker = Result.AddDefaulted_GetRef();
		Blocker.Type = EDayEndBlockerType::RequiredWorkIncomplete;
		Blocker.RemainingCount = RemainingWork;
		Blocker.Message = FText::Format(
			NSLOCTEXT("DispatchDayFlow", "EndDayRequiredWorkIncomplete",
				"Complete {0} more required story task(s)."),
			FText::AsNumber(RemainingWork));
	}
	return Result;
}
bool ADayFlowManager::TryEndCurrentDay() { return RequestEndCurrentDay(); }
bool ADayFlowManager::CompleteDayTransition()
{
	if (Phase != EStoryDayPhase::Transitioning) return false;
	if (CurrentDay >= GetEffectiveMaxDays()) { Phase = EStoryDayPhase::EndingGame; OnSevenDaysFinished.Broadcast(); return true; }
	UDayDefinition* PreviousDefinition = CurrentDefinition;
	if (!LoadDay(CurrentDay + 1) || !ActivateDailyWriting())
	{
		CurrentDefinition = PreviousDefinition;
		return false;
	}
	CurrentDay++;
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCommissionSubsystem* Commissions = GameInstance->GetSubsystem<UCommissionSubsystem>())
		{
			Commissions->ProcessDueCommissionsForDay(CurrentDay);
		}
	}
	CompletedWork.Empty();
	Phase = EStoryDayPhase::PlayingDay;
	OnDayStarted.Broadcast(CurrentDay);
	return true;
}
UDayDefinition* ADayFlowManager::GetCurrentDefinition() const { return CurrentDefinition; }
int32 ADayFlowManager::GetEffectiveMaxDays() const { return ActiveCampaign ? ActiveCampaign->MaxDays : MaxDays; }

bool ADayFlowManager::ActivateDailyWriting()
{
	if (!CurrentDefinition || CurrentDefinition->DailyWriting.Sections.IsEmpty())
	{
		return CurrentDefinition && CurrentDefinition->bAllowLegacyDayWithoutWriting;
	}
	UDailyWritingSubsystem* Writing = ResolveWritingSubsystem();
	if (!Writing || !Writing->BeginDay(CurrentDefinition))
	{
		return false;
	}
	Writing->SetSubmissionEnabled(false);
	BindWritingSubmission(Writing);
	return true;
}

void ADayFlowManager::BindWritingSubmission(UDailyWritingSubsystem* Writing)
{
	if (BoundWritingSubsystem == Writing && WritingSubmittedHandle.IsValid())
	{
		return;
	}
	UnbindWritingSubmission();
	BoundWritingSubsystem = Writing;
	WritingSubmittedHandle = Writing->OnSubmittedNative.AddUObject(
		this, &ADayFlowManager::HandleWritingSubmitted);
}

void ADayFlowManager::UnbindWritingSubmission()
{
	if (BoundWritingSubsystem.IsValid() && WritingSubmittedHandle.IsValid())
	{
		BoundWritingSubsystem->OnSubmittedNative.Remove(WritingSubmittedHandle);
	}
	BoundWritingSubsystem.Reset();
	WritingSubmittedHandle.Reset();
}

void ADayFlowManager::HandleWritingSubmitted(
	UDayDefinition* SubmittedDay, const FSubmittedDailyRecord& Record)
{
	if (Phase == EStoryDayPhase::ResolvingDay
		&& SubmittedDay == CurrentDefinition
		&& Record.Day == CurrentDay)
	{
		Phase = EStoryDayPhase::AwaitingSleep;
	}
}

void ADayFlowManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindWritingSubmission();
	Super::EndPlay(EndPlayReason);
}

UDailyWritingSubsystem* ADayFlowManager::ResolveWritingSubsystem() const
{
	if (WritingForTesting) return WritingForTesting;
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UDailyWritingSubsystem>() : nullptr;
}
