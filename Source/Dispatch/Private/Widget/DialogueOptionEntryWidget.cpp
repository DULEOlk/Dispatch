#include "Widget/DialogueOptionEntryWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Quest/DialogueSubsystem.h"
#include "Widget/DialogueOptionViewModel.h"

void UDialogueOptionEntryWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

	CurrentViewModel = Cast<UDialogueOptionViewModel>(ListItemObject);
	if (!CurrentViewModel)
	{
		return;
	}

	if (Text_Option)
	{
		Text_Option->SetText(CurrentViewModel->OptionText);
	}

	if (Button_Option)
	{
		Button_Option->OnClicked.Clear();
		Button_Option->OnClicked.AddDynamic(this, &UDialogueOptionEntryWidget::OnOptionClicked);
	}
}

void UDialogueOptionEntryWidget::NativeOnEntryReleased()
{
	if (Button_Option)
	{
		Button_Option->OnClicked.RemoveAll(this);
	}

	CurrentViewModel = nullptr;
	IUserObjectListEntry::NativeOnEntryReleased();
}

void UDialogueOptionEntryWidget::OnOptionClicked()
{
	ActivateOption();
}

void UDialogueOptionEntryWidget::ActivateOption()
{
	if (!CurrentViewModel)
	{
		return;
	}

	UGameInstance* GI = GetGameInstance();
	UDialogueSubsystem* DialogueSubsystem = GI ? GI->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (!DialogueSubsystem)
	{
		return;
	}

	if (CurrentViewModel->bIsDialogueChoice)
	{
		DialogueSubsystem->SelectDialogueChoice(CurrentViewModel->OptionID);
	}
	else
	{
		DialogueSubsystem->SelectInteractionOption(CurrentViewModel->OptionID);
	}
}
