#include "Widget/LetterWidgetBase.h"

#include "Characters/PlayerCharacter.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Items/Mailbox.h"
#include "Quest/LetterDefinition.h"

void ULetterWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Button_Close)
	{
		Button_Close->OnClicked.Clear();
		Button_Close->OnClicked.AddDynamic(this, &ThisClass::HandleCloseClicked);
	}
}

void ULetterWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshPresentation();
	ActivateLetterInputMode();
}

void ULetterWidgetBase::NativeDestruct()
{
	if (!bCloseCompleted) OnReadingFinishedNative.Broadcast(false);
	if (Button_Close)
	{
		Button_Close->OnClicked.RemoveDynamic(this, &ThisClass::HandleCloseClicked);
	}
	RestoreGameInputMode();
	Super::NativeDestruct();
}

bool ULetterWidgetBase::InitializeLetter(
	ULetterDefinition* InLetter,
	AMailbox* InSourceMailbox,
	APlayerCharacter* InReader)
{
	if (!IsValid(InLetter) || !InLetter->IsDefinitionValid())
	{
		return false;
	}

	APlayerCharacter* ResolvedReader = IsValid(InReader)
		? InReader
		: Cast<APlayerCharacter>(GetOwningPlayerPawn());
	if (IsValid(InSourceMailbox) && !IsValid(ResolvedReader))
	{
		return false;
	}
	if (IsValid(InSourceMailbox) && InSourceMailbox->CurrentLetter != InLetter)
	{
		return false;
	}

	LetterDefinition = InLetter;
	SourceMailbox = InSourceMailbox;
	Reader = ResolvedReader;
	bRequiresMailboxCompletion = IsValid(InSourceMailbox);
	bCloseCompleted = false;
	RefreshPresentation();
	return true;
}

bool ULetterWidgetBase::CloseLetter()
{
	if (bCloseCompleted || !IsValid(LetterDefinition))
	{
		return false;
	}

	if (bRequiresMailboxCompletion)
	{
		if (!IsValid(SourceMailbox)
			|| !IsValid(Reader)
			|| SourceMailbox->CurrentLetter != LetterDefinition
			|| !SourceMailbox->CompleteLetterReading(Reader))
		{
			return false;
		}
	}

	bCloseCompleted = true;
	OnReadingFinishedNative.Broadcast(true);
	RestoreGameInputMode();
	RemoveFromParent();
	return true;
}

void ULetterWidgetBase::SetReturnWidget(UUserWidget* InReturnWidget)
{
	ReturnWidget = IsValid(InReturnWidget) && InReturnWidget != this
		? InReturnWidget
		: nullptr;
}

FText ULetterWidgetBase::BuildLetterBody(const ULetterDefinition* Letter)
{
	if (!IsValid(Letter))
	{
		return FText::GetEmpty();
	}

	TArray<FString> Paragraphs;
	for (const FLetterContentSegment& Segment : Letter->ContentSegments)
	{
		if (!Segment.Text.IsEmpty())
		{
			Paragraphs.Add(Segment.Text.ToString());
		}
	}

	return Paragraphs.IsEmpty()
		? Letter->InventorySummary
		: FText::FromString(FString::Join(Paragraphs, TEXT("\n\n")));
}

void ULetterWidgetBase::HandleCloseClicked()
{
	CloseLetter();
}

void ULetterWidgetBase::RefreshPresentation()
{
	if (Text_Name)
	{
		Text_Name->SetText(IsValid(LetterDefinition)
			? LetterDefinition->Title
			: FText::GetEmpty());
	}
	if (Text_Description)
	{
		Text_Description->SetText(BuildLetterBody(LetterDefinition));
	}
}

void ULetterWidgetBase::ActivateLetterInputMode()
{
	APlayerController* PlayerController = GetOwningPlayer();
	if (!PlayerController)
	{
		return;
	}

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(TakeWidget());
	PlayerController->SetInputMode(InputMode);
	PlayerController->bShowMouseCursor = true;
	bOwnsInputMode = true;
}

bool ULetterWidgetBase::IsReturnWidgetActive() const
{
	return IsValid(ReturnWidget) && ReturnWidget->IsInViewport();
}

void ULetterWidgetBase::RestoreGameInputMode()
{
	if (!bOwnsInputMode)
	{
		return;
	}

	if (APlayerController* PlayerController = GetOwningPlayer())
	{
		if (IsReturnWidgetActive())
		{
			FInputModeGameAndUI InputMode;
			InputMode.SetWidgetToFocus(ReturnWidget->TakeWidget());
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			InputMode.SetHideCursorDuringCapture(false);
			PlayerController->SetInputMode(InputMode);
			PlayerController->bShowMouseCursor = true;
		}
		else
		{
			PlayerController->SetInputMode(FInputModeGameOnly());
			PlayerController->bShowMouseCursor = false;
		}
	}
	bOwnsInputMode = false;
}
