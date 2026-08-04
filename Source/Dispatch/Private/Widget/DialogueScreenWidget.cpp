#include "Widget/DialogueScreenWidget.h"

#include "Components/Button.h"
#include "Components/ListView.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "NPC/NPCInteractionTypes.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Widget/DialogueOptionViewModel.h"

void UDialogueScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameInstance* GI = GetGameInstance())
	{
		BoundSubsystem = GI->GetSubsystem<UDialogueSubsystem>();
	}

	BindToDialogueSubsystem();

	if (List_Options)
	{
		List_Options->OnItemClicked().AddUObject(this, &UDialogueScreenWidget::OnOptionClicked);
	}
	if (Button_Continue)
	{
		Button_Continue->OnClicked.AddDynamic(this, &UDialogueScreenWidget::OnContinueClicked);
	}
	if (Button_Close)
	{
		Button_Close->OnClicked.AddDynamic(this, &UDialogueScreenWidget::OnCloseClicked);
	}

	SynchronizeFromSubsystem();
}

void UDialogueScreenWidget::NativeDestruct()
{
	if (List_Options)
	{
		List_Options->OnItemClicked().RemoveAll(this);
	}
	if (Button_Continue)
	{
		Button_Continue->OnClicked.RemoveAll(this);
	}
	if (Button_Close)
	{
		Button_Close->OnClicked.RemoveAll(this);
	}
	UnbindFromDialogueSubsystem();
	Super::NativeDestruct();
}

FReply UDialogueScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		if (BoundSubsystem && BoundSubsystem->IsDialogueActive())
		{
			OnContinueClicked();
			return FReply::Handled();
		}
	}
	else if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
	{
		if (BoundSubsystem && BoundSubsystem->IsDialogueSessionActive())
		{
			// Story sessions intentionally consume the key without closing. Player
			// interaction sessions remain dismissible.
			BoundSubsystem->RequestCloseDialogueSession();
			return FReply::Handled();
		}
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UDialogueScreenWidget::SynchronizeFromSubsystem()
{
	RefreshCloseButtonVisibility();

	if (!BoundSubsystem || !BoundSubsystem->IsDialogueSessionActive())
	{
		HideDialogue();
		return;
	}

	if (BoundSubsystem->IsDialogueActive())
	{
		if (const FDialogueNodeRow* Node = BoundSubsystem->GetCurrentNode())
		{
			OnDialogueNodeStarted(BoundSubsystem->GetCurrentNodeID(), *Node);
			return;
		}
	}

	if (BoundSubsystem->GetSessionMode() == EDialogueSessionMode::PlayerInteraction)
	{
		OnInteractionMenuChanged();
		return;
	}

	HideDialogue();
}

void UDialogueScreenWidget::ShowLine(const FText& SpeakerName, const FText& Line)
{
	RefreshCloseButtonVisibility();

	if (Text_SpeakerName)
	{
		Text_SpeakerName->SetText(SpeakerName);
	}
	if (Text_Dialogue)
	{
		Text_Dialogue->SetText(Line);
	}
	if (List_Options)
	{
		List_Options->ClearListItems();
		List_Options->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (Panel_Continue)
	{
		Panel_Continue->SetVisibility(ESlateVisibility::Visible);
	}

	SetVisibility(ESlateVisibility::Visible);
}

void UDialogueScreenWidget::ShowInteractionMenu(const TArray<FNPCInteractionOption>& Options)
{
	RefreshCloseButtonVisibility();

	TArray<TObjectPtr<UDialogueOptionViewModel>> ViewModels;
	ViewModels.Reserve(Options.Num());

	for (const FNPCInteractionOption& Opt : Options)
	{
		UDialogueOptionViewModel* VM = NewObject<UDialogueOptionViewModel>(this);
		VM->SetFromInteractionOption(Opt);
		ViewModels.Add(VM);
	}

	PopulateOptionList(ViewModels);

	if (Text_SpeakerName)
	{
		Text_SpeakerName->SetText(FText::GetEmpty());
	}
	if (Text_Dialogue)
	{
		Text_Dialogue->SetText(FText::GetEmpty());
	}
	if (Panel_Continue)
	{
		Panel_Continue->SetVisibility(ESlateVisibility::Collapsed);
	}

	SetVisibility(ESlateVisibility::Visible);
}

void UDialogueScreenWidget::ShowDialogueChoices(const TArray<FDialogueChoiceOption>& Choices)
{
	RefreshCloseButtonVisibility();

	TArray<TObjectPtr<UDialogueOptionViewModel>> ViewModels;
	ViewModels.Reserve(Choices.Num());

	for (const FDialogueChoiceOption& Choice : Choices)
	{
		UDialogueOptionViewModel* VM = NewObject<UDialogueOptionViewModel>(this);
		VM->SetFromDialogueChoice(Choice);
		ViewModels.Add(VM);
	}

	PopulateOptionList(ViewModels);

	if (Panel_Continue)
	{
		Panel_Continue->SetVisibility(ESlateVisibility::Collapsed);
	}

	SetVisibility(ESlateVisibility::Visible);
}

void UDialogueScreenWidget::HideDialogue()
{
	if (List_Options)
	{
		List_Options->ClearListItems();
	}

	SetVisibility(ESlateVisibility::Collapsed);
}

void UDialogueScreenWidget::OnOptionClicked(UObject* Item)
{
	if (!BoundSubsystem)
	{
		return;
	}

	UDialogueOptionViewModel* VM = Cast<UDialogueOptionViewModel>(Item);
	if (!VM)
	{
		return;
	}

	if (VM->bIsDialogueChoice)
	{
		BoundSubsystem->SelectDialogueChoice(VM->OptionID);
	}
	else
	{
		BoundSubsystem->SelectInteractionOption(VM->OptionID);
	}
}

void UDialogueScreenWidget::OnContinueClicked()
{
	if (BoundSubsystem)
	{
		BoundSubsystem->ContinueDialogue();
	}
}

void UDialogueScreenWidget::OnCloseClicked()
{
	if (BoundSubsystem)
	{
		BoundSubsystem->RequestCloseDialogueSession();
	}
}

bool UDialogueScreenWidget::ShouldDisplayCloseButton(const UDialogueSubsystem* DialogueSubsystem)
{
	return DialogueSubsystem
		&& DialogueSubsystem->CanPlayerCloseCurrentSession()
		&& DialogueSubsystem->IsDialogueActive();
}

void UDialogueScreenWidget::RefreshCloseButtonVisibility()
{
	if (Button_Close)
	{
		Button_Close->SetVisibility(
			ShouldDisplayCloseButton(BoundSubsystem)
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
	}
}

void UDialogueScreenWidget::BindToDialogueSubsystem()
{
	if (!BoundSubsystem)
	{
		return;
	}

	NodeStartedHandle = BoundSubsystem->OnDialogueNodeStartedNative.AddUObject(
		this, &UDialogueScreenWidget::OnDialogueNodeStarted);
	DialogueEndedHandle = BoundSubsystem->OnDialogueEndedWithIDNative.AddUObject(
		this, &UDialogueScreenWidget::OnDialogueEnded);
	InteractionMenuHandle = BoundSubsystem->OnInteractionMenuChanged.AddUObject(
		this, &UDialogueScreenWidget::OnInteractionMenuChanged);
}

void UDialogueScreenWidget::UnbindFromDialogueSubsystem()
{
	if (!BoundSubsystem)
	{
		return;
	}

	BoundSubsystem->OnDialogueNodeStartedNative.Remove(NodeStartedHandle);
	BoundSubsystem->OnDialogueEndedWithIDNative.Remove(DialogueEndedHandle);
	BoundSubsystem->OnInteractionMenuChanged.Remove(InteractionMenuHandle);
	NodeStartedHandle.Reset();
	DialogueEndedHandle.Reset();
	InteractionMenuHandle.Reset();
	BoundSubsystem = nullptr;
}

void UDialogueScreenWidget::OnDialogueNodeStarted(const FName NodeID, const FDialogueNodeRow& Node)
{
	if (!BoundSubsystem)
	{
		return;
	}

	switch (Node.NodeType)
	{
	case EDialogueNodeType::LineNode:
	case EDialogueNodeType::ClueNode:
		ShowLine(Node.SpeakerName, Node.LineText);
		break;

	case EDialogueNodeType::ChoiceNode:
	{
		const TArray<FDialogueChoiceOption> Choices = BoundSubsystem->GetAvailableChoices();
		ShowDialogueChoices(Choices);
		break;
	}

	case EDialogueNodeType::ExitNode:
		ShowLine(Node.SpeakerName, Node.LineText);
		break;

	default:
		break;
	}
}

void UDialogueScreenWidget::OnDialogueEnded(const FName DialogueTreeID)
{
	if (!BoundSubsystem)
	{
		return;
	}

	if (!BoundSubsystem->IsDialogueSessionActive())
	{
		HideDialogue();
	}
	else
	{
		SynchronizeFromSubsystem();
	}
}

void UDialogueScreenWidget::OnInteractionMenuChanged()
{
	if (!BoundSubsystem)
	{
		return;
	}

	if (BoundSubsystem->GetSessionMode() == EDialogueSessionMode::PlayerInteraction)
	{
		if (BoundSubsystem->IsDialogueActive())
		{
			// In a dialogue tree started from an interaction — don't show menu
			return;
		}

		const TArray<FNPCInteractionOption> Options = BoundSubsystem->GetAvailableInteractionOptions();
		if (Options.Num() > 0)
		{
			ShowInteractionMenu(Options);
		}
		else
		{
			HideDialogue();
		}
	}
}

void UDialogueScreenWidget::PopulateOptionList(const TArray<TObjectPtr<UDialogueOptionViewModel>>& ViewModels)
{
	if (!List_Options)
	{
		return;
	}

	List_Options->ClearListItems();

	for (UDialogueOptionViewModel* VM : ViewModels)
	{
		if (IsValid(VM))
		{
			List_Options->AddItem(VM);
		}
	}

	List_Options->SetVisibility(ViewModels.Num() > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}
