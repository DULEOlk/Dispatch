#include "Component/GuideCommentSystemComponent.h"

#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"
#include "TimerManager.h"
#include "Widget/PlayerHUDWidget.h"

UGuideCommentSystemComponent::UGuideCommentSystemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UGuideCommentSystemComponent::Initialize(UPlayerHUDWidget* InHUD)
{
	BoundHUD = InHUD;
}

bool UGuideCommentSystemComponent::HandleStorySignal(
	const FStorySignal& Signal,
	AStoryDirector* Director)
{
	if (!Signal.Trigger.IsValid() && Signal.SourceID.IsNone())
	{
		return false;
	}

	FStoryEvaluationContext Context;
	Context.Signal = Signal;
	Context.CurrentDay = Director ? Director->GetCurrentStoryDay() : ActiveDay;
	Context.WorldState = Director ? Director->GetStoryWorldState() : nullptr;
	if (Context.CurrentDay > 0 && Context.CurrentDay != ActiveDay)
	{
		ResetForDay(Context.CurrentDay);
	}

	FName RowName;
	const FGuideCommentRow* Row = FindBestMatchingComment(Context, RowName);
	return Row && EnqueueOrPresent(RowName, *Row);
}

const FGuideCommentRow* UGuideCommentSystemComponent::FindBestMatchingComment(
	const FStoryEvaluationContext& Context,
	FName& OutRowName) const
{
	OutRowName = NAME_None;
	if (!GuideCommentTable || GuideCommentTable->GetRowStruct() != FGuideCommentRow::StaticStruct())
	{
		return nullptr;
	}

	const FGuideCommentRow* BestRow = nullptr;
	for (const FName RowName : GuideCommentTable->GetRowNames())
	{
		const FGuideCommentRow* Row =
			GuideCommentTable->FindRow<FGuideCommentRow>(RowName, TEXT("Find guide comment"));
		if (!Row || !MatchesRow(*Row, RowName, Context))
		{
			continue;
		}
		if (!BestRow
			|| Row->Playback.Priority > BestRow->Playback.Priority
			|| (Row->Playback.Priority == BestRow->Playback.Priority && RowName.LexicalLess(OutRowName)))
		{
			BestRow = Row;
			OutRowName = RowName;
		}
	}
	return BestRow;
}

void UGuideCommentSystemComponent::ResetForDay(const int32 Day)
{
	ActiveDay = FMath::Max(0, Day);
	DailyShownCommentIDs.Reset();
	ClearAllComments();
}

void UGuideCommentSystemComponent::ClearAllComments()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HideCommentTimerHandle);
	}
	HideCommentTimerHandle.Invalidate();
	PendingComments.Reset();
	ActiveCommentID = NAME_None;
	if (UPlayerHUDWidget* HUD = BoundHUD.Get())
	{
		HUD->DismissGuideComment();
	}
	OnGuideCommentHidden.Broadcast();
}

void UGuideCommentSystemComponent::HideCurrentComment()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HideCommentTimerHandle);
	}
	HideCommentTimerHandle.Invalidate();
	ActiveCommentID = NAME_None;
	if (UPlayerHUDWidget* HUD = BoundHUD.Get())
	{
		HUD->DismissGuideComment();
	}
	OnGuideCommentHidden.Broadcast();

	if (!PendingComments.IsEmpty())
	{
		const FQueuedGuideComment Next = PendingComments[0];
		PendingComments.RemoveAt(0);
		Present(Next.RowName, Next.Row);
	}
}

void UGuideCommentSystemComponent::InitGuideCommentSystem()
{
	CurrentGuideStage = TEXT("None");
	HandleGuideEvent(TEXT("Start"));
}

void UGuideCommentSystemComponent::HandleGuideEvent(const FName EventID)
{
	if (EventID.IsNone())
	{
		return;
	}
	FStorySignal Signal;
	Signal.Trigger =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.Comment"), false);
	Signal.SourceID = EventID;
	HandleStorySignal(Signal, nullptr);
}

void UGuideCommentSystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HideCommentTimerHandle);
	}
	HideCommentTimerHandle.Invalidate();
	PendingComments.Reset();
	ActiveCommentID = NAME_None;
	BoundHUD.Reset();
	Super::EndPlay(EndPlayReason);
}

bool UGuideCommentSystemComponent::MatchesRow(
	const FGuideCommentRow& Row,
	const FName RowName,
	const FStoryEvaluationContext& Context) const
{
	if (!Row.Trigger.IsValid() || Row.Trigger != Context.Signal.Trigger)
	{
		return false;
	}
	if (!Row.SourceID.IsNone() && Row.SourceID != Context.Signal.SourceID)
	{
		return false;
	}

	if (Row.Conditions.MinDay > 0 && Context.CurrentDay < Row.Conditions.MinDay)
	{
		return false;
	}
	if (Row.Conditions.MaxDay > 0 && Context.CurrentDay > Row.Conditions.MaxDay)
	{
		return false;
	}
	for (const FGameplayTag Tag : Row.Conditions.RequiredWorldTags)
	{
		if (!Context.WorldState || !Context.WorldState->HasTag(Tag))
		{
			return false;
		}
	}
	for (const FGameplayTag Tag : Row.Conditions.BlockedWorldTags)
	{
		if (Context.WorldState && Context.WorldState->HasTag(Tag))
		{
			return false;
		}
	}

	switch (GetEffectivePlayPolicy(Row))
	{
	case EGuideCommentPlayPolicy::OnceEver:
		return !ShownCommentIDs.Contains(RowName);
	case EGuideCommentPlayPolicy::OncePerDay:
		return !DailyShownCommentIDs.Contains(RowName);
	case EGuideCommentPlayPolicy::Repeatable:
	default:
		return true;
	}
}

EGuideCommentPlayPolicy UGuideCommentSystemComponent::GetEffectivePlayPolicy(
	const FGuideCommentRow& Row) const
{
	return Row.Playback.PlayPolicy;
}

bool UGuideCommentSystemComponent::EnqueueOrPresent(
	const FName RowName,
	const FGuideCommentRow& Row)
{
	if (ActiveCommentID.IsNone())
	{
		Present(RowName, Row);
		return true;
	}

	switch (Row.Playback.BusyPolicy)
	{
	case EGuideCommentBusyPolicy::Interrupt:
		PendingComments.Reset();
		ActiveCommentID = NAME_None;
		if (UPlayerHUDWidget* HUD = BoundHUD.Get())
		{
			HUD->DismissGuideComment();
		}
		OnGuideCommentHidden.Broadcast();
		Present(RowName, Row);
		return true;
	case EGuideCommentBusyPolicy::IgnoreWhileBusy:
		return false;
	case EGuideCommentBusyPolicy::Queue:
	default:
		PendingComments.Add({RowName, Row});
		return true;
	}
}

void UGuideCommentSystemComponent::Present(
	const FName RowName,
	const FGuideCommentRow& Row)
{
	ActiveCommentID = RowName;
	MarkPresented(RowName, Row);
	if (UPlayerHUDWidget* HUD = BoundHUD.Get())
	{
		HUD->PresentGuideComment(
			Row.CommentText,
			DefaultTypeSpeed,
			DefaultTypeSound.Get(),
			DefaultSoundEveryChars,
			DefaultTypeSoundVolume);
	}
	OnGuideCommentShown.Broadcast(Row.CommentText, Row.Playback.Duration);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			HideCommentTimerHandle,
			this,
			&UGuideCommentSystemComponent::HideCurrentComment,
			FMath::Max(0.01f, Row.Playback.Duration),
			false);
	}
}

void UGuideCommentSystemComponent::MarkPresented(
	const FName RowName,
	const FGuideCommentRow& Row)
{
	switch (GetEffectivePlayPolicy(Row))
	{
	case EGuideCommentPlayPolicy::OnceEver:
		ShownCommentIDs.Add(RowName);
		break;
	case EGuideCommentPlayPolicy::OncePerDay:
		DailyShownCommentIDs.Add(RowName);
		break;
	case EGuideCommentPlayPolicy::Repeatable:
	default:
		break;
	}
}
