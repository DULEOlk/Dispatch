#include "Story/Narrative/NarrativeRuleEvaluator.h"

namespace
{
bool MatchesComparison(
	const ENarrativeComparison Comparison,
	const FStoryFactValue& ActualValue,
	const FStoryFactValue& ExpectedValue)
{
	switch (Comparison)
	{
	case ENarrativeComparison::BoolEquals:
		return ActualValue.ValueType == EStoryFactValueType::Boolean
			&& ExpectedValue.ValueType == EStoryFactValueType::Boolean
			&& ActualValue.BoolValue == ExpectedValue.BoolValue;
	case ENarrativeComparison::NameEquals:
		return ActualValue.ValueType == EStoryFactValueType::Name
			&& ExpectedValue.ValueType == EStoryFactValueType::Name
			&& ActualValue.NameValue == ExpectedValue.NameValue;
	case ENarrativeComparison::IntegerEquals:
		return ActualValue.ValueType == EStoryFactValueType::Integer
			&& ExpectedValue.ValueType == EStoryFactValueType::Integer
			&& ActualValue.IntegerValue == ExpectedValue.IntegerValue;
	case ENarrativeComparison::IntegerGreater:
		return ActualValue.ValueType == EStoryFactValueType::Integer
			&& ExpectedValue.ValueType == EStoryFactValueType::Integer
			&& ActualValue.IntegerValue > ExpectedValue.IntegerValue;
	case ENarrativeComparison::IntegerGreaterOrEqual:
		return ActualValue.ValueType == EStoryFactValueType::Integer
			&& ExpectedValue.ValueType == EStoryFactValueType::Integer
			&& ActualValue.IntegerValue >= ExpectedValue.IntegerValue;
	case ENarrativeComparison::IntegerLess:
		return ActualValue.ValueType == EStoryFactValueType::Integer
			&& ExpectedValue.ValueType == EStoryFactValueType::Integer
			&& ActualValue.IntegerValue < ExpectedValue.IntegerValue;
	case ENarrativeComparison::IntegerLessOrEqual:
		return ActualValue.ValueType == EStoryFactValueType::Integer
			&& ExpectedValue.ValueType == EStoryFactValueType::Integer
			&& ActualValue.IntegerValue <= ExpectedValue.IntegerValue;
	case ENarrativeComparison::Exists:
	case ENarrativeComparison::NotExists:
	default:
		return false;
	}
}

bool IsTransitionSatisfied(const FNarrativeTransitionDefinition& Transition, const FNarrativeFactLedger& Ledger)
{
	return Transition.ConditionAlternatives.IsEmpty()
		|| FNarrativeRuleEvaluator::MatchesAnySet(Transition.ConditionAlternatives, Ledger);
}
}

bool FNarrativeRuleEvaluator::ValidateCondition(const FNarrativeCondition& Condition, FText& OutError)
{
	if (!Condition.Key.IsValid())
	{
		OutError = FText::FromString(TEXT("Narrative condition has an invalid fact key."));
		return false;
	}

	EStoryFactValueType RequiredValueType = EStoryFactValueType::None;
	switch (Condition.Comparison)
	{
	case ENarrativeComparison::Exists:
	case ENarrativeComparison::NotExists:
		if (!IsKnownStoryFactValueType(Condition.ExpectedValue.ValueType))
		{
			OutError = FText::FromString(TEXT("Narrative existence condition has an unknown expected-value type."));
			return false;
		}
		OutError = FText::GetEmpty();
		return true;
	case ENarrativeComparison::BoolEquals:
		RequiredValueType = EStoryFactValueType::Boolean;
		break;
	case ENarrativeComparison::NameEquals:
		RequiredValueType = EStoryFactValueType::Name;
		break;
	case ENarrativeComparison::IntegerEquals:
	case ENarrativeComparison::IntegerGreater:
	case ENarrativeComparison::IntegerGreaterOrEqual:
	case ENarrativeComparison::IntegerLess:
	case ENarrativeComparison::IntegerLessOrEqual:
		RequiredValueType = EStoryFactValueType::Integer;
		break;
	default:
		OutError = FText::FromString(TEXT("Narrative condition has an unknown comparison."));
		return false;
	}

	if (Condition.ExpectedValue.ValueType != RequiredValueType)
	{
		OutError = FText::FromString(TEXT("Narrative condition expected-value type does not match its comparison."));
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}

bool FNarrativeRuleEvaluator::ValidateEffect(const FNarrativeEffect& Effect, FText& OutError)
{
	if (!Effect.Key.IsValid())
	{
		OutError = FText::FromString(TEXT("Narrative effect has an invalid fact key."));
		return false;
	}
	if (IsRuntimeOwnedStoryFactType(Effect.Key.Type))
	{
		OutError = FText::FromString(TEXT("Narrative effect cannot author a runtime-owned fact type."));
		return false;
	}
	if (!Effect.Value.IsValid())
	{
		OutError = FText::FromString(TEXT("Narrative effect has an invalid or None fact value."));
		return false;
	}

	switch (Effect.EffectType)
	{
	case ENarrativeEffectType::SetFact:
		break;
	case ENarrativeEffectType::AddIntegerFact:
		if (Effect.Value.ValueType != EStoryFactValueType::Integer)
		{
			OutError = FText::FromString(TEXT("AddIntegerFact requires an integer value."));
			return false;
		}
		break;
	default:
		OutError = FText::FromString(TEXT("Narrative effect has an unknown effect type."));
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}

bool FNarrativeRuleEvaluator::Matches(const FNarrativeCondition& Condition, const FNarrativeFactLedger& Ledger)
{
	FText ValidationError;
	if (!ValidateCondition(Condition, ValidationError))
	{
		return false;
	}

	const bool bHasFact = Ledger.HasFact(Condition.Key);
	bool bMatches = false;

	switch (Condition.Comparison)
	{
	case ENarrativeComparison::Exists:
		bMatches = bHasFact;
		break;
	case ENarrativeComparison::NotExists:
		bMatches = !bHasFact;
		break;
	default:
		// Missing and ill-typed values are unknown. Inversion must not turn them into evidence.
		if (!bHasFact) return false;
		if (bHasFact)
		{
			FStoryFactRecord Record;
			if (Ledger.TryGetLatestFact(Condition.Key, Record))
			{
				if (Record.Value.ValueType != Condition.ExpectedValue.ValueType) return false;
				bMatches = MatchesComparison(Condition.Comparison, Record.Value, Condition.ExpectedValue);
			}
		}
		break;
	}

	return Condition.bInvert ? !bMatches : bMatches;
}

bool FNarrativeRuleEvaluator::MatchesAnySet(const TArray<FNarrativeConditionSet>& Alternatives, const FNarrativeFactLedger& Ledger)
{
	for (const FNarrativeConditionSet& ConditionSet : Alternatives)
	{
		const bool bAllConditionsMatch = ConditionSet.AllConditions.FindByPredicate(
			[&Ledger](const FNarrativeCondition& Condition)
			{
				return !Matches(Condition, Ledger);
			}) == nullptr;
		if (bAllConditionsMatch)
		{
			return true;
		}
	}

	return false;
}

bool FNarrativeRuleEvaluator::ApplyEffects(
	const TArray<FNarrativeEffect>& Effects,
	const int32 DayNumber,
	const FName EpisodeID,
	const FName NodeID,
	FNarrativeFactLedger& Ledger)
{
	FText ValidationError;
	for (const FNarrativeEffect& Effect : Effects)
	{
		if (!ValidateEffect(Effect, ValidationError))
		{
			return false;
		}
	}

	FNarrativeFactLedger StagedLedger = Ledger;
	for (const FNarrativeEffect& Effect : Effects)
	{
		FStoryFactRecord Record;
		Record.Key = Effect.Key;
		Record.Value = Effect.Value;
		Record.DayNumber = DayNumber;
		Record.SourceEpisodeID = EpisodeID;
		Record.SourceNodeID = NodeID;

		if (Effect.EffectType == ENarrativeEffectType::AddIntegerFact)
		{
			FStoryFactRecord ExistingRecord;
			if (StagedLedger.TryGetLatestFact(Effect.Key, ExistingRecord))
			{
				if (ExistingRecord.Value.ValueType != EStoryFactValueType::Integer)
				{
					return false;
				}
				const int64 Sum = static_cast<int64>(ExistingRecord.Value.IntegerValue) + Effect.Value.IntegerValue;
				if (Sum < MIN_int32 || Sum > MAX_int32) return false;
				Record.Value = FStoryFactValue::MakeInteger(static_cast<int32>(Sum));
			}
		}

		StagedLedger.RecordFact(Record);
	}

	Ledger = MoveTemp(StagedLedger);
	return true;
}

const FNarrativeTransitionDefinition* FNarrativeRuleEvaluator::SelectTransition(
	const TArray<FNarrativeTransitionDefinition>& Transitions,
	const FNarrativeFactLedger& Ledger)
{
	const FNarrativeTransitionDefinition* BestMatch = nullptr;
	const FNarrativeTransitionDefinition* DefaultTransition = nullptr;
	bool bHasMultipleDefaults = false;

	for (const FNarrativeTransitionDefinition& Transition : Transitions)
	{
		if (Transition.bDefault)
		{
			if (DefaultTransition != nullptr)
			{
				bHasMultipleDefaults = true;
				continue;
			}
			DefaultTransition = &Transition;
			continue;
		}

		if (IsTransitionSatisfied(Transition, Ledger)
			&& (BestMatch == nullptr || Transition.Priority > BestMatch->Priority))
		{
			BestMatch = &Transition;
		}
	}

	if (BestMatch != nullptr)
	{
		return BestMatch;
	}

	return bHasMultipleDefaults ? nullptr : DefaultTransition;
}
