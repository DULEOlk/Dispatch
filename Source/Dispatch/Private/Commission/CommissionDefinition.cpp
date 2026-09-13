#include "Commission/CommissionDefinition.h"

#include "Commission/CommissionRuleEvaluator.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/LetterDefinition.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FName UCommissionDefinition::GetStoryContentID() const
{
	return CommissionID;
}

FText UCommissionDefinition::GetStoryContentDisplayName() const
{
	return Display.QuestTitle.IsEmpty() ? FText::FromName(CommissionID) : Display.QuestTitle;
}

EStoryContentType UCommissionDefinition::GetStoryContentType() const
{
	return EStoryContentType::Commission;
}

TSoftObjectPtr<UTexture2D> UCommissionDefinition::GetStoryContentIcon() const
{
	return Display.QuestListIcon;
}

void UCommissionDefinition::GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
{
	OutReferences.Reset();
	for (const FCommissionBranchRule& Branch : Branches)
	{
		const FCommissionOutcome& Outcome = Branch.Outcome;
		if (Outcome.ReturnDialogue)
		{
			OutReferences.Add(TSoftObjectPtr<UObject>(Outcome.ReturnDialogue.Get()));
		}
		if (Outcome.ResultLetter)
		{
			OutReferences.Add(TSoftObjectPtr<UObject>(Outcome.ResultLetter.Get()));
		}
	}
}

bool UCommissionDefinition::ValidateStoryContent(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	FString Error;
	if (ValidateDefinition(Error))
	{
		return true;
	}

	OutErrors.Add(FText::FromString(Error));
	return false;
}

FCommissionRuleSetRow UCommissionDefinition::BuildRuleSet() const
{
	FCommissionRuleSetRow Result;
	Result.QuestID = CommissionID;
	Result.ExecutionDays = ExecutionDays;
	Result.EarliestDispatchDay = EarliestDispatchDay;
	Result.FinalDayPolicy = FinalDayPolicy;
	Result.MaxPreparationSlots = MaxPreparationSlots;
	Result.AllowedPreparationTypes = AllowedPreparationTypes;
	Result.DefaultOutcomeID = DefaultOutcomeID;
	Result.DefaultPreviewReactionText = DefaultPreviewReactionText;
	Result.Branches = Branches;
	return Result;
}

bool UCommissionDefinition::ValidateDefinition(FString& OutError) const
{
	OutError.Reset();
	if (CommissionID.IsNone())
	{
		OutError = TEXT("CommissionID is empty.");
		return false;
	}

	const FCommissionRuleSetRow RuleSet = BuildRuleSet();
	if (!FCommissionRuleEvaluator::ValidateRuleSet(CommissionID, CommissionID, RuleSet, OutError))
	{
		return false;
	}
	for (const FCommissionBranchRule& Branch : Branches)
	{
		const FCommissionOutcome& Outcome = Branch.Outcome;
		if (!Outcome.ReturnDialogueTreeID.IsNone() || !Outcome.ResultLetterID.IsNone())
		{
			OutError = FString::Printf(TEXT("Outcome '%s' uses legacy presentation IDs; assign direct assets instead."),
				*Branch.OutcomeID.ToString());
			return false;
		}
		if (Outcome.ReturnDialogue)
		{
			FString DialogueError;
			if (!Outcome.ReturnDialogue->ValidateDefinition(DialogueError))
			{
				OutError = FString::Printf(TEXT("Outcome '%s' has an invalid return dialogue: %s"),
					*Branch.OutcomeID.ToString(), *DialogueError);
				return false;
			}
		}
		if (Outcome.ResultLetter && !Outcome.ResultLetter->IsDefinitionValid())
		{
			OutError = FString::Printf(TEXT("Outcome '%s' has an invalid result letter."), *Branch.OutcomeID.ToString());
			return false;
		}
	}

	TSet<FName> LeadIDs;
	for (const FCommissionLeadDefinition& Lead : Leads)
	{
		if (Lead.LeadID.IsNone() || Lead.FirstClueID.IsNone() || Lead.SecondClueID.IsNone())
		{
			OutError = TEXT("Every lead requires LeadID and two clue IDs.");
			return false;
		}
		if (Lead.FirstClueID == Lead.SecondClueID)
		{
			OutError = FString::Printf(TEXT("Lead '%s' must reference two different clues."), *Lead.LeadID.ToString());
			return false;
		}
		if (LeadIDs.Contains(Lead.LeadID))
		{
			OutError = FString::Printf(TEXT("Duplicate LeadID '%s'."), *Lead.LeadID.ToString());
			return false;
		}
		LeadIDs.Add(Lead.LeadID);
	}

	return true;
}

#if WITH_EDITOR
EDataValidationResult UCommissionDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateDefinition(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return ParentResult == EDataValidationResult::Invalid
		? EDataValidationResult::Invalid
		: EDataValidationResult::Valid;
}
#endif
