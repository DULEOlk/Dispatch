#include "Story/Narrative/StoryGameplayBridgeComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/InferenceDefinition.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Writing/DailyWritingSubsystem.h"

UStoryGameplayBridgeComponent::UStoryGameplayBridgeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}
bool UStoryGameplayBridgeComponent::StartCampaign(UStoryCampaignDefinition* Campaign, FText& OutError)
{
	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (!GI || !Campaign || !Campaign->ContentCatalog || bActive)
	{
		OutError = LastError = FText::FromString(TEXT("Campaign bridge needs a game instance, a catalog, and an inactive session."));
		return false;
	}
	Runtime = GI->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Clues = GI->GetSubsystem<UClueSubsystem>();
	Commissions = GI->GetSubsystem<UCommissionSubsystem>();
	Writing = GI->GetSubsystem<UDailyWritingSubsystem>();
	Dialogue = GI->GetSubsystem<UDialogueSubsystem>();
	if (!Runtime || !Clues || !Commissions || !Writing || !Dialogue || Runtime->GetActiveCampaign())
	{
		OutError = LastError = FText::FromString(TEXT("Another narrative session is active, or required subsystems are unavailable."));
		return false;
	}
	ActiveCampaign = Campaign;
	PreviousCatalog = Clues->GetContentCatalog();
	Clues->SetContentCatalog(Campaign->ContentCatalog);
	for (TActorIterator<ADayFlowManager> It(GetWorld()); It; ++It) { DayFlow = *It; break; }
	bActive = true;
	LastError = FText(); OutError = FText();
	ClueHandle = Clues->OnClueCollectedNative.AddUObject(this, &UStoryGameplayBridgeComponent::HandleClue);
	CommissionHandle = Commissions->OnStateCommittedNative.AddUObject(this, &UStoryGameplayBridgeComponent::HandleCommission);
	WritingHandle = Writing->OnSubmittedNative.AddUObject(this, &ThisClass::HandleWriting);
	InferenceHandle = Clues->OnInferenceUnlockedNative.AddUObject(this, &ThisClass::HandleInference);
	DialogueHandle = Dialogue->OnStoryEventNative.AddUObject(this, &ThisClass::HandleDialogue);
	// Existing discoveries are snapshots, not new occurrences; never replay their rewards.
	TArray<FStoryFactRecord> InitialFacts;
	for (const FCollectedClueRecord& Record : Clues->GetCollectedClueRecords())
	{
		UClueDefinition* Definition = Cast<UClueDefinition>(Campaign->ContentCatalog->FindContentByID(Record.ClueID));
		if (!Definition) continue;
		FStoryFactRecord Fact;
		Fact.Key.Type = EStoryFactType::ClueCollected; Fact.Key.SourceAsset = Definition;
		Fact.Value = FStoryFactValue::MakeBool(true);
		Fact.DayNumber = Record.AcquiredDay > 0 ? Record.AcquiredDay : ResolveDay();
		InitialFacts.Add(Fact);
	}
	TArray<FCommissionInstance> Instances = Commissions->GetCommissionInstances();
	Instances.Sort([](const FCommissionInstance& A, const FCommissionInstance& B)
	{
		return A.StateChangeSerial < B.StateChangeSerial;
	});
	for (const FCommissionInstance& Instance : Instances) BuildCommissionFacts(Instance, InitialFacts);
	for (const FUnlockedInferenceRecord& Record : Clues->GetUnlockedInferenceRecords())
	{
		UInferenceDefinition* Definition = Cast<UInferenceDefinition>(Campaign->ContentCatalog->FindContentByID(Record.InferenceID));
		if (Definition && Record.ProducedFact.Key.SourceAsset.Get() == Definition && IsFormalFact(Record.ProducedFact))
			InitialFacts.Add(Record.ProducedFact);
	}
	for (const FSubmittedDailyRecord& Record : Writing->GetSubmittedRecords())
	{
		UDayDefinition* SourceDay = Record.SourceDay.LoadSynchronous();
		if (SourceDay && Campaign->ContentCatalog->ContainsContent(SourceDay))
		{
			BuildWritingFacts(SourceDay, Record, InitialFacts);
		}
	}
	for (const FNarrativeTriggerEvent& Event : Dialogue->GetNarrativeEventHistory())
	{
		if ((Event.Fact.Key.Type == EStoryFactType::DialogueChoice || Event.Fact.Key.Type == EStoryFactType::DialogueResult)
			&& Cast<UDialogueDefinition>(Event.Fact.Key.SourceAsset.LoadSynchronous()) && IsFormalFact(Event.Fact))
			InitialFacts.Add(Event.Fact);
	}
	// A snapshot contains the latest value per key, not every occurrence of that value.
	TArray<FStoryFactRecord> LatestFacts;
	for (const FStoryFactRecord& Fact : InitialFacts)
	{
		const int32 Existing = LatestFacts.IndexOfByPredicate([&Fact](const FStoryFactRecord& Other)
		{
			return Other.Key == Fact.Key;
		});
		if (Existing == INDEX_NONE) LatestFacts.Add(Fact);
		else LatestFacts[Existing] = Fact;
	}
	InitialFacts = MoveTemp(LatestFacts);
	if (!Runtime->StartCampaignWithFacts(Campaign, InitialFacts, OutError))
	{
		LastError = OutError;
		StopCampaign();
		return false;
	}
	SetComponentTickEnabled(true);
	CheckClueWait();
	if (!LastError.IsEmpty())
	{
		OutError = LastError;
		StopCampaign();
		return false;
	}
	return true;
}

void UStoryGameplayBridgeComponent::StopCampaign()
{
	SetComponentTickEnabled(false);
	if (Clues && ClueHandle.IsValid()) Clues->OnClueCollectedNative.Remove(ClueHandle);
	ClueHandle.Reset();
	if (Commissions && CommissionHandle.IsValid()) Commissions->OnStateCommittedNative.Remove(CommissionHandle);
	CommissionHandle.Reset();
	if (Writing) Writing->OnSubmittedNative.Remove(WritingHandle);
	if (Clues) Clues->OnInferenceUnlockedNative.Remove(InferenceHandle);
	if (Dialogue) Dialogue->OnStoryEventNative.Remove(DialogueHandle);
	WritingHandle.Reset(); InferenceHandle.Reset(); DialogueHandle.Reset();
	if (bActive && Clues && ActiveCampaign && Clues->GetContentCatalog() == ActiveCampaign->ContentCatalog)
		Clues->SetContentCatalog(PreviousCatalog);
	if (bActive && Runtime && Runtime->GetActiveCampaign() == ActiveCampaign) Runtime->StopCampaign();
	bActive = false;
	PendingEvents.Reset();
	ActiveCampaign = nullptr; PreviousCatalog = nullptr; DayFlow.Reset();
}

int32 UStoryGameplayBridgeComponent::ResolveDay() const
{
	if (DayFlow.IsValid() && DayFlow->CurrentDay > 0) return DayFlow->CurrentDay;
	if (Runtime && Runtime->GetActiveEpisode()) return Runtime->GetActiveEpisode()->DayNumber;
	return ActiveCampaign && ActiveCampaign->StartingEpisode ? ActiveCampaign->StartingEpisode->DayNumber : 0;
}

void UStoryGameplayBridgeComponent::HandleClue(FName ClueID)
{
	if (!bActive || !ActiveCampaign) return;
	UClueDefinition* Definition = Cast<UClueDefinition>(ActiveCampaign->ContentCatalog->FindContentByID(ClueID));
	if (!Definition) return; // A legacy/test-only clue is not a formal campaign event.
	FStoryFactRecord Fact;
	Fact.Key.Type = EStoryFactType::ClueCollected; Fact.Key.SourceAsset = Definition;
	Fact.Value = FStoryFactValue::MakeBool(true);
	Fact.DayNumber = ResolveDay();
	FGuid CollectionID;
	for (const FCollectedClueRecord& Record : Clues->GetCollectedClueRecords())
	{
		if (Record.ClueID != ClueID) continue;
		CollectionID = Record.CollectionID;
		if (Record.AcquiredDay > 0) Fact.DayNumber = Record.AcquiredDay;
		break;
	}
	if (!CollectionID.IsValid()) return;
	QueueFact(Fact, CollectionID);
}

void UStoryGameplayBridgeComponent::QueueFact(const FStoryFactRecord& Fact, FGuid InstanceID)
{
	FNarrativeTriggerEvent Event;
	Event.EventID = FGuid::NewGuid(); Event.InstanceID = InstanceID; Event.Fact = Fact;
	PendingEvents.Add(Event);
}

void UStoryGameplayBridgeComponent::BuildCommissionFacts(const FCommissionInstance& Instance,
	TArray<FStoryFactRecord>& OutFacts) const
{
	if (!bActive || !ActiveCampaign || !Instance.Definition || !Instance.InstanceID.IsValid()
		|| !ActiveCampaign->ContentCatalog->ContainsContent(Instance.Definition.Get())) return;
	FName State;
	switch (Instance.State)
	{
	case ECommissionInstanceState::Active: State = TEXT("Active"); break;
	case ECommissionInstanceState::ReadyToResolve: State = TEXT("ReadyToResolve"); break;
	case ECommissionInstanceState::Resolved: State = TEXT("Resolved"); break;
	default: return;
	}
	FStoryFactRecord Fact;
	Fact.Key.Type = EStoryFactType::CommissionState;
	Fact.Key.SourceAsset = Instance.Definition;
	Fact.Value = FStoryFactValue::MakeName(State);
	Fact.DayNumber = ResolveDay();
	OutFacts.Add(Fact);
	// The dispatch evaluator locks a hidden outcome at departure. Publish only applied outcomes.
	if (Instance.State == ECommissionInstanceState::Resolved && Instance.bOutcomeEffectsApplied
		&& !Instance.ResolvedOutcomeID.IsNone())
	{
		Fact.Key.Type = EStoryFactType::CommissionOutcome;
		Fact.Value = FStoryFactValue::MakeName(Instance.ResolvedOutcomeID);
		OutFacts.Add(Fact);
	}
}

void UStoryGameplayBridgeComponent::HandleCommission(const FCommissionInstance& Instance)
{
	TArray<FStoryFactRecord> Facts;
	BuildCommissionFacts(Instance, Facts);
	for (const FStoryFactRecord& Fact : Facts) QueueFact(Fact, Instance.InstanceID);
}

bool UStoryGameplayBridgeComponent::IsFormalFact(const FStoryFactRecord& Fact) const
{
	if (!bActive || !ActiveCampaign || !ActiveCampaign->ContentCatalog || !Fact.IsValid()
		|| IsRuntimeOwnedStoryFactType(Fact.Key.Type)) return false;
	const UStoryContentCatalog* Catalog = ActiveCampaign->ContentCatalog;
	return Catalog->ContainsContent(Fact.Key.SourceAsset.ToSoftObjectPath())
		&& (Fact.Key.SubjectAsset.IsNull() || Catalog->ContainsContent(Fact.Key.SubjectAsset.ToSoftObjectPath()));
}

void UStoryGameplayBridgeComponent::BuildWritingFacts(UDayDefinition* Day, const FSubmittedDailyRecord& Record,
	TArray<FStoryFactRecord>& OutFacts) const
{
	if (!bActive || !ActiveCampaign || !Day || Record.SourceDay.Get() != Day || Day->DayNumber != Record.Day
		|| !ActiveCampaign->ContentCatalog->ContainsContent(Day)) return;
	TArray<FName> Sections;
	Record.SelectedOptionIDs.GetKeys(Sections);
	Sections.Sort(FNameLexicalLess());
	for (const FName Section : Sections)
	{
		FStoryFactRecord Fact;
		Fact.Key.Type = EStoryFactType::WritingOption;
		Fact.Key.SourceAsset = Day;
		Fact.Key.SubID = Section;
		Fact.Value = FStoryFactValue::MakeName(Record.SelectedOptionIDs.FindChecked(Section));
		Fact.DayNumber = Record.Day;
		OutFacts.Add(Fact);
	}
	FName Grade;
	switch (Record.CredibilityGrade)
	{
	case EWritingCredibilityGrade::Unformed: Grade = TEXT("Unformed"); break;
	case EWritingCredibilityGrade::Doubtful: Grade = TEXT("Doubtful"); break;
	case EWritingCredibilityGrade::Plausible: Grade = TEXT("Plausible"); break;
	case EWritingCredibilityGrade::Strong: Grade = TEXT("Strong"); break;
	default: return;
	}
	FStoryFactRecord Fact;
	Fact.Key.Type = EStoryFactType::WritingCredibility;
	Fact.Key.SourceAsset = Day;
	Fact.Value = FStoryFactValue::MakeName(Grade);
	Fact.DayNumber = Record.Day;
	OutFacts.Add(Fact);

	const auto AddStanceFact = [&](const FName Stance, const int32 Contribution)
	{
		FStoryFactRecord StanceFact;
		StanceFact.Key.Type = EStoryFactType::WritingStance;
		StanceFact.Key.SourceAsset = Day;
		StanceFact.Key.SubID = Stance;
		StanceFact.Value = FStoryFactValue::MakeInteger(Contribution);
		StanceFact.DayNumber = Record.Day;
		OutFacts.Add(StanceFact);
	};
	AddStanceFact(TEXT("Truthful"), Record.Contributions.Truthful);
	AddStanceFact(TEXT("Cautious"), Record.Contributions.Cautious);
	AddStanceFact(TEXT("Concealing"), Record.Contributions.Concealing);
	AddStanceFact(TEXT("Official"), Record.Contributions.Official);
}

void UStoryGameplayBridgeComponent::HandleWriting(UDayDefinition* Day, const FSubmittedDailyRecord& Record)
{
	TArray<FStoryFactRecord> Facts;
	BuildWritingFacts(Day, Record, Facts);
	const FGuid SubmissionID = FGuid::NewGuid();
	for (const FStoryFactRecord& Fact : Facts) QueueFact(Fact, SubmissionID);
}

void UStoryGameplayBridgeComponent::HandleInference(UInferenceDefinition* Definition, const FUnlockedInferenceRecord& Record)
{
	if (!Definition || !ActiveCampaign || !ActiveCampaign->ContentCatalog->ContainsContent(Definition)
		|| Record.ProducedFact.Key.SourceAsset.Get() != Definition || !IsFormalFact(Record.ProducedFact)) return;
	QueueFact(Record.ProducedFact, FGuid::NewGuid());
}

void UStoryGameplayBridgeComponent::HandleDialogue(const FNarrativeTriggerEvent& Event)
{
	if (!Event.EventID.IsValid() || !Event.InstanceID.IsValid()
		|| (Event.Fact.Key.Type != EStoryFactType::DialogueChoice && Event.Fact.Key.Type != EStoryFactType::DialogueResult)
		|| !Cast<UDialogueDefinition>(Event.Fact.Key.SourceAsset.LoadSynchronous()) || !IsFormalFact(Event.Fact)) return;
	// The dialogue producer owns both identities. Preserve them for deduplication and once-per-session rules.
	PendingEvents.Add(Event);
}

bool UStoryGameplayBridgeComponent::FlushGameplayEvents()
{
	if (!bActive || !Runtime || Runtime->GetActiveCampaign() != ActiveCampaign || bFlushing) return false;
	if (Runtime->GetRunState() == ENarrativeNodeRunState::Failed) return false;
	TGuardValue<bool> Guard(bFlushing, true);
	while (!PendingEvents.IsEmpty())
	{
		const FNarrativeTriggerEvent Event = PendingEvents[0];
		if (!Runtime->SubmitStoryEvent(Event, LastError))
		{
			// Retain identity/order for an explicit retry; do not spam retries each frame.
			SetComponentTickEnabled(false);
			return false;
		}
		PendingEvents.RemoveAt(0);
	}
	LastError = FText();
	CheckClueWait();
	SetComponentTickEnabled(LastError.IsEmpty());
	return LastError.IsEmpty();
}

void UStoryGameplayBridgeComponent::CheckClueWait()
{
	// A finite cap also bounds consecutive already-satisfied waits in cyclic content.
	for (int32 Step = 0; Step < 128; ++Step)
	{
		if (!bActive || Runtime->GetActiveCampaign() != ActiveCampaign || !PendingEvents.IsEmpty()
			|| !Runtime->IsWaitingForAction()) return;
		const FNarrativeActionRequest Request = Runtime->GetActiveActionRequest();
		if (Request.Action.Type != ENarrativeActionType::WaitForClue) return;
		UClueDefinition* Definition = Cast<UClueDefinition>(Request.Action.ContentAsset.LoadSynchronous());
		if (!Definition || !Clues->HasClue(Definition->ClueID)) return;
		FNarrativeActionResult Result;
		Result.RequestID = Request.RequestID; Result.bSucceeded = true;
		if (!Runtime->CompleteAction(Result, LastError)) return;
	}
	LastError = FText::FromString(TEXT("Too many consecutive satisfied clue waits; check for a narrative cycle."));
}

void UStoryGameplayBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	FlushGameplayEvents();
}
void UStoryGameplayBridgeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopCampaign();
	Super::EndPlay(Reason);
}
