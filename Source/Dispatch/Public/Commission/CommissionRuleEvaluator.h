#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"

class DISPATCH_API FCommissionRuleEvaluator
{
public:
	static bool ValidateRuleSet(FName CommissionID, FName RuleSetID, const FCommissionRuleSetRow& RuleSet, FString& OutError);
	static bool Evaluate(const FCommissionRuleSetRow& RuleSet, const FCommissionEvaluationContext& Context, FCommissionEvaluation& OutEvaluation, FString& OutError);
	static bool Matches(const FCommissionBranchConditions& Conditions, const FCommissionEvaluationContext& Context);
	static bool HasAnyConditions(const FCommissionBranchConditions& Conditions);
};

