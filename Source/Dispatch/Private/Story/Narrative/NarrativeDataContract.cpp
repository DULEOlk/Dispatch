#include "Story/Narrative/NarrativeDataContract.h"

#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"

bool FNarrativeDataContract::ValidateAction(const FNarrativeActionDefinition& Action, FText& OutError)
{
	OutError = FText::GetEmpty();
	UClass* RequiredClass = nullptr;
	switch (Action.Type)
	{
	case ENarrativeActionType::PresentLetter: RequiredClass = ULetterDefinition::StaticClass(); break;
	case ENarrativeActionType::StartDialogue: RequiredClass = UDialogueDefinition::StaticClass(); break;
	case ENarrativeActionType::OpenCommission: RequiredClass = UCommissionDefinition::StaticClass(); break;
	case ENarrativeActionType::WaitForClue: RequiredClass = UClueDefinition::StaticClass(); break;
	case ENarrativeActionType::OpenWriting: RequiredClass = UDayDefinition::StaticClass(); break;
	case ENarrativeActionType::None:
	case ENarrativeActionType::CompleteEpisode:
		if (!Action.ContentAsset.IsNull() || !Action.TargetAsset.IsNull())
		{
			OutError = FText::FromString(TEXT("Synchronous action does not use ContentAsset or TargetAsset; clear these ignored references."));
		}
		break;
	case ENarrativeActionType::RequestScene:
		// Existing scene executor uses a scene key; scene-DA migration is a separate step.
		if (Action.ContextID.IsNone())
		{
			OutError = FText::FromString(TEXT("RequestScene requires ContextID (scene key)."));
		}
		break;
	default:
		OutError = FText::FromString(TEXT("Unknown narrative action type."));
		break;
	}
	if (RequiredClass != nullptr)
	{
		UObject* Content = Action.ContentAsset.LoadSynchronous();
		if (Content == nullptr || !Content->IsA(RequiredClass))
		{
			OutError = FText::FromString(FString::Printf(TEXT("ContentAsset '%s' must reference a loadable %s DA."),
				*Action.ContentAsset.ToString(), *RequiredClass->GetName()));
		}
	}
	if (!Action.TargetAsset.IsNull()
		&& (Action.Type == ENarrativeActionType::StartDialogue || Action.Type == ENarrativeActionType::OpenCommission))
	{
		if (Cast<UNPCDefinition>(Action.TargetAsset.LoadSynchronous()) == nullptr)
		{
			OutError = FText::FromString(TEXT("TargetAsset must reference an NPCDefinition DA, not an actor or dialogue."));
		}
	}
	return OutError.IsEmpty();
}

void FNarrativeDataContract::ValidateReferences(const UStoryCampaignDefinition& Campaign,
	const UStoryEpisodeDefinition& Episode, TArray<FText>& OutErrors)
{
	// Catalog-less legacy campaigns still use structural validation, never a second catalog.
	if (Campaign.ContentCatalog == nullptr) return;
	const auto CheckReference = [&](const TSoftObjectPtr<UObject>& Reference, const FString& Location)
	{
		if (Reference.IsNull()) return;
		UObject* Object = Reference.LoadSynchronous();
		const bool bOwnedEpisode = Cast<UStoryEpisodeDefinition>(Object) != nullptr
			&& Campaign.Episodes.Contains(Cast<UStoryEpisodeDefinition>(Object));
		if (Object == nullptr || (Object != &Campaign && !bOwnedEpisode
			&& !Campaign.ContentCatalog->ContainsContent(Reference.ToSoftObjectPath())))
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Episode '%s' %s: reference '%s' is missing or not registered in this Campaign/ContentCatalog."),
				*Episode.EpisodeID.ToString(), *Location, *Reference.ToString())));
		}
	};
	const auto CheckKey = [&](const FStoryFactKey& Key, const FString& Location)
	{
		CheckReference(Key.SourceAsset, Location + TEXT(" SourceAsset"));
		CheckReference(Key.SubjectAsset, Location + TEXT(" SubjectAsset"));
		UClass* ExpectedClass = nullptr;
		switch (Key.Type)
		{
		case EStoryFactType::LetterState: ExpectedClass = ULetterDefinition::StaticClass(); break;
		case EStoryFactType::DialogueChoice:
		case EStoryFactType::DialogueResult: ExpectedClass = UDialogueDefinition::StaticClass(); break;
		case EStoryFactType::ClueCollected: ExpectedClass = UClueDefinition::StaticClass(); break;
		case EStoryFactType::CommissionState:
		case EStoryFactType::CommissionOutcome:
		case EStoryFactType::ItemDelivered: ExpectedClass = UCommissionDefinition::StaticClass(); break;
		case EStoryFactType::NPCState:
		case EStoryFactType::NPCTrust: ExpectedClass = UNPCDefinition::StaticClass(); break;
		case EStoryFactType::WritingOption:
		case EStoryFactType::WritingCredibility:
		case EStoryFactType::WritingStance: ExpectedClass = UDayDefinition::StaticClass(); break;
		case EStoryFactType::NodeCompleted:
		case EStoryFactType::EpisodeExit: ExpectedClass = UStoryEpisodeDefinition::StaticClass(); break;
		default: break;
		}
		UObject* Source = Key.SourceAsset.LoadSynchronous();
		if (ExpectedClass && (!Source || !Source->IsA(ExpectedClass)))
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Episode '%s' %s SourceAsset: fact type requires %s."),
				*Episode.EpisodeID.ToString(), *Location, *ExpectedClass->GetName())));
		}
	};
	const auto CheckConditions = [&](const TArray<FNarrativeConditionSet>& Sets, const FString& Location)
	{
		for (int32 S = 0; S < Sets.Num(); ++S)
			for (int32 C = 0; C < Sets[S].AllConditions.Num(); ++C)
				CheckKey(Sets[S].AllConditions[C].Key, FString::Printf(TEXT("%s group[%d] condition[%d]"), *Location, S, C));
	};
	const auto CheckEffects = [&](const TArray<FNarrativeEffect>& Effects, const FString& Location)
	{
		for (int32 I = 0; I < Effects.Num(); ++I)
			CheckKey(Effects[I].Key, FString::Printf(TEXT("%s effect[%d]"), *Location, I));
	};
	for (const FNarrativeNodeDefinition& Node : Episode.Nodes)
	{
		const FString Location = FString::Printf(TEXT("Node '%s'"), *Node.NodeID.ToString());
		CheckReference(Node.Action.ContentAsset, Location + TEXT(" Action.ContentAsset"));
		CheckReference(Node.Action.TargetAsset, Location + TEXT(" Action.TargetAsset"));
		CheckConditions(Node.EntryConditionAlternatives, Location + TEXT(" entry"));
		CheckEffects(Node.EntryEffects, Location + TEXT(" entry"));
		CheckEffects(Node.CompletionEffects, Location + TEXT(" completion"));
		for (const FNarrativeTransitionDefinition& Transition : Node.Transitions)
			CheckConditions(Transition.ConditionAlternatives, Location + TEXT(" transition '") + Transition.TransitionID.ToString() + TEXT("'"));
	}
	for (const FNarrativeTriggerDefinition& Trigger : Episode.Triggers)
	{
		const FString Location = TEXT("Trigger '") + Trigger.RuleID.ToString() + TEXT("'");
		CheckKey(Trigger.EventKey, Location + TEXT(" EventKey"));
		CheckConditions(Trigger.ConditionAlternatives, Location);
		CheckEffects(Trigger.Effects, Location);
	}
	for (const FNarrativeEpisodeExitDefinition& Exit : Episode.Exits)
	{
		const FString Location = TEXT("Exit '") + Exit.ExitID.ToString() + TEXT("'");
		CheckConditions(Exit.ConditionAlternatives, Location);
		CheckEffects(Exit.Effects, Location);
	}
}
