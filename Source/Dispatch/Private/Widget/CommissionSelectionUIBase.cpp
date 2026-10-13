#include "Widget/CommissionSelectionUIBase.h"

#include "Commission/CommissionDefinition.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "WoodButtonHoverArtwork.h"

void UCommissionSelectionUIBase::NativeConstruct()
{
	Super::NativeConstruct();
	BindNavigationButtons();
	RebuildCards();
	RefreshProceedAvailability();
}

void UCommissionSelectionUIBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickNavigationHover(Button_ReturnFromSelection, ReturnFeedback, InDeltaTime);
	TickNavigationHover(Button_ViewDossier, DossierFeedback, InDeltaTime);
}

void UCommissionSelectionUIBase::BindNavigationButtons()
{
	if (Button_ViewDossier)
	{
		FButtonStyle Style = Button_ViewDossier->GetStyle();
		Style.Hovered.TintColor = Style.Normal.TintColor;
		Style.Pressed.TintColor = Style.Normal.TintColor;
		Style.PressedPadding = Style.NormalPadding;
		Button_ViewDossier->SetStyle(Style);
		Dispatch::WoodButton::UpdateHoverArtwork(this, Button_ViewDossier, 0.f);
		Button_ViewDossier->OnClicked.RemoveAll(this);
		Button_ViewDossier->OnClicked.AddDynamic(this, &UCommissionSelectionUIBase::HandleViewDossierClicked);
		Button_ViewDossier->OnHovered.RemoveAll(this);
		Button_ViewDossier->OnHovered.AddDynamic(this, &UCommissionSelectionUIBase::HandleDossierHovered);
		Button_ViewDossier->OnUnhovered.RemoveAll(this);
		Button_ViewDossier->OnUnhovered.AddDynamic(this, &UCommissionSelectionUIBase::HandleDossierUnhovered);
		Button_ViewDossier->OnPressed.RemoveAll(this);
		Button_ViewDossier->OnPressed.AddDynamic(this, &UCommissionSelectionUIBase::HandleDossierPressed);
		Button_ViewDossier->OnReleased.RemoveAll(this);
		Button_ViewDossier->OnReleased.AddDynamic(this, &UCommissionSelectionUIBase::HandleDossierReleased);
	}
	if (Button_ReturnFromSelection)
	{
		FButtonStyle Style = Button_ReturnFromSelection->GetStyle();
		Style.Hovered.TintColor = Style.Normal.TintColor;
		Style.Pressed.TintColor = Style.Normal.TintColor;
		Style.PressedPadding = Style.NormalPadding;
		Button_ReturnFromSelection->SetStyle(Style);
		Dispatch::WoodButton::UpdateHoverArtwork(this, Button_ReturnFromSelection, 0.f);
		Button_ReturnFromSelection->OnClicked.RemoveAll(this);
		Button_ReturnFromSelection->OnClicked.AddDynamic(this, &UCommissionSelectionUIBase::HandleReturnClicked);
		Button_ReturnFromSelection->OnHovered.RemoveAll(this);
		Button_ReturnFromSelection->OnHovered.AddDynamic(this, &UCommissionSelectionUIBase::HandleReturnHovered);
		Button_ReturnFromSelection->OnUnhovered.RemoveAll(this);
		Button_ReturnFromSelection->OnUnhovered.AddDynamic(this, &UCommissionSelectionUIBase::HandleReturnUnhovered);
		Button_ReturnFromSelection->OnPressed.RemoveAll(this);
		Button_ReturnFromSelection->OnPressed.AddDynamic(this, &UCommissionSelectionUIBase::HandleReturnPressed);
		Button_ReturnFromSelection->OnReleased.RemoveAll(this);
		Button_ReturnFromSelection->OnReleased.AddDynamic(this, &UCommissionSelectionUIBase::HandleReturnReleased);
	}
	if (Button_ViewArrow)
	{
		Button_ViewArrow->OnClicked.RemoveAll(this);
		Button_ViewArrow->OnClicked.AddDynamic(this, &UCommissionSelectionUIBase::HandleViewDossierClicked);
	}
	if (Button_ReturnArrow)
	{
		Button_ReturnArrow->OnClicked.RemoveAll(this);
		Button_ReturnArrow->OnClicked.AddDynamic(this, &UCommissionSelectionUIBase::HandleReturnClicked);
	}
}

void UCommissionSelectionUIBase::NativeDestruct()
{
	if (Button_ViewDossier)
	{
		Button_ViewDossier->OnClicked.RemoveAll(this);
		Button_ViewDossier->OnHovered.RemoveAll(this);
		Button_ViewDossier->OnUnhovered.RemoveAll(this);
		Button_ViewDossier->OnPressed.RemoveAll(this);
		Button_ViewDossier->OnReleased.RemoveAll(this);
	}
	if (Button_ReturnFromSelection)
	{
		Button_ReturnFromSelection->OnClicked.RemoveAll(this);
		Button_ReturnFromSelection->OnHovered.RemoveAll(this);
		Button_ReturnFromSelection->OnUnhovered.RemoveAll(this);
		Button_ReturnFromSelection->OnPressed.RemoveAll(this);
		Button_ReturnFromSelection->OnReleased.RemoveAll(this);
	}
	if (Button_ViewArrow) Button_ViewArrow->OnClicked.RemoveAll(this);
	if (Button_ReturnArrow) Button_ReturnArrow->OnClicked.RemoveAll(this);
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

	BindNavigationButtons();
	RebuildCards();
	RefreshProceedAvailability();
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
	Box_CommissionCards->SetRenderTranslation(FVector2D(CardRowOffsetX, 0.0f));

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
	RefreshProceedAvailability();
	return true;
}

bool UCommissionSelectionUIBase::RequestOpenSelectedCommission()
{
	if (!AvailableCommissions.IsValidIndex(SelectedCommissionIndex)
		|| !IsValid(SelectedCommission)
		|| AvailableCommissions[SelectedCommissionIndex] != SelectedCommission)
	{
		return false;
	}
	OnCommissionSelectedNative.Broadcast(SelectedCommission);
	OnCommissionSelected(SelectedCommission);
	return true;
}

void UCommissionSelectionUIBase::RequestReturnToEntry()
{
	OnSelectionReturnRequestedNative.Broadcast();
}

void UCommissionSelectionUIBase::RefreshProceedAvailability()
{
	if (Button_ViewDossier)
	{
		Button_ViewDossier->SetIsEnabled(
			AvailableCommissions.IsValidIndex(SelectedCommissionIndex)
			&& IsValid(SelectedCommission)
			&& AvailableCommissions[SelectedCommissionIndex] == SelectedCommission);
	}
	if (Button_ViewArrow)
	{
		Button_ViewArrow->SetIsEnabled(
			AvailableCommissions.IsValidIndex(SelectedCommissionIndex)
			&& IsValid(SelectedCommission)
			&& AvailableCommissions[SelectedCommissionIndex] == SelectedCommission);
	}
}

void UCommissionSelectionUIBase::HandleViewDossierClicked()
{
	RequestOpenSelectedCommission();
}

void UCommissionSelectionUIBase::HandleReturnClicked()
{
	RequestReturnToEntry();
}

void UCommissionSelectionUIBase::SetNavigationHover(UButton* Button, bool bHovered)
{
	if (!Button) return;
	if (Button == Button_ReturnFromSelection) ReturnFeedback.bHovered = bHovered;
	if (Button == Button_ViewDossier) DossierFeedback.bHovered = bHovered;
}

void UCommissionSelectionUIBase::TickNavigationHover(UButton* Button,
	FNavigationFeedback& Feedback, float DeltaTime)
{
	if (!Button) return;
	const bool bEnabled = Button->GetIsEnabled();
	const float HoverTarget = Feedback.bHovered && bEnabled ? 1.f : 0.f;
	const float PressTarget = Feedback.bPressed && bEnabled ? 1.f : 0.f;
	if (FMath::IsNearlyEqual(Feedback.HoverProgress, HoverTarget)
		&& FMath::IsNearlyEqual(Feedback.PressProgress, PressTarget)) return;
	Feedback.HoverProgress = FMath::FInterpConstantTo(Feedback.HoverProgress, HoverTarget, DeltaTime, 5.f);
	Feedback.PressProgress = FMath::FInterpConstantTo(Feedback.PressProgress, PressTarget, DeltaTime, 12.5f);
	const float Hover = FMath::InterpEaseInOut(0.f, 1.f, Feedback.HoverProgress, 2.f);
	const float Press = FMath::InterpEaseInOut(0.f, 1.f, Feedback.PressProgress, 2.f);
	const float Brightness = 1.f - .08f * Press;
	Button->SetRenderTransformPivot(FVector2D(.5f, .5f));
	Button->SetRenderScale(FVector2D(1.f, 1.f));
	Button->SetRenderTranslation(FVector2D(0.f, 1.5f * Press));
	Button->SetBackgroundColor(FLinearColor(Brightness, Brightness, Brightness, 1.f));
	Dispatch::WoodButton::UpdateHoverArtwork(this, Button, Hover * (1.f - Press));
}

void UCommissionSelectionUIBase::HandleReturnHovered()
{
	SetNavigationHover(Button_ReturnFromSelection, true);
}

void UCommissionSelectionUIBase::HandleReturnUnhovered()
{
	SetNavigationHover(Button_ReturnFromSelection, false);
}

void UCommissionSelectionUIBase::HandleDossierHovered()
{
	SetNavigationHover(Button_ViewDossier, true);
}

void UCommissionSelectionUIBase::HandleDossierUnhovered()
{
	SetNavigationHover(Button_ViewDossier, false);
}

void UCommissionSelectionUIBase::HandleReturnPressed()
{
	ReturnFeedback.bPressed = true;
}

void UCommissionSelectionUIBase::HandleReturnReleased()
{
	ReturnFeedback.bPressed = false;
}

void UCommissionSelectionUIBase::HandleDossierPressed()
{
	DossierFeedback.bPressed = true;
}

void UCommissionSelectionUIBase::HandleDossierReleased()
{
	DossierFeedback.bPressed = false;
}

void UCommissionSelectionUIBase::HandleCardSelected(const int32 InIndex)
{
	if (SelectCommissionByIndex(InIndex))
	{
		RequestOpenSelectedCommission();
	}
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
