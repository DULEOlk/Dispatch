#include "Commission/CommissionRuleEvaluator.h"

namespace
{
bool SetValidationError(FString& OutError, const FName CommissionID, const FName RuleSetID, const FString& Detail)
{
	OutError = FString::Printf(
		TEXT("CommissionID=%s RuleSetID=%s Stage=ValidateRuleSet: %s"),
		*CommissionID.ToString(), *RuleSetID.ToString(), *Detail);
	return false;
}

bool ValidateNames(const TArray<FName>& Names)
{
	return !Names.Contains(NAME_None);
}

bool ValidatePreparations(const TArray<FCommissionPreparationRef>& Preparations, const TSet<ECommissionPreparationType>& AllowedTypes)
{
	TSet<FCommissionPreparationRef> Seen;
	for (const FCommissionPreparationRef& Preparation : Preparations)
	{
		if (!Preparation.IsValid() || !AllowedTypes.Contains(Preparation.Type) || Seen.Contains(Preparation))
		{
			return false;
		}
		Seen.Add(Preparation);
	}
	return true;
}

bool ValidateItemAmounts(const TArray<FCommissionItemAmount>& Amounts)
{
	for (const FCommissionItemAmount& Amount : Amounts)
	{
		if (Amount.ItemID.IsNone() || Amount.Count <= 0)
		{
			return false;
		}
	}
	return true;
}
}

bool FCommissionRuleEvaluator::ValidateRuleSet(
	const FName CommissionID,
	const FName RuleSetID,
	const FCommissionRuleSetRow& RuleSet,
	FString& OutError)
{
	OutError.Reset();
	if (CommissionID.IsNone() || RuleSetID.IsNone())
	{
		return SetValidationError(OutError, CommissionID, RuleSetID, TEXT("CommissionID and RuleSetID must be set."));
	}
	if (RuleSet.QuestID != CommissionID)
	{
		return SetValidationError(OutError, CommissionID, RuleSetID,
			FString::Printf(TEXT("QuestID '%s' does not match the source quest."), *RuleSet.QuestID.ToString()));
	}
	if (RuleSet.ExecutionDays < 1)
	{
		return SetValidationError(OutError, CommissionID, RuleSetID,
			FString::Printf(TEXT("ExecutionDays must be at least 1, got %d."), RuleSet.ExecutionDays));
	}
	if (RuleSet.EarliestDispatchDay < 1)
	{
		return SetValidationError(OutError, CommissionID, RuleSetID,
			FString::Printf(TEXT("EarliestDispatchDay must be at least 1, got %d."), RuleSet.EarliestDispatchDay));
	}
	if (RuleSet.MaxPreparationSlots != 3)
	{
		return SetValidationError(OutError, CommissionID, RuleSetID,
			FString::Printf(TEXT("MaxPreparationSlots must be 3, got %d."), RuleSet.MaxPreparationSlots));
	}
	if (RuleSet.AllowedPreparationTypes.IsEmpty())
	{
		return SetValidationError(OutError, CommissionID, RuleSetID, TEXT("AllowedPreparationTypes must not be empty."));
	}

	TSet<ECommissionPreparationType> AllowedTypes;
	for (const ECommissionPreparationType Type : RuleSet.AllowedPreparationTypes)
	{
		if (AllowedTypes.Contains(Type))
		{
			return SetValidationError(OutError, CommissionID, RuleSetID, TEXT("AllowedPreparationTypes contains a duplicate type."));
		}
		AllowedTypes.Add(Type);
	}

	if (RuleSet.DefaultOutcomeID.IsNone())
	{
		return SetValidationError(OutError, CommissionID, RuleSetID, TEXT("DefaultOutcomeID must be set."));
	}
	if (RuleSet.Branches.IsEmpty())
	{
		return SetValidationError(OutError, CommissionID, RuleSetID, TEXT("At least one branch is required."));
	}

	TSet<FName> OutcomeIDs;
	const FCommissionBranchRule* DefaultBranch = nullptr;
	for (const FCommissionBranchRule& Branch : RuleSet.Branches)
	{
		if (Branch.OutcomeID.IsNone() || OutcomeIDs.Contains(Branch.OutcomeID))
		{
			return SetValidationError(OutError, CommissionID, RuleSetID,
				FString::Printf(TEXT("OutcomeID '%s' is empty or duplicated."), *Branch.OutcomeID.ToString()));
		}
		OutcomeIDs.Add(Branch.OutcomeID);

		if (Branch.Outcome.OutcomeID != Branch.OutcomeID)
		{
			return SetValidationError(OutError, CommissionID, RuleSetID,
				FString::Printf(TEXT("Branch OutcomeID '%s' does not match its outcome payload '%s'."),
					*Branch.OutcomeID.ToString(), *Branch.Outcome.OutcomeID.ToString()));
		}

		const FCommissionBranchConditions& Conditions = Branch.Conditions;
		if (!ValidateNames(Conditions.AllowedNPCIDs) || !ValidateNames(Conditions.ForbiddenNPCIDs)
			|| !ValidateNames(Conditions.RequiredClueIDs) || !ValidateNames(Conditions.RequiredLeadIDs))
		{
			return SetValidationError(OutError, CommissionID, RuleSetID,
				FString::Printf(TEXT("OutcomeID '%s' contains an empty NPC or clue reference."), *Branch.OutcomeID.ToString()));
		}
		if (!ValidatePreparations(Conditions.RequiredPreparations, AllowedTypes)
			|| !ValidatePreparations(Conditions.AnyPreparations, AllowedTypes)
			|| !ValidatePreparations(Conditions.ForbiddenPreparations, AllowedTypes))
		{
			return SetValidationError(OutError, CommissionID, RuleSetID,
				FString::Printf(TEXT("OutcomeID '%s' contains an invalid, duplicate, or disallowed preparation reference."), *Branch.OutcomeID.ToString()));
		}

		const FCommissionOutcome& Outcome = Branch.Outcome;
		TArray<FName> ResolvedGrantedClueIDs;
		Outcome.GetResolvedGrantedClueIDs(ResolvedGrantedClueIDs);
		const bool bHasInvalidTypedClue = Outcome.GrantedClues.ContainsByPredicate(
			[](const TSoftObjectPtr<UClueDefinition>& Clue) { return Clue.IsNull(); });
		if (!ValidateItemAmounts(Outcome.GrantedItems) || !ValidateItemAmounts(Outcome.ConsumedItems)
			|| bHasInvalidTypedClue || !ValidateNames(ResolvedGrantedClueIDs))
		{
			return SetValidationError(OutError, CommissionID, RuleSetID,
				FString::Printf(TEXT("OutcomeID '%s' contains an invalid item amount or clue reference."), *Branch.OutcomeID.ToString()));
		}
		for (const FCommissionNamedResult& Result : Outcome.NamedResults)
		{
			if (Result.Key.IsNone() || Result.Value.IsNone())
			{
				return SetValidationError(OutError, CommissionID, RuleSetID,
					FString::Printf(TEXT("OutcomeID '%s' contains an invalid named result."), *Branch.OutcomeID.ToString()));
			}
		}

		if (Branch.OutcomeID == RuleSet.DefaultOutcomeID)
		{
			DefaultBranch = &Branch;
		}
	}

	if (!DefaultBranch)
	{
		return SetValidationError(OutError, CommissionID, RuleSetID,
			FString::Printf(TEXT("DefaultOutcomeID '%s' does not resolve to a branch."), *RuleSet.DefaultOutcomeID.ToString()));
	}
	if (HasAnyConditions(DefaultBranch->Conditions))
	{
		return SetValidationError(OutError, CommissionID, RuleSetID, TEXT("The default outcome branch must be unconditional."));
	}
	return true;
}

bool FCommissionRuleEvaluator::HasAnyConditions(const FCommissionBranchConditions& Conditions)
{
	return !Conditions.AllowedNPCIDs.IsEmpty() || !Conditions.ForbiddenNPCIDs.IsEmpty()
		|| !Conditions.RequiredNPCTags.IsEmpty() || !Conditions.ForbiddenNPCTags.IsEmpty()
		|| !Conditions.RequiredPreparations.IsEmpty() || !Conditions.AnyPreparations.IsEmpty()
		|| !Conditions.ForbiddenPreparations.IsEmpty() || !Conditions.RequiredClueIDs.IsEmpty()
		|| !Conditions.RequiredLeadIDs.IsEmpty()
		|| !Conditions.RequiredWorldTags.IsEmpty() || !Conditions.ForbiddenWorldTags.IsEmpty()
		|| Conditions.bUseMinimumTrustLevel || Conditions.bUseRequiredBodyState;
}

bool FCommissionRuleEvaluator::Evaluate(
	const FCommissionRuleSetRow& RuleSet,
	const FCommissionEvaluationContext& Context,
	FCommissionEvaluation& OutEvaluation,
	FString& OutError)
{
	OutEvaluation = FCommissionEvaluation();
	OutError.Reset();

	if (!ValidateRuleSet(Context.CommissionID, RuleSet.QuestID, RuleSet, OutError))
	{
		OutEvaluation.ErrorText = FText::FromString(OutError);
		return false;
	}

	int32 HighestPriority = TNumericLimits<int32>::Lowest();
	TArray<int32> HighestMatches;
	for (int32 BranchIndex = 0; BranchIndex < RuleSet.Branches.Num(); ++BranchIndex)
	{
		const FCommissionBranchRule& Branch = RuleSet.Branches[BranchIndex];
		if (Branch.OutcomeID == RuleSet.DefaultOutcomeID)
		{
			continue;
		}
		if (!Matches(Branch.Conditions, Context))
		{
			continue;
		}

		if (Branch.Priority > HighestPriority)
		{
			HighestPriority = Branch.Priority;
			HighestMatches.Reset();
			HighestMatches.Add(BranchIndex);
		}
		else if (Branch.Priority == HighestPriority)
		{
			HighestMatches.Add(BranchIndex);
		}
	}

	if (HighestMatches.IsEmpty())
	{
		const int32 DefaultIndex = RuleSet.Branches.IndexOfByPredicate(
			[&RuleSet](const FCommissionBranchRule& Branch)
			{
				return Branch.OutcomeID == RuleSet.DefaultOutcomeID
					&& !HasAnyConditions(Branch.Conditions);
			});
		if (DefaultIndex != INDEX_NONE)
		{
			HighestMatches.Add(DefaultIndex);
			HighestPriority = RuleSet.Branches[DefaultIndex].Priority;
		}
	}

	if (HighestMatches.Num() != 1)
	{
		TArray<FString> ConflictingOutcomeIDs;
		for (const int32 BranchIndex : HighestMatches)
		{
			if (RuleSet.Branches.IsValidIndex(BranchIndex))
			{
				ConflictingOutcomeIDs.Add(RuleSet.Branches[BranchIndex].OutcomeID.ToString());
			}
		}
		OutError = FString::Printf(
			TEXT("CommissionID=%s RuleSetID=%s NPCID=%s Stage=Evaluate: expected one highest-priority branch, found %d at Priority=%d. Conflicts=[%s]"),
			*Context.CommissionID.ToString(),
			*RuleSet.QuestID.ToString(),
			*Context.NPCID.ToString(),
			HighestMatches.Num(),
			HighestPriority,
			*FString::Join(ConflictingOutcomeIDs, TEXT(", ")));
		OutEvaluation.ErrorText = FText::FromString(OutError);
		return false;
	}

	const int32 MatchIndex = HighestMatches[0];
	const FCommissionBranchRule& Match = RuleSet.Branches[MatchIndex];
	OutEvaluation.bSuccess = true;
	OutEvaluation.OutcomeID = Match.OutcomeID;
	OutEvaluation.MatchedBranchIndex = MatchIndex;
	OutEvaluation.PreviewReactionText = Match.PreviewReactionText.IsEmpty()
		? RuleSet.DefaultPreviewReactionText
		: Match.PreviewReactionText;
	OutEvaluation.Outcome = Match.Outcome;
	return true;
}

bool FCommissionRuleEvaluator::Matches(
	const FCommissionBranchConditions& Conditions,
	const FCommissionEvaluationContext& Context)
{
	if (!Conditions.AllowedNPCIDs.IsEmpty() && !Conditions.AllowedNPCIDs.Contains(Context.NPCID))
	{
		return false;
	}
	if (Conditions.ForbiddenNPCIDs.Contains(Context.NPCID))
	{
		return false;
	}
	if (!Context.NPCTags.HasAll(Conditions.RequiredNPCTags)
		|| Context.NPCTags.HasAny(Conditions.ForbiddenNPCTags))
	{
		return false;
	}

	for (const FCommissionPreparationRef& Required : Conditions.RequiredPreparations)
	{
		if (!Context.Preparations.Contains(Required))
		{
			return false;
		}
	}
	if (!Conditions.AnyPreparations.IsEmpty())
	{
		const bool bHasAny = Conditions.AnyPreparations.ContainsByPredicate(
			[&Context](const FCommissionPreparationRef& Candidate)
			{
				return Context.Preparations.Contains(Candidate);
			});
		if (!bHasAny)
		{
			return false;
		}
	}
	for (const FCommissionPreparationRef& Forbidden : Conditions.ForbiddenPreparations)
	{
		if (Context.Preparations.Contains(Forbidden))
		{
			return false;
		}
	}

	for (const FName RequiredClueID : Conditions.RequiredClueIDs)
	{
		if (!Context.ClueIDs.Contains(RequiredClueID))
		{
			return false;
		}
	}
	for (const FName RequiredLeadID : Conditions.RequiredLeadIDs)
	{
		if (!Context.LeadIDs.Contains(RequiredLeadID))
		{
			return false;
		}
	}
	if (!Context.WorldTags.HasAll(Conditions.RequiredWorldTags)
		|| Context.WorldTags.HasAny(Conditions.ForbiddenWorldTags))
	{
		return false;
	}
	if (Conditions.bUseMinimumTrustLevel
		&& static_cast<uint8>(Context.TrustLevel) < static_cast<uint8>(Conditions.MinimumTrustLevel))
	{
		return false;
	}
	if (Conditions.bUseRequiredBodyState && Context.BodyState != Conditions.RequiredBodyState)
	{
		return false;
	}
	return true;
}
