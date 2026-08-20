#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/GuideCommentSystemComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "UObject/UnrealType.h"

namespace Dispatch::Tests
{
static FGameplayTag GetTestTrigger()
{
	return FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.ItemCollected"), false);
}

static FStoryEvaluationContext MakeContext(
	const FName SourceID,
	const int32 Day,
	UStoryWorldStateSubsystem* State = nullptr)
{
	FStoryEvaluationContext Context;
	Context.CurrentDay = Day;
	Context.WorldState = State;
	Context.Signal.Trigger = GetTestTrigger();
	Context.Signal.SourceID = SourceID;
	return Context;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideCommentSystemSchemaTest,
	"Dispatch.GuideCommentSystem.Schema",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentSystemSchemaTest::RunTest(const FString& Parameters)
{
	for (const FName Name : {
		TEXT("Trigger"),
		TEXT("SourceID"),
		TEXT("CommentText"),
		TEXT("Conditions"),
		TEXT("Playback")})
	{
		TestNotNull(*FString::Printf(TEXT("%s exists"), *Name.ToString()),
			FindFProperty<FProperty>(FGuideCommentRow::StaticStruct(), Name));
	}
	for (const FName ConditionName : {
		TEXT("RequiredWorldTags"), TEXT("BlockedWorldTags"), TEXT("MinDay"), TEXT("MaxDay")})
	{
		TestNotNull(*FString::Printf(TEXT("Condition %s exists"), *ConditionName.ToString()),
			FindFProperty<FProperty>(FGuideCommentConditions::StaticStruct(), ConditionName));
	}
	for (const FName PlaybackName : {
		TEXT("Duration"), TEXT("Priority"), TEXT("PlayPolicy"), TEXT("BusyPolicy")})
	{
		TestNotNull(*FString::Printf(TEXT("Playback %s exists"), *PlaybackName.ToString()),
			FindFProperty<FProperty>(FGuideCommentPlayback::StaticStruct(), PlaybackName));
	}
	for (const FName RemovedName : {
		TEXT("TypeSpeedOverride"), TEXT("TypeSoundOverride"), TEXT("SoundEveryCharsOverride"),
		TEXT("EventID"), TEXT("NeedStage"), TEXT("NextStage"), TEXT("bOnlyOnce")})
	{
		TestNull(*FString::Printf(TEXT("Obsolete row field %s is removed"), *RemovedName.ToString()),
			FindFProperty<FProperty>(FGuideCommentRow::StaticStruct(), RemovedName));
	}

	const UClass* ComponentClass = UGuideCommentSystemComponent::StaticClass();
	for (const FName PresentationName : {
		TEXT("DefaultTypeSpeed"), TEXT("DefaultTypeSound"), TEXT("DefaultTypeSoundVolume")})
	{
		TestNotNull(*FString::Printf(TEXT("Global presentation %s exists"), *PresentationName.ToString()),
			ComponentClass->FindPropertyByName(PresentationName));
	}
	TestNull(TEXT("Per-character sound interval is removed"),
		ComponentClass->FindPropertyByName(TEXT("DefaultSoundEveryChars")));
	for (const FName Name : {
		TEXT("Initialize"),
		TEXT("HandleStorySignal"),
		TEXT("ResetForDay"),
		TEXT("ClearAllComments"),
		TEXT("GetPendingCommentCount"),
		TEXT("GetActiveCommentID")})
	{
		TestNotNull(*FString::Printf(TEXT("%s exists"), *Name.ToString()),
			ComponentClass->FindFunctionByName(Name));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideCommentSystemSelectionTest,
	"Dispatch.GuideCommentSystem.Selection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentSystemSelectionTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Trigger = Dispatch::Tests::GetTestTrigger();
	const FGameplayTag RequiredTag =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.MailRead"), false);
	const FGameplayTag BlockedTag =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.NPCInteracted"), false);

	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FGuideCommentRow::StaticStruct();

	FGuideCommentRow Low;
	Low.Trigger = Trigger;
	Low.SourceID = TEXT("House");
	Low.Playback.Priority = 1;
	Low.Playback.PlayPolicy = EGuideCommentPlayPolicy::Repeatable;
	Table->AddRow(TEXT("LowPriority"), Low);

	FGuideCommentRow High = Low;
	High.Playback.Priority = 10;
	Table->AddRow(TEXT("HighPriority"), High);

	FGuideCommentRow Conditional = Low;
	Conditional.Playback.Priority = 20;
	Conditional.Conditions.RequiredWorldTags.AddTag(RequiredTag);
	Conditional.Conditions.BlockedWorldTags.AddTag(BlockedTag);
	Table->AddRow(TEXT("Conditional"), Conditional);
	TestTrue(TEXT("Required tag exists in the gameplay tag dictionary"), RequiredTag.IsValid());
	TestEqual(TEXT("Conditional row stores one required tag"),
		Conditional.Conditions.RequiredWorldTags.Num(), 1);

	FGuideCommentRow DayOnly = Low;
	DayOnly.SourceID = TEXT("DayOnly");
	DayOnly.Conditions.MinDay = 3;
	DayOnly.Conditions.MaxDay = 4;
	Table->AddRow(TEXT("DayOnly"), DayOnly);

	UGuideCommentSystemComponent* Component = NewObject<UGuideCommentSystemComponent>();
	Component->GuideCommentTable = Table;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	TestFalse(TEXT("Fresh world state does not contain the conditional tag"), State->HasTag(RequiredTag));

	FName SelectedRow;
	const FGuideCommentRow* Selected = Component->FindBestMatchingComment(
		Dispatch::Tests::MakeContext(TEXT("House"), 3, State), SelectedRow);
	TestNotNull(TEXT("An ordinary source matches"), Selected);
	TestEqual(TEXT("Highest matching priority wins"), SelectedRow, FName(TEXT("HighPriority")));

	State->AddTag(RequiredTag);
	Selected = Component->FindBestMatchingComment(
		Dispatch::Tests::MakeContext(TEXT("House"), 3, State), SelectedRow);
	TestEqual(TEXT("Required state unlocks conditional line"),
		SelectedRow, FName(TEXT("Conditional")));

	State->AddTag(BlockedTag);
	Selected = Component->FindBestMatchingComment(
		Dispatch::Tests::MakeContext(TEXT("House"), 3, State), SelectedRow);
	TestEqual(TEXT("Blocked state rejects conditional line"),
		SelectedRow, FName(TEXT("HighPriority")));

	Selected = Component->FindBestMatchingComment(
		Dispatch::Tests::MakeContext(TEXT("Other"), 3, State), SelectedRow);
	TestNull(TEXT("Source mismatch rejects all rows"), Selected);
	Selected = Component->FindBestMatchingComment(
		Dispatch::Tests::MakeContext(TEXT("DayOnly"), 2, State), SelectedRow);
	TestNull(TEXT("Day range rejects early day"), Selected);
	Selected = Component->FindBestMatchingComment(
		Dispatch::Tests::MakeContext(TEXT("DayOnly"), 3, State), SelectedRow);
	TestNotNull(TEXT("Day range accepts included day"), Selected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGuideCommentSystemPlaybackPolicyTest,
	"Dispatch.GuideCommentSystem.PlaybackPolicies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGuideCommentSystemPlaybackPolicyTest::RunTest(const FString& Parameters)
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FGuideCommentRow::StaticStruct();
	const FGameplayTag Trigger = Dispatch::Tests::GetTestTrigger();

	auto AddRow = [Table, Trigger](
		const FName RowName,
		const FName Source,
		const EGuideCommentPlayPolicy PlayPolicy,
		const EGuideCommentBusyPolicy BusyPolicy)
	{
		FGuideCommentRow Row;
		Row.Trigger = Trigger;
		Row.SourceID = Source;
		Row.CommentText = FText::FromName(RowName);
		Row.Playback.Duration = 10.0f;
		Row.Playback.PlayPolicy = PlayPolicy;
		Row.Playback.BusyPolicy = BusyPolicy;
		Table->AddRow(RowName, Row);
	};

	AddRow(TEXT("OnceRow"), TEXT("Once"), EGuideCommentPlayPolicy::OnceEver, EGuideCommentBusyPolicy::Queue);
	AddRow(TEXT("DailyRow"), TEXT("Daily"), EGuideCommentPlayPolicy::OncePerDay, EGuideCommentBusyPolicy::Queue);
	AddRow(TEXT("QueueA"), TEXT("A"), EGuideCommentPlayPolicy::Repeatable, EGuideCommentBusyPolicy::Queue);
	AddRow(TEXT("QueueB"), TEXT("B"), EGuideCommentPlayPolicy::Repeatable, EGuideCommentBusyPolicy::Queue);
	AddRow(TEXT("InterruptRow"), TEXT("Interrupt"), EGuideCommentPlayPolicy::Repeatable, EGuideCommentBusyPolicy::Interrupt);
	AddRow(TEXT("IgnoreRow"), TEXT("Ignore"), EGuideCommentPlayPolicy::Repeatable, EGuideCommentBusyPolicy::IgnoreWhileBusy);

	UGuideCommentSystemComponent* Component = NewObject<UGuideCommentSystemComponent>();
	Component->GuideCommentTable = Table;
	Component->ResetForDay(1);

	auto Send = [Component, Trigger](const FName Source)
	{
		FStorySignal Signal;
		Signal.Trigger = Trigger;
		Signal.SourceID = Source;
		return Component->HandleStorySignal(Signal, nullptr);
	};

	TestTrue(TEXT("Once-ever line starts"), Send(TEXT("Once")));
	Component->HideCurrentComment();
	TestFalse(TEXT("Once-ever line cannot start twice"), Send(TEXT("Once")));

	TestTrue(TEXT("Daily line starts"), Send(TEXT("Daily")));
	Component->HideCurrentComment();
	TestFalse(TEXT("Daily line cannot repeat in same day"), Send(TEXT("Daily")));
	Component->ResetForDay(2);
	TestTrue(TEXT("Daily line resets on another day"), Send(TEXT("Daily")));
	Component->ClearAllComments();

	TestTrue(TEXT("First ordinary line starts"), Send(TEXT("A")));
	TestTrue(TEXT("Second ordinary line queues"), Send(TEXT("B")));
	TestEqual(TEXT("Second line waits"), Component->GetPendingCommentCount(), 1);
	TestTrue(TEXT("Interrupt line starts immediately"), Send(TEXT("Interrupt")));
	TestEqual(TEXT("Interrupt becomes active"), Component->GetActiveCommentID(), FName(TEXT("InterruptRow")));
	TestEqual(TEXT("Interrupt clears stale queued lines"), Component->GetPendingCommentCount(), 0);
	TestFalse(TEXT("Ignore policy rejects line while busy"), Send(TEXT("Ignore")));
	TestEqual(TEXT("Ignore policy does not grow queue"), Component->GetPendingCommentCount(), 0);
	return true;
}

#endif
