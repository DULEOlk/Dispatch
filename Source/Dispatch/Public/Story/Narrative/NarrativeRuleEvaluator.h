#pragma once

#include "CoreMinimal.h"
#include "Story/Narrative/NarrativeFactLedger.h"

class DISPATCH_API FNarrativeRuleEvaluator
{
public:
	static bool ValidateCondition(const FNarrativeCondition& Condition, FText& OutError);
	static bool ValidateEffect(const FNarrativeEffect& Effect, FText& OutError);
	static bool Matches(const FNarrativeCondition& Condition, const FNarrativeFactLedger& Ledger);
	static bool MatchesAnySet(const TArray<FNarrativeConditionSet>& Alternatives, const FNarrativeFactLedger& Ledger);
	static bool ApplyEffects(const TArray<FNarrativeEffect>& Effects, int32 DayNumber, FName EpisodeID, FName NodeID, FNarrativeFactLedger& Ledger);
	static const FNarrativeTransitionDefinition* SelectTransition(const TArray<FNarrativeTransitionDefinition>& Transitions, const FNarrativeFactLedger& Ledger);
};
