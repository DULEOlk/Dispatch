#include "Commission/CommissionSubsystem.h"

#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionRuleEvaluator.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NPC/NPCSceneTypes.h"
#include "NPC/NPCSceneSubsystem.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Quest/LetterDefinition.h"
#include "Quest/QuestContentSubsystem.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/State/StoryStateTypes.h"
#include "Story/StoryDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogCommissionSubsystem, Log, All);

namespace
{
void AddTagsPresentInWorldState(
	const FGameplayTagContainer& ReferencedTags,
	const UStoryWorldStateSubsystem* WorldState,
	FGameplayTagContainer& OutTags)
{
	if (!WorldState)
	{
		return;
	}
	TArray<FGameplayTag> Tags;
	ReferencedTags.GetGameplayTagArray(Tags);
	for (const FGameplayTag Tag : Tags)
	{
		if (WorldState->HasTag(Tag))
		{
			OutTags.AddTag(Tag);
		}
	}
}

void GatherClueReferences(const FCommissionRuleSetRow& RuleSet, TSet<FName>& OutClueIDs)
{
	for (const FCommissionBranchRule& Branch : RuleSet.Branches)
	{
		OutClueIDs.Append(Branch.Conditions.RequiredClueIDs);
		OutClueIDs.Append(Branch.Outcome.GrantedClueIDs);
		const TArray<const TArray<FCommissionPreparationRef>*> PreparationArrays = {
			&Branch.Conditions.RequiredPreparations,
			&Branch.Conditions.AnyPreparations,
			&Branch.Conditions.ForbiddenPreparations
		};
		for (const TArray<FCommissionPreparationRef>* Preparations : PreparationArrays)
		{
			for (const FCommissionPreparationRef& Preparation : *Preparations)
			{
				if (Preparation.Type == ECommissionPreparationType::Clue
					|| Preparation.Type == ECommissionPreparationType::Evidence)
				{
					OutClueIDs.Add(Preparation.ContentID);
				}
			}
		}
	}
}
}

void UCommissionSubsystem::Deinitialize()
{
	if (UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem())
	{
		Dialogue->OnDialogueEndedForNPCNative.Remove(OutcomeDialogueEndedHandle);
	}
	OutcomeDialogueEndedHandle.Reset();
	PendingOutcomePresentations.Reset();
	Super::Deinitialize();
}

bool UCommissionSubsystem::SetPendingDispatchCommission(const FName CommissionID)
{
	FResolvedCommissionDefinition Definition;
	if (!ResolveCommissionDefinition(CommissionID, Definition))
	{
		return false;
	}
	PendingDispatchCommissionID = CommissionID;
	PendingDispatchCommissionDefinition = Definition.Definition;
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::SetPendingDispatchCommissionDefinition(UCommissionDefinition* Commission)
{
	FResolvedCommissionDefinition Resolved;
	if (!ResolveCommissionDefinitionAsset(Commission, Resolved))
	{
		return false;
	}

	PendingDispatchCommissionDefinition = Commission;
	PendingDispatchCommissionID = Commission->CommissionID;
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::ResolveCommissionDefinition(
	const FName CommissionID,
	FResolvedCommissionDefinition& OutDefinition) const
{
	OutDefinition = FResolvedCommissionDefinition();
	if (CommissionID.IsNone())
	{
		return SetError(CommissionID, NAME_None, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), TEXT("CommissionID is empty."));
	}

	const UCommissionDefinition* DirectDefinition = nullptr;
	if (PendingDispatchCommissionDefinition
		&& PendingDispatchCommissionDefinition->CommissionID == CommissionID)
	{
		DirectDefinition = PendingDispatchCommissionDefinition;
	}
	else if (CurrentDraft.Definition && CurrentDraft.Definition->CommissionID == CommissionID)
	{
		DirectDefinition = CurrentDraft.Definition;
	}
	else
	{
		for (const TPair<FGuid, FCommissionInstance>& Pair : CommissionInstances)
		{
			if (Pair.Value.Definition && Pair.Value.Definition->CommissionID == CommissionID)
			{
				DirectDefinition = Pair.Value.Definition;
				break;
			}
		}
	}
	if (DirectDefinition)
	{
		return ResolveCommissionDefinitionAsset(DirectDefinition, OutDefinition);
	}

	UQuestContentSubsystem* QuestContent = ResolveQuestContentSubsystem();
	if (!QuestContent)
	{
		return SetError(CommissionID, NAME_None, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), TEXT("Quest content subsystem is unavailable."));
	}

	FName RuleSetID = NAME_None;
	if (!QuestContent->ResolveQuestDispatchRuleID(CommissionID, RuleSetID))
	{
		return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), TEXT("Quest row or DispatchRuleID could not be resolved."));
	}

	const UDataTable* RuleTable = ResolveRuleTable();
	if (!RuleTable || RuleTable->GetRowStruct() != FCommissionRuleSetRow::StaticStruct())
	{
		return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), TEXT("Commission rules table is missing or has the wrong row type."));
	}

	const FCommissionRuleSetRow* RuleSet = RuleTable->FindRow<FCommissionRuleSetRow>(
		RuleSetID, TEXT("Resolve commission definition"), false);
	if (!RuleSet)
	{
		return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), TEXT("DispatchRuleID does not resolve to a commission rule row."));
	}

	FString ValidationError;
	if (!FCommissionRuleEvaluator::ValidateRuleSet(CommissionID, RuleSetID, *RuleSet, ValidationError))
	{
		return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), ValidationError);
	}
	if (!ValidateExternalReferences(CommissionID, RuleSetID, *RuleSet, false))
	{
		return false;
	}

	FResolvedQuestContent ResolvedQuest;
	if (!QuestContent->ResolveQuestContent(CommissionID, ResolvedQuest))
	{
		return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinition"), TEXT("Quest presentation content could not be resolved."));
	}

	OutDefinition.CommissionID = CommissionID;
	OutDefinition.RuleSetID = RuleSetID;
	OutDefinition.QuestContent = MoveTemp(ResolvedQuest);
	OutDefinition.RuleSet = *RuleSet;
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::ResolveCommissionDefinitionAsset(
	const UCommissionDefinition* Commission,
	FResolvedCommissionDefinition& OutDefinition) const
{
	OutDefinition = FResolvedCommissionDefinition();
	if (!IsValid(Commission))
	{
		return SetError(NAME_None, NAME_None, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinitionAsset"), TEXT("Commission definition asset is null."));
	}

	FString ValidationError;
	if (!Commission->ValidateDefinition(ValidationError))
	{
		return SetError(Commission->CommissionID, Commission->CommissionID, NAME_None, FGuid(), NAME_None,
			TEXT("ResolveDefinitionAsset"), ValidationError);
	}

	const FCommissionRuleSetRow RuleSet = Commission->BuildRuleSet();
	if (!ValidateExternalReferences(Commission->CommissionID, Commission->CommissionID, RuleSet, true))
	{
		return false;
	}

	FResolvedQuestContent Content;
	Content.QuestID = Commission->CommissionID;
	Content.Title = Commission->Display.QuestTitle;
	Content.QuestSummary = Commission->Display.QuestSummary;
	Content.Description = Commission->Display.QuestDescription;
	Content.QuestMeta = Commission->Display.QuestMeta;
	Content.QuestLocation = Commission->Display.QuestLocation;
	Content.QuestListIcon = Commission->Display.QuestListIcon;
	Content.QuestDetailImage = Commission->Display.QuestDetailImage;
	Content.QuestMapImage = Commission->Display.QuestMapImage;

	OutDefinition.CommissionID = Commission->CommissionID;
	OutDefinition.RuleSetID = Commission->CommissionID;
	OutDefinition.Definition = const_cast<UCommissionDefinition*>(Commission);
	OutDefinition.QuestContent = MoveTemp(Content);
	OutDefinition.RuleSet = RuleSet;
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::ResolveCurrentDraftDefinition(
	FResolvedCommissionDefinition& OutDefinition) const
{
	return CurrentDraft.Definition
		? ResolveCommissionDefinitionAsset(CurrentDraft.Definition, OutDefinition)
		: ResolveCommissionDefinition(CurrentDraft.CommissionID, OutDefinition);
}

bool UCommissionSubsystem::ResolveInstanceDefinition(
	const FCommissionInstance& Instance,
	FResolvedCommissionDefinition& OutDefinition) const
{
	return Instance.Definition
		? ResolveCommissionDefinitionAsset(Instance.Definition, OutDefinition)
		: ResolveCommissionDefinition(Instance.CommissionID, OutDefinition);
}

bool UCommissionSubsystem::CanOpenPendingCommissionForNPC(ANPCCharacter* TargetNPC) const
{
	if (PendingDispatchCommissionID.IsNone() || !IsValid(TargetNPC)
		|| !TargetNPC->NPCCommissionComponent
		|| !TargetNPC->NPCCommissionComponent->CanAcceptCommission(PendingDispatchCommissionID))
	{
		return false;
	}
	FResolvedCommissionDefinition Definition;
	return PendingDispatchCommissionDefinition
		? ResolveCommissionDefinitionAsset(PendingDispatchCommissionDefinition, Definition)
		: ResolveCommissionDefinition(PendingDispatchCommissionID, Definition);
}

bool UCommissionSubsystem::BeginDraft(const FName CommissionID, ANPCCharacter* TargetNPC)
{
	if (!IsValid(TargetNPC) || !TargetNPC->NPCInfoComponent || !TargetNPC->NPCCommissionComponent)
	{
		return SetError(CommissionID, NAME_None, NAME_None, FGuid(), NAME_None,
			TEXT("BeginDraft"), TEXT("Target NPC or required NPC component is invalid."));
	}
	const FName NPCID = TargetNPC->NPCInfoComponent->NPCInfo.NPCID;
	if (NPCID.IsNone() || !TargetNPC->NPCCommissionComponent->CanAcceptCommission(CommissionID))
	{
		return SetError(CommissionID, NAME_None, NPCID, FGuid(), NAME_None,
			TEXT("BeginDraft"), TEXT("NPCID is empty or the NPC cannot accept a commission."));
	}

	FResolvedCommissionDefinition Definition;
	if (!ResolveCommissionDefinition(CommissionID, Definition))
	{
		return false;
	}

	CancelDraft();
	CurrentDraft.CommissionID = CommissionID;
	CurrentDraft.Definition = Definition.Definition;
	CurrentDraft.NPCID = NPCID;
	CurrentDraft.TargetNPC = TargetNPC;
	CurrentDraft.Preparations.SetNum(Definition.RuleSet.MaxPreparationSlots);
	bHasCurrentDraft = true;
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::BeginDraftFromDefinition(
	UCommissionDefinition* Commission,
	ANPCCharacter* TargetNPC)
{
	if (!IsValid(Commission))
	{
		return SetError(NAME_None, NAME_None, NAME_None, FGuid(), NAME_None,
			TEXT("BeginDraftFromDefinition"), TEXT("Commission definition asset is null."));
	}

	PendingDispatchCommissionDefinition = Commission;
	PendingDispatchCommissionID = Commission->CommissionID;
	return BeginDraft(Commission->CommissionID, TargetNPC);
}

bool UCommissionSubsystem::SetPreparationSlot(
	const int32 SlotIndex,
	const FCommissionPreparationRef& Preparation)
{
	if (!bHasCurrentDraft || !CurrentDraft.Preparations.IsValidIndex(SlotIndex) || !Preparation.IsValid())
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("SetPreparationSlot"), TEXT("Draft, slot index, or preparation reference is invalid."));
	}

	FResolvedCommissionDefinition Definition;
	if (!ResolveCurrentDraftDefinition(Definition))
	{
		return false;
	}
	if (!Definition.RuleSet.AllowedPreparationTypes.Contains(Preparation.Type))
	{
		return SetError(CurrentDraft.CommissionID, Definition.RuleSetID, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("SetPreparationSlot"), TEXT("Preparation type is not allowed by this commission."));
	}
	for (int32 ExistingIndex = 0; ExistingIndex < CurrentDraft.Preparations.Num(); ++ExistingIndex)
	{
		if (ExistingIndex != SlotIndex && CurrentDraft.Preparations[ExistingIndex] == Preparation)
		{
			return SetError(CurrentDraft.CommissionID, Definition.RuleSetID, CurrentDraft.NPCID, FGuid(), NAME_None,
				TEXT("SetPreparationSlot"), TEXT("The same preparation cannot occupy two slots."));
		}
	}

	FString AvailabilityError;
	if (!IsPreparationAvailable(Preparation, AvailabilityError))
	{
		return SetError(CurrentDraft.CommissionID, Definition.RuleSetID, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("SetPreparationSlot"), AvailabilityError);
	}

	CurrentDraft.Preparations[SlotIndex] = Preparation;
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::ClearPreparationSlot(const int32 SlotIndex)
{
	if (!bHasCurrentDraft || !CurrentDraft.Preparations.IsValidIndex(SlotIndex))
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("ClearPreparationSlot"), TEXT("Draft or slot index is invalid."));
	}
	CurrentDraft.Preparations[SlotIndex] = FCommissionPreparationRef();
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::EvaluateCurrentDraft(FCommissionEvaluation& OutEvaluation) const
{
	OutEvaluation = FCommissionEvaluation();
	if (!bHasCurrentDraft || !CurrentDraft.TargetNPC.IsValid())
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("EvaluateDraft"), TEXT("Current draft or target NPC is invalid."));
	}

	ANPCCharacter* NPC = CurrentDraft.TargetNPC.Get();
	if (!NPC->NPCCommissionComponent || !NPC->NPCCommissionComponent->CanAcceptCommission(CurrentDraft.CommissionID))
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("EvaluateDraft"), TEXT("NPC is no longer available for this commission."));
	}

	FResolvedCommissionDefinition Definition;
	if (!ResolveCurrentDraftDefinition(Definition))
	{
		return false;
	}
	for (const FCommissionPreparationRef& Preparation : CurrentDraft.Preparations)
	{
		if (!Preparation.IsValid())
		{
			continue;
		}
		FString Detail;
		if (!IsPreparationAvailable(Preparation, Detail))
		{
			return SetError(CurrentDraft.CommissionID, Definition.RuleSetID, CurrentDraft.NPCID, FGuid(), NAME_None,
				TEXT("EvaluateDraft"), Detail);
		}
	}

	FCommissionEvaluationContext Context;
	if (!BuildEvaluationContext(Context))
	{
		return false;
	}
	FString Error;
	if (!FCommissionRuleEvaluator::Evaluate(Definition.RuleSet, Context, OutEvaluation, Error))
	{
		return SetError(CurrentDraft.CommissionID, Definition.RuleSetID, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("EvaluateDraft"), Error);
	}
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::GetAvailablePreparations(
	TArray<FCommissionPreparationViewData>& OutPreparations) const
{
	OutPreparations.Reset();
	if (!bHasCurrentDraft)
	{
		return SetError(NAME_None, NAME_None, NAME_None, FGuid(), NAME_None,
			TEXT("ListPreparations"), TEXT("There is no active commission draft."));
	}

	FResolvedCommissionDefinition Definition;
	if (!ResolveCurrentDraftDefinition(Definition))
	{
		return false;
	}

	const TArray<ECommissionPreparationType>& AllowedTypes = Definition.RuleSet.AllowedPreparationTypes;
	if (AllowedTypes.Contains(ECommissionPreparationType::Item))
	{
		if (const APlayerCharacter* Player = ResolvePlayer())
		{
			TMap<FName, int32> ItemEntryIndices;
			for (const FDispatchItemInfo& Item : Player->GetInventoryItems())
			{
				if (Item.ItemID.IsNone() || Item.Count <= 0 || Item.LetterDefinition != nullptr)
				{
					continue;
				}
				if (const int32* ExistingIndex = ItemEntryIndices.Find(Item.ItemID))
				{
					OutPreparations[*ExistingIndex].AvailableCount += Item.Count;
					continue;
				}
				const int32 NewIndex = OutPreparations.AddDefaulted();
				ItemEntryIndices.Add(Item.ItemID, NewIndex);
				FCommissionPreparationViewData& ViewData = OutPreparations[NewIndex];
				ViewData.Preparation.Type = ECommissionPreparationType::Item;
				ViewData.Preparation.ContentID = Item.ItemID;
				ViewData.DisplayName = Item.ItemName.IsEmpty() ? FText::FromName(Item.ItemID) : Item.ItemName;
				ViewData.Description = Item.Description;
				ViewData.Icon = Item.Icon;
				ViewData.AvailableCount = Item.Count;
			}
		}
	}

	if (const UClueSubsystem* Clues = ResolveClueSubsystem())
	{
		for (const FName ClueID : Clues->GetCollectedClueIDs())
		{
			FClueDefinitionRow ClueDefinition;
			if (!Clues->FindClueDefinition(ClueID, ClueDefinition))
			{
				continue;
			}
			const ECommissionPreparationType Type = ClueDefinition.CategoryID == TEXT("Evidence")
				? ECommissionPreparationType::Evidence
				: ECommissionPreparationType::Clue;
			if (!AllowedTypes.Contains(Type))
			{
				continue;
			}
			FCommissionPreparationViewData& ViewData = OutPreparations.AddDefaulted_GetRef();
			ViewData.Preparation.Type = Type;
			ViewData.Preparation.ContentID = ClueID;
			ViewData.DisplayName = ClueDefinition.Title.IsEmpty() ? FText::FromName(ClueID) : ClueDefinition.Title;
			ViewData.Description = ClueDefinition.Description;
			ViewData.AvailableCount = 1;
		}
	}

	OutPreparations.Sort([](const FCommissionPreparationViewData& Left, const FCommissionPreparationViewData& Right)
	{
		if (Left.Preparation.Type != Right.Preparation.Type)
		{
			return static_cast<uint8>(Left.Preparation.Type) < static_cast<uint8>(Right.Preparation.Type);
		}
		return Left.Preparation.ContentID.LexicalLess(Right.Preparation.ContentID);
	});
	LastErrorText = FText::GetEmpty();
	return true;
}

bool UCommissionSubsystem::ConfirmDispatch(FCommissionInstance& OutInstance)
{
	OutInstance = FCommissionInstance();
	FCommissionEvaluation Evaluation;
	if (!EvaluateCurrentDraft(Evaluation))
	{
		return false;
	}

	ANPCCharacter* NPC = CurrentDraft.TargetNPC.Get();
	if (!IsValid(NPC))
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), Evaluation.OutcomeID,
			TEXT("ConfirmDispatch"), TEXT("Target NPC became invalid."));
	}

	TArray<FCommissionItemAmount> RemovedItems;
	for (const FCommissionPreparationRef& Preparation : CurrentDraft.Preparations)
	{
		if (Preparation.IsValid() && Preparation.Type == ECommissionPreparationType::Item)
		{
			FCommissionItemAmount& Removal = RemovedItems.AddDefaulted_GetRef();
			Removal.ItemID = Preparation.ContentID;
			Removal.Count = 1;
		}
	}

	APlayerCharacter* Player = ResolvePlayer();
	if (!RemovedItems.IsEmpty() && (!Player || !Player->CanApplyItemTransaction(RemovedItems, {})))
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), Evaluation.OutcomeID,
			TEXT("ConfirmDispatch"), TEXT("Prepared item removal could not be preflighted."));
	}

	FCommissionInstance Instance;
	Instance.InstanceID = FGuid::NewGuid();
	Instance.CommissionID = CurrentDraft.CommissionID;
	Instance.Definition = CurrentDraft.Definition;
	Instance.NPCID = CurrentDraft.NPCID;
	Instance.Preparations = CurrentDraft.Preparations;
	Instance.ResolvedOutcomeID = Evaluation.OutcomeID;
	Instance.State = ECommissionInstanceState::Active;
	Instance.StateChangeSerial = LastStateChangeSerial + 1;

	TArray<FDispatchItemInfo> InventorySnapshot;
	if (Player)
	{
		InventorySnapshot = Player->InventoryItems;
	}
	if (!RemovedItems.IsEmpty() && !Player->ApplyItemTransaction(RemovedItems, {}))
	{
		return SetError(Instance.CommissionID, NAME_None, Instance.NPCID, Instance.InstanceID, Instance.ResolvedOutcomeID,
			TEXT("ConfirmDispatch"), TEXT("Prepared item removal failed after preflight."));
	}
	if (!NPC->TryAssignCommissionInstance(Instance))
	{
		if (Player)
		{
			Player->InventoryItems = MoveTemp(InventorySnapshot);
		}
		return SetError(Instance.CommissionID, NAME_None, Instance.NPCID, Instance.InstanceID, Instance.ResolvedOutcomeID,
			TEXT("ConfirmDispatch"), TEXT("NPC assignment failed; inventory was rolled back."));
	}

	CommissionInstances.Add(Instance.InstanceID, Instance);
	LastStateChangeSerial = Instance.StateChangeSerial;
	CommissionInstanceNPCs.Add(Instance.InstanceID, NPC);
	if (PendingDispatchCommissionID == Instance.CommissionID)
	{
		PendingDispatchCommissionID = NAME_None;
		PendingDispatchCommissionDefinition = nullptr;
	}
	CurrentDraft = FCommissionDraft();
	bHasCurrentDraft = false;
	OutInstance = Instance;
	LastErrorText = FText::GetEmpty();
	OnStateCommittedNative.Broadcast(Instance);
	return true;
}

void UCommissionSubsystem::CancelDraft()
{
	CurrentDraft = FCommissionDraft();
	bHasCurrentDraft = false;
	LastErrorText = FText::GetEmpty();
}

bool UCommissionSubsystem::FindCommissionInstance(const FGuid InstanceID, FCommissionInstance& OutInstance) const
{
	OutInstance = FCommissionInstance();
	const FCommissionInstance* Found = CommissionInstances.Find(InstanceID);
	if (!Found)
	{
		return false;
	}
	OutInstance = *Found;
	return true;
}

TArray<FCommissionInstance> UCommissionSubsystem::GetCommissionInstances() const
{
	TArray<FCommissionInstance> Result;
	CommissionInstances.GenerateValueArray(Result);
	return Result;
}

bool UCommissionSubsystem::HasResolvedCommissionOutcome(
	const FName CommissionID, const FName OutcomeID) const
{
	for (const TPair<FGuid, FCommissionInstance>& Pair : CommissionInstances)
	{
		const FCommissionInstance& Instance = Pair.Value;
		if (Instance.State == ECommissionInstanceState::Resolved
			&& Instance.CommissionID == CommissionID
			&& (OutcomeID.IsNone() || Instance.ResolvedOutcomeID == OutcomeID))
		{
			return true;
		}
	}
	return false;
}

bool UCommissionSubsystem::MarkCommissionReady(const FGuid InstanceID)
{
	FCommissionInstance* Instance = CommissionInstances.Find(InstanceID);
	if (!Instance || Instance->State != ECommissionInstanceState::Active)
	{
		return SetError(NAME_None, NAME_None, NAME_None, InstanceID, NAME_None,
			TEXT("MarkReady"), TEXT("Instance does not exist or is not Active."));
	}
	Instance->State = ECommissionInstanceState::ReadyToResolve;
	Instance->StateChangeSerial = ++LastStateChangeSerial;
	if (ANPCCharacter* NPC = ResolveInstanceNPC(*Instance);
		NPC && NPC->NPCCommissionComponent
		&& NPC->NPCCommissionComponent->ActiveCommissionInstanceID == InstanceID)
	{
		NPC->NPCCommissionComponent->ActiveCommissionInstance = *Instance;
	}
	LastErrorText = FText::GetEmpty();
	const FCommissionInstance Committed = *Instance;
	OnStateCommittedNative.Broadcast(Committed);
	return true;
}

bool UCommissionSubsystem::ResolveCommission(const FGuid InstanceID, FCommissionOutcome& OutOutcome)
{
	OutOutcome = FCommissionOutcome();
	FCommissionInstance* Instance = CommissionInstances.Find(InstanceID);
	if (!Instance)
	{
		return SetError(NAME_None, NAME_None, NAME_None, InstanceID, NAME_None,
			TEXT("ResolveCommission"), TEXT("Commission instance does not exist."));
	}
	if (Instance->State != ECommissionInstanceState::ReadyToResolve || Instance->bOutcomeEffectsApplied)
	{
		return SetError(Instance->CommissionID, NAME_None, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("ResolveCommission"),
			TEXT("Instance is not ReadyToResolve or its outcome effects were already applied."));
	}

	FResolvedCommissionDefinition Definition;
	if (!ResolveInstanceDefinition(*Instance, Definition))
	{
		return false;
	}
	const FCommissionBranchRule* LockedBranch = Definition.RuleSet.Branches.FindByPredicate(
		[Instance](const FCommissionBranchRule& Branch)
		{
			return Branch.OutcomeID == Instance->ResolvedOutcomeID
				&& Branch.Outcome.OutcomeID == Instance->ResolvedOutcomeID;
		});
	if (!LockedBranch)
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("ResolveCommission"),
			TEXT("The locked OutcomeID no longer resolves in the commission rule set."));
	}
	const FCommissionOutcome Outcome = LockedBranch->Outcome;
	ANPCCharacter* NPC = ResolveInstanceNPC(*Instance);
	if (!NPC || !NPC->NPCInfoComponent || !NPC->NPCCommissionComponent
		|| NPC->NPCCommissionComponent->ActiveCommissionInstanceID != InstanceID)
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("ResolveCommission"),
			TEXT("The exact NPC or its active commission instance could not be resolved."));
	}

	APlayerCharacter* Player = ResolvePlayer();
	if ((!Outcome.ConsumedItems.IsEmpty() || !Outcome.GrantedItems.IsEmpty())
		&& (!Player || !Player->CanApplyItemTransaction(Outcome.ConsumedItems, Outcome.GrantedItems)))
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("PreflightOutcome"),
			TEXT("The outcome inventory transaction could not be applied atomically."));
	}
	if (Outcome.ResultLetter)
	{
		const bool bConflictingGrant = Outcome.GrantedItems.ContainsByPredicate(
			[&Outcome](const FCommissionItemAmount& Item)
			{
				return Item.ItemID == Outcome.ResultLetter->LetterID;
			});
		if (!Player || !Outcome.ResultLetter->IsDefinitionValid() || bConflictingGrant
			|| (!Player->FindCollectedLetter(Outcome.ResultLetter->LetterID)
				&& Player->GetItemCount(Outcome.ResultLetter->LetterID) > 0))
		{
			return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
				Instance->ResolvedOutcomeID, TEXT("PreflightOutcome"),
				TEXT("The direct result letter cannot be added to the player inventory."));
		}
	}
	UClueSubsystem* Clues = ResolveClueSubsystem();
	for (const FName ClueID : Outcome.GrantedClueIDs)
	{
		if (!Clues || !Clues->HasClueDefinition(ClueID))
		{
			return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
				Instance->ResolvedOutcomeID, TEXT("PreflightOutcome"),
				FString::Printf(TEXT("Granted clue '%s' is unavailable."), *ClueID.ToString()));
		}
	}
	UStoryWorldStateSubsystem* WorldState = ResolveWorldState();
	if (!Outcome.NamedResults.IsEmpty() && !WorldState)
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("PreflightOutcome"),
			TEXT("Story world state is unavailable for configured named results."));
	}
	AStoryDirector* StoryDirector = ResolveStoryDirector();
	if (!Outcome.StorySignalTags.IsEmpty() && !StoryDirector)
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("PreflightOutcome"),
			TEXT("Story director is unavailable for configured story signals."));
	}

	if (Player && !Player->ApplyItemTransaction(Outcome.ConsumedItems, Outcome.GrantedItems))
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("ApplyOutcome"),
			TEXT("Inventory transaction unexpectedly failed after successful preflight."));
	}
	if (Outcome.ResultLetter && !Player->CollectLetter(Outcome.ResultLetter))
	{
		return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
			Instance->ResolvedOutcomeID, TEXT("ApplyOutcome"),
			TEXT("The direct result letter failed to enter the player inventory after preflight."));
	}
	const int32 AcquiredDay = StoryDirector ? StoryDirector->GetCurrentStoryDay() : INDEX_NONE;
	for (const FName ClueID : Outcome.GrantedClueIDs)
	{
		if (!Clues->CollectClueWithContext(
			ClueID, AcquiredDay, Outcome.OutcomeID, Instance->CommissionID))
		{
			return SetError(Instance->CommissionID, Definition.RuleSetID, Instance->NPCID, InstanceID,
				Instance->ResolvedOutcomeID, TEXT("ApplyOutcome"),
				FString::Printf(TEXT("Granted clue '%s' failed after preflight."), *ClueID.ToString()));
		}
	}
	for (const FCommissionNamedResult& NamedResult : Outcome.NamedResults)
	{
		WorldState->SetNamedResult(NamedResult.Key, NamedResult.Value);
	}
	TArray<FGameplayTag> SignalTags;
	Outcome.StorySignalTags.GetGameplayTagArray(SignalTags);
	for (const FGameplayTag SignalTag : SignalTags)
	{
		FStorySignal Signal;
		Signal.Trigger = SignalTag;
		Signal.SourceID = Instance->CommissionID;
		Signal.ContextName = Instance->ResolvedOutcomeID;
		StoryDirector->SubmitStorySignal(Signal);
	}
	if (Outcome.bSetNPCBodyState)
	{
		NPC->NPCInfoComponent->NPCInfo.BodyState = Outcome.ResultNPCBodyState;
	}
	NPC->NPCCommissionComponent->ClearCommission();
	if (Outcome.bSetNPCCommissionState)
	{
		NPC->NPCCommissionComponent->SetCommissionState(Outcome.ResultNPCCommissionState);
	}

	Instance->bOutcomeEffectsApplied = true;
	Instance->State = ECommissionInstanceState::Resolved;
	Instance->StateChangeSerial = ++LastStateChangeSerial;
	OutOutcome = Outcome;
	LastErrorText = FText::GetEmpty();
	// Copies remain valid if a notification/presentation starts another dispatch and grows the map.
	const FCommissionInstance Committed = *Instance;
	OnStateCommittedNative.Broadcast(Committed);
	PresentOutcome(Committed, Outcome, NPC);
	return true;
}

bool UCommissionSubsystem::ValidateExternalReferences(
	const FName CommissionID,
	const FName RuleSetID,
	const FCommissionRuleSetRow& RuleSet,
	const bool bDirectDefinition) const
{
	UClueSubsystem* Clues = ResolveClueSubsystem();
	TSet<FName> ClueIDs;
	GatherClueReferences(RuleSet, ClueIDs);
	for (const FName ClueID : ClueIDs)
	{
		if (!Clues || !Clues->HasClueDefinition(ClueID))
		{
			return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), NAME_None,
				TEXT("ValidateReferences"), FString::Printf(TEXT("Clue reference '%s' could not be resolved."), *ClueID.ToString()));
		}
	}

	const UDataTable* DialogueTable = ResolveDialogueTable();
	const UDataTable* SceneTable = ResolveSceneTable();
	for (const FCommissionBranchRule& Branch : RuleSet.Branches)
	{
		const FCommissionOutcome& Outcome = Branch.Outcome;
		if (bDirectDefinition && (!Outcome.ReturnDialogueTreeID.IsNone() || !Outcome.ResultLetterID.IsNone()))
		{
			return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), Branch.OutcomeID,
				TEXT("ValidateReferences"), TEXT("Direct commission assets cannot use legacy dialogue or letter IDs."));
		}
		if (bDirectDefinition && Outcome.ReturnDialogue)
		{
			FString DialogueError;
			if (!Outcome.ReturnDialogue->ValidateDefinition(DialogueError))
			{
				return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), Branch.OutcomeID,
					TEXT("ValidateReferences"), FString::Printf(TEXT("Return dialogue asset is invalid: %s"), *DialogueError));
			}
		}
		if (bDirectDefinition && Outcome.ResultLetter && !Outcome.ResultLetter->IsDefinitionValid())
		{
			return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), Branch.OutcomeID,
				TEXT("ValidateReferences"), TEXT("Result letter asset is invalid."));
		}
		if (!bDirectDefinition && !Outcome.ReturnDialogueTreeID.IsNone()
			&& (!DialogueTable || DialogueTable->GetRowStruct() != FDialogueNodeRow::StaticStruct()
				|| !DialogueTable->FindRow<FDialogueNodeRow>(Outcome.ReturnDialogueTreeID, TEXT("Validate commission dialogue"), false)))
		{
			return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), Branch.OutcomeID,
				TEXT("ValidateReferences"), FString::Printf(TEXT("Dialogue reference '%s' could not be resolved."), *Outcome.ReturnDialogueTreeID.ToString()));
		}
		if (!Outcome.FollowUpSceneID.IsNone()
			&& (!SceneTable || SceneTable->GetRowStruct() != FNPCSceneRow::StaticStruct()
				|| !SceneTable->FindRow<FNPCSceneRow>(Outcome.FollowUpSceneID, TEXT("Validate commission scene"), false)))
		{
			return SetError(CommissionID, RuleSetID, NAME_None, FGuid(), Branch.OutcomeID,
				TEXT("ValidateReferences"), FString::Printf(TEXT("NPC scene reference '%s' could not be resolved."), *Outcome.FollowUpSceneID.ToString()));
		}
	}
	return true;
}

bool UCommissionSubsystem::BuildEvaluationContext(FCommissionEvaluationContext& OutContext) const
{
	OutContext = FCommissionEvaluationContext();
	ANPCCharacter* NPC = CurrentDraft.TargetNPC.Get();
	if (!NPC || !NPC->NPCInfoComponent || !NPC->NPCCommissionComponent)
	{
		return SetError(CurrentDraft.CommissionID, NAME_None, CurrentDraft.NPCID, FGuid(), NAME_None,
			TEXT("BuildEvaluationContext"), TEXT("NPC context is invalid."));
	}

	const FNPCInfo& Info = NPC->NPCInfoComponent->NPCInfo;
	OutContext.CommissionID = CurrentDraft.CommissionID;
	OutContext.NPCID = Info.NPCID;
	OutContext.NPCTags = NPC->NPCCommissionComponent->CommissionTags;
	OutContext.TrustLevel = Info.TrustLevel;
	OutContext.BodyState = Info.BodyState;
	for (const FCommissionPreparationRef& Preparation : CurrentDraft.Preparations)
	{
		if (Preparation.IsValid())
		{
			OutContext.Preparations.Add(Preparation);
		}
	}

	if (const UClueSubsystem* Clues = ResolveClueSubsystem())
	{
		OutContext.ClueIDs.Append(Clues->GetCollectedClueIDs());
		OutContext.LeadIDs.Append(Clues->GetUnlockedLeadIDsForCommission(CurrentDraft.CommissionID));
	}

	FResolvedCommissionDefinition Definition;
	if (!ResolveCurrentDraftDefinition(Definition))
	{
		return false;
	}
	const UStoryWorldStateSubsystem* WorldState = ResolveWorldState();
	for (const FCommissionBranchRule& Branch : Definition.RuleSet.Branches)
	{
		AddTagsPresentInWorldState(Branch.Conditions.RequiredWorldTags, WorldState, OutContext.WorldTags);
		AddTagsPresentInWorldState(Branch.Conditions.ForbiddenWorldTags, WorldState, OutContext.WorldTags);
	}
	return true;
}

bool UCommissionSubsystem::IsPreparationAvailable(
	const FCommissionPreparationRef& Preparation,
	FString& OutDetail) const
{
	OutDetail.Reset();
	if (!Preparation.IsValid())
	{
		OutDetail = TEXT("Preparation reference is empty.");
		return false;
	}
	if (Preparation.Type == ECommissionPreparationType::Item)
	{
		const APlayerCharacter* Player = ResolvePlayer();
		if (!Player || Player->GetConsumableItemCount(Preparation.ContentID) <= 0)
		{
			OutDetail = FString::Printf(TEXT("Item preparation '%s' is not available."), *Preparation.ContentID.ToString());
			return false;
		}
		return true;
	}

	UClueSubsystem* Clues = ResolveClueSubsystem();
	FClueDefinitionRow Definition;
	if (!Clues || !Clues->HasClue(Preparation.ContentID)
		|| !Clues->FindClueDefinition(Preparation.ContentID, Definition))
	{
		OutDetail = FString::Printf(TEXT("Clue/evidence preparation '%s' is not collected or defined."), *Preparation.ContentID.ToString());
		return false;
	}
	const bool bDefinitionIsEvidence = Definition.CategoryID == TEXT("Evidence");
	const bool bRequestedEvidence = Preparation.Type == ECommissionPreparationType::Evidence;
	if (bDefinitionIsEvidence != bRequestedEvidence)
	{
		OutDetail = FString::Printf(TEXT("Preparation '%s' has a clue/evidence type mismatch."), *Preparation.ContentID.ToString());
		return false;
	}
	return true;
}

bool UCommissionSubsystem::SetError(
	const FName CommissionID,
	const FName RuleSetID,
	const FName NPCID,
	const FGuid InstanceID,
	const FName OutcomeID,
	const TCHAR* Stage,
	const FString& Detail) const
{
	const FString Message = FString::Printf(
		TEXT("CommissionID=%s RuleSetID=%s NPCID=%s InstanceID=%s OutcomeID=%s Stage=%s: %s"),
		*CommissionID.ToString(),
		*RuleSetID.ToString(),
		*NPCID.ToString(),
		*InstanceID.ToString(),
		*OutcomeID.ToString(),
		Stage,
		*Detail);
	LastErrorText = FText::FromString(Message);
	UE_LOG(LogCommissionSubsystem, Warning, TEXT("%s"), *Message);
	return false;
}

const UDataTable* UCommissionSubsystem::ResolveRuleTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return RuleTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadCommissionRulesTable();
}

const UDataTable* UCommissionSubsystem::ResolveDialogueTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return DialogueTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadDialogueTable();
}

const UDataTable* UCommissionSubsystem::ResolveSceneTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return SceneTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadNPCSceneTable();
}

UQuestContentSubsystem* UCommissionSubsystem::ResolveQuestContentSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return QuestContentForTesting;
	}
#endif
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UQuestContentSubsystem>() : nullptr;
}

UClueSubsystem* UCommissionSubsystem::ResolveClueSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return CluesForTesting;
	}
#endif
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UClueSubsystem>() : nullptr;
}

UStoryWorldStateSubsystem* UCommissionSubsystem::ResolveWorldState() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return WorldStateForTesting;
	}
#endif
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UStoryWorldStateSubsystem>() : nullptr;
}

APlayerCharacter* UCommissionSubsystem::ResolvePlayer() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseDependenciesForTesting)
	{
		return PlayerForTesting;
	}
#endif
	return Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
}

UDialogueSubsystem* UCommissionSubsystem::ResolveDialogueSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (DialogueForTesting)
	{
		return DialogueForTesting;
	}
#endif
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
}

UNPCSceneSubsystem* UCommissionSubsystem::ResolveSceneSubsystem() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (ScenesForTesting)
	{
		return ScenesForTesting;
	}
#endif
	UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UNPCSceneSubsystem>() : nullptr;
}

AStoryDirector* UCommissionSubsystem::ResolveStoryDirector() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (StoryDirectorForTesting)
	{
		return StoryDirectorForTesting;
	}
#endif
	UWorld* World = GetWorld();
	AStoryDirector* Match = nullptr;
	if (World)
	{
		for (TActorIterator<AStoryDirector> It(World); It; ++It)
		{
			if (Match)
			{
				return nullptr;
			}
			Match = *It;
		}
	}
	return Match;
}

ANPCCharacter* UCommissionSubsystem::ResolveInstanceNPC(const FCommissionInstance& Instance) const
{
	if (const TWeakObjectPtr<ANPCCharacter>* StoredNPC = CommissionInstanceNPCs.Find(Instance.InstanceID);
		StoredNPC && StoredNPC->IsValid())
	{
		return StoredNPC->Get();
	}

	UWorld* World = GetWorld();
	ANPCCharacter* Match = nullptr;
	if (World)
	{
		for (TActorIterator<ANPCCharacter> It(World); It; ++It)
		{
			ANPCCharacter* Candidate = *It;
			if (Candidate->NPCInfoComponent && Candidate->NPCInfoComponent->NPCInfo.NPCID == Instance.NPCID)
			{
				if (Match)
				{
					return nullptr;
				}
				Match = Candidate;
			}
		}
	}
	return Match;
}

void UCommissionSubsystem::PresentOutcome(
	const FCommissionInstance& Instance,
	const FCommissionOutcome& Outcome,
	ANPCCharacter* NPC)
{
	const bool bHasDirectDialogue = IsValid(Outcome.ReturnDialogue);
	const bool bHasLegacyDialogue = !Outcome.ReturnDialogueTreeID.IsNone();
	const bool bHasDialogue = bHasDirectDialogue || bHasLegacyDialogue;
	const bool bHasScene = !Outcome.FollowUpSceneID.IsNone();
	if (!bHasDialogue && !bHasScene)
	{
		return;
	}

	if (bHasDialogue)
	{
		UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem();
		int32 PendingIndex = INDEX_NONE;
		if (bHasScene)
		{
			EnsureOutcomeDialogueBinding();
			FPendingOutcomePresentation& Pending = PendingOutcomePresentations.AddDefaulted_GetRef();
			Pending.DialogueTreeID = bHasDirectDialogue
				? Outcome.ReturnDialogue->DialogueID
				: Outcome.ReturnDialogueTreeID;
			Pending.SceneID = Outcome.FollowUpSceneID;
			Pending.NPC = NPC;
			PendingIndex = PendingOutcomePresentations.Num() - 1;
		}
		const bool bStarted = Dialogue && (bHasDirectDialogue
			? Dialogue->StartDialogueDefinitionForNPC(NPC, Outcome.ReturnDialogue)
			: Dialogue->StartStoryDialogueForNPC(NPC, Outcome.ReturnDialogueTreeID));
		if (bStarted)
		{
			return;
		}
		if (PendingOutcomePresentations.IsValidIndex(PendingIndex))
		{
			PendingOutcomePresentations.RemoveAt(PendingIndex);
		}
		SetError(Instance.CommissionID, NAME_None, Instance.NPCID, Instance.InstanceID,
			Instance.ResolvedOutcomeID, TEXT("PresentOutcome"),
			FString::Printf(TEXT("Return dialogue '%s' failed to start after core settlement."),
				bHasDirectDialogue ? *GetNameSafe(Outcome.ReturnDialogue) : *Outcome.ReturnDialogueTreeID.ToString()));
	}

	if (bHasScene)
	{
		UNPCSceneSubsystem* Scenes = ResolveSceneSubsystem();
		if (!Scenes || !Scenes->PlayNPCScene(Outcome.FollowUpSceneID))
		{
			SetError(Instance.CommissionID, NAME_None, Instance.NPCID, Instance.InstanceID,
				Instance.ResolvedOutcomeID, TEXT("PresentOutcome"),
				FString::Printf(TEXT("Follow-up scene '%s' failed to start after core settlement."),
					*Outcome.FollowUpSceneID.ToString()));
		}
	}
}

void UCommissionSubsystem::EnsureOutcomeDialogueBinding()
{
	if (OutcomeDialogueEndedHandle.IsValid())
	{
		return;
	}
	if (UDialogueSubsystem* Dialogue = ResolveDialogueSubsystem())
	{
		OutcomeDialogueEndedHandle = Dialogue->OnDialogueEndedForNPCNative.AddUObject(
			this, &UCommissionSubsystem::HandleOutcomeDialogueEnded);
	}
}

void UCommissionSubsystem::HandleOutcomeDialogueEnded(const FName DialogueTreeID, ANPCCharacter* NPC)
{
	for (int32 Index = PendingOutcomePresentations.Num() - 1; Index >= 0; --Index)
	{
		const FPendingOutcomePresentation& Pending = PendingOutcomePresentations[Index];
		if (Pending.DialogueTreeID != DialogueTreeID || Pending.NPC.Get() != NPC)
		{
			continue;
		}
		const FName SceneID = Pending.SceneID;
		PendingOutcomePresentations.RemoveAt(Index);
		if (UNPCSceneSubsystem* Scenes = ResolveSceneSubsystem(); !Scenes || !Scenes->PlayNPCScene(SceneID))
		{
			UE_LOG(LogCommissionSubsystem, Warning,
				TEXT("Dialogue '%s' ended for NPC '%s', but follow-up SceneID='%s' failed to start."),
				*DialogueTreeID.ToString(), *GetNameSafe(NPC), *SceneID.ToString());
		}
		return;
	}
}

#if WITH_DEV_AUTOMATION_TESTS
void UCommissionSubsystem::SetDependenciesForTesting(
	UQuestContentSubsystem* InQuestContent,
	UDataTable* InRuleTable,
	UDataTable* InDialogueTable,
	UDataTable* InSceneTable,
	UClueSubsystem* InClues,
	UStoryWorldStateSubsystem* InWorldState,
	APlayerCharacter* InPlayer)
{
	bUseDependenciesForTesting = true;
	QuestContentForTesting = InQuestContent;
	RuleTableForTesting = InRuleTable;
	DialogueTableForTesting = InDialogueTable;
	SceneTableForTesting = InSceneTable;
	CluesForTesting = InClues;
	WorldStateForTesting = InWorldState;
	PlayerForTesting = InPlayer;
}

void UCommissionSubsystem::SetOutcomeDependenciesForTesting(
	UDialogueSubsystem* InDialogue,
	UNPCSceneSubsystem* InScenes,
	AStoryDirector* InStoryDirector)
{
	if (DialogueForTesting && OutcomeDialogueEndedHandle.IsValid())
	{
		DialogueForTesting->OnDialogueEndedForNPCNative.Remove(OutcomeDialogueEndedHandle);
	}
	OutcomeDialogueEndedHandle.Reset();
	DialogueForTesting = InDialogue;
	ScenesForTesting = InScenes;
	StoryDirectorForTesting = InStoryDirector;
}
#endif
