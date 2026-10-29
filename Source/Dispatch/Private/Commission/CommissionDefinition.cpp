#include "Commission/CommissionDefinition.h"

#include "Commission/CommissionRuleEvaluator.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/LetterDefinition.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

bool FCommissionPresentation::HasAuthoredContent() const
{
	return !Title.IsEmpty()
		|| !Summary.IsEmpty()
		|| !Description.IsEmpty()
		|| !Meta.IsEmpty()
		|| !Location.IsEmpty()
		|| !Requester.IsEmpty()
		|| !Reward.IsEmpty()
		|| !ListIcon.IsNull()
		|| !DetailImage.IsNull()
		|| !MapImage.IsNull();
}

void FCommissionOutcome::GetResolvedGrantedClueIDs(TArray<FName>& OutClueIDs) const
{
	OutClueIDs.Reset();
	if (!GrantedClues.IsEmpty())
	{
		for (const TSoftObjectPtr<UClueDefinition>& ClueReference : GrantedClues)
		{
			if (const UClueDefinition* Clue = ClueReference.LoadSynchronous())
			{
				OutClueIDs.Add(Clue->ClueID);
			}
		}
		return;
	}
	OutClueIDs = GrantedClueIDs;
}

UDialogueDefinition* FCommissionOutcome::LoadResolvedReturnDialogue() const
{
	return !ReturnDialogueReference.IsNull()
		? ReturnDialogueReference.LoadSynchronous()
		: ReturnDialogue.Get();
}

ULetterDefinition* FCommissionOutcome::LoadResolvedResultLetter() const
{
	return !ResultLetterReference.IsNull()
		? ResultLetterReference.LoadSynchronous()
		: ResultLetter.Get();
}

FCommissionPresentation UCommissionDefinition::GetResolvedPresentation() const
{
	if (Presentation.HasAuthoredContent())
	{
		return Presentation;
	}

	FCommissionPresentation LegacyPresentation;
	LegacyPresentation.Title = Display.QuestTitle;
	LegacyPresentation.Summary = Display.QuestSummary;
	LegacyPresentation.Description = Display.QuestDescription;
	LegacyPresentation.Meta = Display.QuestMeta;
	LegacyPresentation.Location = Display.QuestLocation;
	LegacyPresentation.Requester = Display.QuestRequester;
	LegacyPresentation.Reward = Display.QuestReward;
	LegacyPresentation.ListIcon = Display.QuestListIcon;
	LegacyPresentation.DetailImage = Display.QuestDetailImage;
	LegacyPresentation.MapImage = Display.QuestMapImage;
	return LegacyPresentation;
}

FName UCommissionDefinition::GetStoryContentID() const
{
	return CommissionID;
}

FText UCommissionDefinition::GetStoryContentDisplayName() const
{
	const FText Title = GetResolvedPresentation().Title;
	return Title.IsEmpty() ? FText::FromName(CommissionID) : Title;
}

EStoryContentType UCommissionDefinition::GetStoryContentType() const
{
	return EStoryContentType::Commission;
}

TSoftObjectPtr<UTexture2D> UCommissionDefinition::GetStoryContentIcon() const
{
	return GetResolvedPresentation().ListIcon;
}

void UCommissionDefinition::GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
{
	OutReferences.Reset();
	for (const FCommissionBranchRule& Branch : Branches)
	{
		const FCommissionOutcome& Outcome = Branch.Outcome;
		if (!Outcome.ReturnDialogueReference.IsNull())
		{
			OutReferences.AddUnique(TSoftObjectPtr<UObject>(Outcome.ReturnDialogueReference.ToSoftObjectPath()));
		}
		else if (Outcome.ReturnDialogue)
		{
			OutReferences.Add(TSoftObjectPtr<UObject>(Outcome.ReturnDialogue.Get()));
		}
		if (!Outcome.ResultLetterReference.IsNull())
		{
			OutReferences.AddUnique(TSoftObjectPtr<UObject>(Outcome.ResultLetterReference.ToSoftObjectPath()));
		}
		else if (Outcome.ResultLetter)
		{
			OutReferences.Add(TSoftObjectPtr<UObject>(Outcome.ResultLetter.Get()));
		}
		for (const TSoftObjectPtr<UClueDefinition>& Clue : Outcome.GrantedClues)
		{
			if (!Clue.IsNull())
			{
				OutReferences.AddUnique(TSoftObjectPtr<UObject>(Clue.ToSoftObjectPath()));
			}
		}
	}
}

void UCommissionDefinition::GetDirectStoryContentReferenceDetails(TArray<FStoryContentReference>& OutReferences) const
{
	OutReferences.Reset();
	for (int32 BranchIndex = 0; BranchIndex < Branches.Num(); ++BranchIndex)
	{
		const FCommissionOutcome& Outcome = Branches[BranchIndex].Outcome;
		const FString Prefix = FString::Printf(TEXT("Branches[%d].Outcome"), BranchIndex);
		const TSoftObjectPtr<UObject> Dialogue = !Outcome.ReturnDialogueReference.IsNull()
			? TSoftObjectPtr<UObject>(Outcome.ReturnDialogueReference.ToSoftObjectPath())
			: TSoftObjectPtr<UObject>(Outcome.ReturnDialogue.Get());
		if (!Dialogue.IsNull()) OutReferences.Add({Prefix + TEXT(".ReturnDialogueReference"), Dialogue});
		const TSoftObjectPtr<UObject> Letter = !Outcome.ResultLetterReference.IsNull()
			? TSoftObjectPtr<UObject>(Outcome.ResultLetterReference.ToSoftObjectPath())
			: TSoftObjectPtr<UObject>(Outcome.ResultLetter.Get());
		if (!Letter.IsNull()) OutReferences.Add({Prefix + TEXT(".ResultLetterReference"), Letter});
		for (int32 ClueIndex = 0; ClueIndex < Outcome.GrantedClues.Num(); ++ClueIndex)
		{
			OutReferences.Add({FString::Printf(TEXT("%s.GrantedClues[%d]"), *Prefix, ClueIndex),
				TSoftObjectPtr<UObject>(Outcome.GrantedClues[ClueIndex].ToSoftObjectPath())});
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
		UDialogueDefinition* ReturnDialogue = Outcome.LoadResolvedReturnDialogue();
		ULetterDefinition* ResultLetter = Outcome.LoadResolvedResultLetter();
		if (!Outcome.ReturnDialogueTreeID.IsNone() || !Outcome.ResultLetterID.IsNone())
		{
			OutError = FString::Printf(TEXT("Outcome '%s' uses legacy presentation IDs; assign direct assets instead."),
				*Branch.OutcomeID.ToString());
			return false;
		}
		if (ReturnDialogue)
		{
			FString DialogueError;
			if (!ReturnDialogue->ValidateDefinition(DialogueError))
			{
				OutError = FString::Printf(TEXT("Outcome '%s' has an invalid return dialogue: %s"),
					*Branch.OutcomeID.ToString(), *DialogueError);
				return false;
			}
		}
		if (ResultLetter && !ResultLetter->IsDefinitionValid())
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
