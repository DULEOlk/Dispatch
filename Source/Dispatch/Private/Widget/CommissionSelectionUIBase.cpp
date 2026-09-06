#include "Widget/CommissionSelectionUIBase.h"

#include "Commission/CommissionDefinition.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Widget/CommissionCardWidgetBase.h"

void UCommissionSelectionUIBase::NativeConstruct()
{
	Super::NativeConstruct();
	RebuildCards();
}

void UCommissionSelectionUIBase::NativeDestruct()
{
	ClearCards();
	Super::NativeDestruct();
}

bool UCommissionSelectionUIBase::InitializeCommissionSelection(
	const TArray<UCommissionDefinition*>& InCommissions)
{
	AvailableCommissions.Reset();
	SelectedCommission = nullptr;
	SelectedCommissionIndex = INDEX_NONE;

	for (UCommissionDefinition* Definition : InCommissions)
	{
		if (!IsValid(Definition) || Definition->CommissionID.IsNone())
		{
			continue;
		}
		AvailableCommissions.Add(Definition);
		if (AvailableCommissions.Num() == MaximumVisibleCommissions)
		{
			break;
		}
	}

	RebuildCards();
	OnCommissionChoicesUpdated();
	return !AvailableCommissions.IsEmpty();
}

void UCommissionSelectionUIBase::RebuildCards()
{
	ClearCards();
	if (!Box_CommissionCards || !WidgetTree || !CardWidgetClass)
	{
		return;
	}

	for (int32 Index = 0; Index < AvailableCommissions.Num(); ++Index)
	{
		const FName CardName(*FString::Printf(TEXT("Card_Commission%d"), Index));
		UCommissionCardWidgetBase* Card =
			WidgetTree->ConstructWidget<UCommissionCardWidgetBase>(CardWidgetClass, CardName);
		if (!Card)
		{
			continue;
		}

		UHorizontalBoxSlot* CardSlot = Box_CommissionCards->AddChildToHorizontalBox(Card);
		if (CardSlot)
		{
			CardSlot->SetPadding(FMargin(Index > 0 ? CardSpacing : 0.0f, 0.0f, 0.0f, 0.0f));
			CardSlot->SetHorizontalAlignment(HAlign_Center);
			CardSlot->SetVerticalAlignment(VAlign_Center);
		}
		Card->OnCommissionCardSelectedNative.AddUObject(
			this, &UCommissionSelectionUIBase::HandleCardSelected);
		Card->InitializeCommissionCard(AvailableCommissions[Index], Index);
		SpawnedCommissionCards.Add(Card);
		Card->OnCommissionCardHoveredNative.AddUObject(this, &UCommissionSelectionUIBase::HandleCardHovered);
	}
	RefreshCardDimming(true);
}

void UCommissionSelectionUIBase::ClearCards()
{
	HoveredCard.Reset();
	HoveredCommissionIndex = INDEX_NONE;
	for (UCommissionCardWidgetBase* Card : SpawnedCommissionCards)
	{
		if (Card)
		{
			Card->OnCommissionCardSelectedNative.RemoveAll(this);
			Card->OnCommissionCardHoveredNative.RemoveAll(this);
			Card->SetCardDimmed(false, true);
		}
	}
	SpawnedCommissionCards.Reset();
	if (Box_CommissionCards)
	{
		Box_CommissionCards->ClearChildren();
	}
}

bool UCommissionSelectionUIBase::SelectCommissionByIndex(const int32 InIndex)
{
	if (!AvailableCommissions.IsValidIndex(InIndex)
		|| !IsValid(AvailableCommissions[InIndex]))
	{
		return false;
	}

	SelectedCommissionIndex = InIndex;
	SelectedCommission = AvailableCommissions[InIndex];
	OnCommissionSelectedNative.Broadcast(SelectedCommission);
	OnCommissionSelected(SelectedCommission);
	return true;
}

void UCommissionSelectionUIBase::HandleCardSelected(const int32 InIndex)
{
	SelectCommissionByIndex(InIndex);
}

void UCommissionSelectionUIBase::HandleCardHovered(UCommissionCardWidgetBase* Card, bool bHovered)
{
	if (!IsValid(Card) || !SpawnedCommissionCards.Contains(Card)) return;
	if (bHovered)
	{
		if (!IsValid(Card->CommissionDefinition) || Card->CommissionIndex < 0) return;
		HoveredCard = Card;
		HoveredCommissionIndex = Card->CommissionIndex;
	}
	else
	{
		// A late leave from the previous card must not clear the new hover.
		if (HoveredCard.Get() != Card) return;
		HoveredCard.Reset();
		HoveredCommissionIndex = INDEX_NONE;
	}
	RefreshCardDimming();
}

void UCommissionSelectionUIBase::RefreshCardDimming(bool bInstant)
{
	for (UCommissionCardWidgetBase* Other : SpawnedCommissionCards)
	{
		if (IsValid(Other))
		{
			const bool bDimmed = HoveredCard.IsValid() ? Other != HoveredCard.Get() : bDimCardsWhenIdle;
			Other->SetCardDimmed(bDimmed, bInstant);
		}
	}
}
