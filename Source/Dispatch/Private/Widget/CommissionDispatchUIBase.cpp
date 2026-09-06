#include "Widget/CommissionDispatchUIBase.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UCommissionDispatchUIBase::ApplyPresentation(const FCommissionDispatchPresentation& InPresentation)
{
	Presentation = InPresentation;
	bHasPresentation = true;
	RefreshPresentation();
}

void UCommissionDispatchUIBase::NativePreConstruct()
{
	Super::NativePreConstruct();
	RefreshPresentation();
}

void UCommissionDispatchUIBase::RefreshPresentation()
{
	// Keep the artist's preview content until a caller explicitly supplies data.
	if (!bHasPresentation) return;
	if (Text_CommissionTitle) Text_CommissionTitle->SetText(Presentation.CommissionTitle);
	if (Text_CommissionDescription) Text_CommissionDescription->SetText(Presentation.CommissionDescription);
	if (Text_SpecialRequirements) Text_SpecialRequirements->SetText(Presentation.SpecialRequirements);
	if (Text_NPCName) Text_NPCName->SetText(Presentation.NPCName);
	if (Text_NPCDescription) Text_NPCDescription->SetText(Presentation.NPCDescription);
	if (Text_NPCStatus) Text_NPCStatus->SetText(Presentation.NPCStatus);
	if (Text_NPCReaction) Text_NPCReaction->SetText(Presentation.NPCReaction);
	if (Image_Commission) Image_Commission->SetBrushFromTexture(Presentation.CommissionImage, false);
	if (Image_NPCPortrait) Image_NPCPortrait->SetBrushFromTexture(Presentation.NPCPortrait, false);
}
