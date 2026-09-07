#include "Widget/CommissionDispatchUIBase.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Engine/Texture2D.h"

bool UCommissionDispatchUIBase::InitializeFromDefinitions(const UCommissionDefinition* Commission, const UNPCDefinition* NPC)
{
	if (!IsValid(Commission) || !IsValid(NPC)) return false;
	FCommissionDispatchPresentation Data;
	Data.CommissionTitle = Commission->Display.QuestTitle;
	Data.CommissionDescription = Commission->Display.QuestDescription.IsEmpty()
		? Commission->Display.QuestSummary : Commission->Display.QuestDescription;
	Data.CommissionImage = Commission->Display.QuestDetailImage.LoadSynchronous();
	Data.SpecialRequirements = Commission->SpecialRequirements;
	Data.NPCName = NPC->Profession.IsEmpty() ? NPC->DisplayName
		: FText::Format(NSLOCTEXT("Commission", "NPCNameProfession", "{0} · {1}"), NPC->DisplayName, NPC->Profession);
	Data.NPCPortrait = NPC->Portrait.LoadSynchronous();
	Data.NPCDescription = NPC->Description;
	Data.NPCStatus = NPC->DispatchStatusText;
	if (Data.NPCStatus.IsEmpty())
	{
		Data.NPCStatus = FText::Format(NSLOCTEXT("Commission", "NPCInitialState", "身体：{0}\n状态：{1}\n信任：{2}"),
			StaticEnum<ENPCBodyState>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialBodyState)),
			StaticEnum<ENPCCurrentState>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialCurrentState)),
			StaticEnum<ENPCTrustLevel>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialTrustLevel)));
	}
	Data.NPCReaction = Commission->DefaultPreviewReactionText;
	ApplyPresentation(Data);
	return true;
}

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
