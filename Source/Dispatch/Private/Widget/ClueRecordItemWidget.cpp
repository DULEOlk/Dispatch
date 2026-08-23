#include "Widget/ClueRecordItemWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Widget/PlayerNotebookWidget.h"

void UClueRecordItemWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (Button_Clue)
	{
		Button_Clue->OnClicked.RemoveDynamic(this, &ThisClass::HandleClueClicked);
		Button_Clue->OnClicked.AddDynamic(this, &ThisClass::HandleClueClicked);
	}
	SetClueSelected(false);
}

void UClueRecordItemWidget::NativeDestruct()
{
	if (Button_Clue)
	{
		Button_Clue->OnClicked.RemoveDynamic(this, &ThisClass::HandleClueClicked);
	}
	NotebookOwner = nullptr;
	Super::NativeDestruct();
}

void UClueRecordItemWidget::ConfigureClueRecord(
	const FCollectedClueRecord& InRecord,
	const FClueDefinitionRow& InDefinition,
	const bool bInInteractive)
{
	Record = InRecord;
	Definition = InDefinition;
	if (Text_ClueTitle)
	{
		Text_ClueTitle->SetText(Definition.Title);
	}
	if (Text_ClueDescription)
	{
		Text_ClueDescription->SetText(Definition.Description);
	}
	SetClueSelected(false);
	SetClueInteractive(bInInteractive);
}

void UClueRecordItemWidget::SetClueSelected(const bool bSelected)
{
	bClueSelected = bSelected;
	if (Image_Selected)
	{
		Image_Selected->SetVisibility(
			bClueSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void UClueRecordItemWidget::SetClueInteractive(const bool bInteractive)
{
	bClueInteractive = bInteractive;
	if (Button_Clue)
	{
		Button_Clue->SetIsEnabled(bClueInteractive);
	}
}

void UClueRecordItemWidget::HandleClueClicked()
{
	if (bClueInteractive && NotebookOwner)
	{
		NotebookOwner->SelectClue(Record.ClueID);
	}
}
