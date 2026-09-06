#include "Widget/CommissionCardWidgetBase.h"

#include "Commission/CommissionDefinition.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Animation/WidgetAnimation.h"

void UCommissionCardWidgetBase::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	if (IsValid(CommissionDefinition) && CommissionIndex >= 0)
	{
		OnCommissionCardHoveredNative.Broadcast(this, true);
	}
	if (Anim_Hover && IsValid(CommissionDefinition))
	{
		PlayAnimationForward(Anim_Hover);
	}
}

void UCommissionCardWidgetBase::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	OnCommissionCardHoveredNative.Broadcast(this, false);
	if (Anim_Hover)
	{
		PlayAnimationReverse(Anim_Hover);
	}
}

void UCommissionCardWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();
	BindSelectionButton();
	RefreshBoundWidgets();
}

void UCommissionCardWidgetBase::NativeDestruct()
{
	OnCommissionCardHoveredNative.Broadcast(this, false);
	SetCardDimmed(false, true);
	if (Anim_Hover)
	{
		StopAnimation(Anim_Hover);
	}
	if (Button_Select)
	{
		Button_Select->OnClicked.RemoveAll(this);
	}
	Super::NativeDestruct();
}

bool UCommissionCardWidgetBase::InitializeCommissionCard(
	UCommissionDefinition* InDefinition,
	const int32 InIndex)
{
	BindSelectionButton();
	OnCommissionCardHoveredNative.Broadcast(this, false);
	SetCardDimmed(false, true);
	CommissionDefinition = IsValid(InDefinition) && !InDefinition->CommissionID.IsNone()
		? InDefinition
		: nullptr;
	CommissionIndex = CommissionDefinition ? InIndex : INDEX_NONE;
	CommissionTitle = CommissionDefinition
		? CommissionDefinition->Display.QuestTitle
		: FText::GetEmpty();
	CommissionSummary = CommissionDefinition
		? CommissionDefinition->Display.QuestSummary
		: FText::GetEmpty();
	CommissionImage = CommissionDefinition
		? CommissionDefinition->Display.QuestDetailImage.LoadSynchronous()
		: nullptr;
	RefreshBoundWidgets();
	OnCommissionCardUpdated();
	return CommissionDefinition != nullptr && CommissionIndex >= 0;
}
void UCommissionCardWidgetBase::BindSelectionButton()
{
	if (Button_Select)
	{
		Button_Select->OnClicked.RemoveAll(this);
		Button_Select->OnClicked.AddDynamic(
			this,
			&UCommissionCardWidgetBase::HandleSelectClicked);
	}
}

bool UCommissionCardWidgetBase::RequestSelection()
{
	if (!IsValid(CommissionDefinition) || CommissionIndex < 0)
	{
		return false;
	}

	OnCommissionCardSelectedNative.Broadcast(CommissionIndex);
	OnCommissionCardSelected();
	return true;
}

void UCommissionCardWidgetBase::RefreshBoundWidgets()
{
	if (Text_Title)
	{
		Text_Title->SetText(CommissionTitle);
	}
	if (Text_Summary)
	{
		Text_Summary->SetText(CommissionSummary);
	}
	if (Image_Commission)
	{
		Image_Commission->SetBrushFromTexture(CommissionImage);
		Image_Commission->SetVisibility(CommissionImage ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Button_Select)
	{
		Button_Select->SetIsEnabled(IsValid(CommissionDefinition) && CommissionIndex >= 0);
	}
}

void UCommissionCardWidgetBase::HandleSelectClicked()
{
	RequestSelection();
}

void UCommissionCardWidgetBase::SetCardDimmed(bool bDimmed, bool bInstant)
{
	if (bIsDimmed == bDimmed && !bInstant) return;
	bIsDimmed = bDimmed;
	if (Anim_Dim)
	{
		if (bInstant)
		{
			StopAnimation(Anim_Dim);
			// Evaluate the requested endpoint without leaving a running transition.
			PlayAnimation(Anim_Dim, bDimmed ? Anim_Dim->GetEndTime() : 0.f);
			PauseAnimation(Anim_Dim);
		}
		else if (bDimmed) PlayAnimationForward(Anim_Dim);
		else PlayAnimationReverse(Anim_Dim);
	}
	OnCardDimmedChanged(bDimmed, bInstant);
}
