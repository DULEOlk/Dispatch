#include "Widget/DialogueUIControllerSubsystem.h"

#include "Characters/PlayerCharacter.h"
#include "Engine/GameInstance.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "Widget/DialogueOptionEntryWidget.h"
#include "Widget/DialogueOptionViewModel.h"
#include "Widget/DialogueScreenWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogueUIController, Log, All);

void UDialogueUIControllerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	BindToDialogueSubsystem();
}

void UDialogueUIControllerSubsystem::Deinitialize()
{
	UnbindFromDialogueSubsystem();
	DestroyDialogueWidget();
	Super::Deinitialize();
}

void UDialogueUIControllerSubsystem::CreateDialogueWidget()
{
	if (DialogueWidget)
	{
		return;
	}

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer)
	{
		return;
	}

	const UDispatchContentSettings* Settings = GetDefault<UDispatchContentSettings>();
	TSubclassOf<UDialogueScreenWidget> WidgetClass = Settings->DialogueWidgetClass.LoadSynchronous();
	if (!WidgetClass)
	{
		UE_LOG(LogDialogueUIController, Error,
			TEXT("CreateDialogueWidget: DialogueWidgetClass is not configured in Project Settings -> Dispatch Content."));
		if (BoundSubsystem && BoundSubsystem->IsDialogueSessionActive())
		{
			BoundSubsystem->CloseDialogueSession();
		}
		return;
	}

	APlayerController* PC = LocalPlayer->GetPlayerController(GetWorld());
	if (!PC)
	{
		return;
	}

	DialogueWidget = CreateWidget<UDialogueScreenWidget>(PC, WidgetClass);
	if (!DialogueWidget)
	{
		UE_LOG(LogDialogueUIController, Error,
			TEXT("CreateDialogueWidget: Failed to create DialogueScreenWidget."));
		if (BoundSubsystem && BoundSubsystem->IsDialogueSessionActive())
		{
			BoundSubsystem->CloseDialogueSession();
		}
		return;
	}

	DialogueWidget->AddToViewport(100);

	if (APlayerCharacter* PlayerChar = ResolveLocalPlayerCharacter())
	{
		PlayerChar->EnterNPCDialogueMode(DialogueWidget);
	}

	RefreshDialogueWidget();
}

void UDialogueUIControllerSubsystem::DestroyDialogueWidget()
{
	if (DialogueWidget)
	{
		DialogueWidget->RemoveFromParent();
		DialogueWidget = nullptr;
	}

	if (APlayerCharacter* PlayerChar = ResolveLocalPlayerCharacter())
	{
		if (PlayerChar->IsInNPCDialogueMode())
		{
			PlayerChar->ExitNPCDialogueMode();
		}
	}
}

void UDialogueUIControllerSubsystem::RefreshDialogueWidget()
{
	if (DialogueWidget)
	{
		DialogueWidget->SynchronizeFromSubsystem();
	}
}

void UDialogueUIControllerSubsystem::OnContinuePressed()
{
	if (!BoundSubsystem)
	{
		return;
	}

	BoundSubsystem->ContinueDialogue();
}

void UDialogueUIControllerSubsystem::OnOptionSelected(UDialogueOptionViewModel* ViewModel)
{
	if (!BoundSubsystem || !ViewModel)
	{
		return;
	}

	if (ViewModel->bIsDialogueChoice)
	{
		BoundSubsystem->SelectDialogueChoice(ViewModel->OptionID);
	}
	else
	{
		BoundSubsystem->SelectInteractionOption(ViewModel->OptionID);
	}
}

void UDialogueUIControllerSubsystem::OnReturnToMenuPressed()
{
	if (!BoundSubsystem)
	{
		return;
	}

	BoundSubsystem->RequestCloseDialogueSession();
}

void UDialogueUIControllerSubsystem::OnSessionClosed()
{
	DestroyDialogueWidget();
}

void UDialogueUIControllerSubsystem::BindToDialogueSubsystem()
{
	if (!BoundSubsystem)
	{
		const ULocalPlayer* LocalPlayer = GetLocalPlayer();
		if (UGameInstance* GI = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr)
		{
			BoundSubsystem = GI->GetSubsystem<UDialogueSubsystem>();
		}
	}

	if (!BoundSubsystem)
	{
		return;
	}

	ModeChangedHandle = BoundSubsystem->OnDialogueModeChanged.AddUObject(
		this, &UDialogueUIControllerSubsystem::OnDialogueModeChanged);
	DialogueEndedHandle = BoundSubsystem->OnDialogueEndedNative.AddUObject(
		this, &UDialogueUIControllerSubsystem::OnDialogueEnded);
	SessionClosedHandle = BoundSubsystem->OnDialogueSessionClosedNative.AddUObject(
		this, &UDialogueUIControllerSubsystem::OnSessionClosed);
}

void UDialogueUIControllerSubsystem::UnbindFromDialogueSubsystem()
{
	if (!BoundSubsystem)
	{
		return;
	}

	BoundSubsystem->OnDialogueModeChanged.Remove(ModeChangedHandle);
	BoundSubsystem->OnDialogueEndedNative.Remove(DialogueEndedHandle);
	BoundSubsystem->OnDialogueSessionClosedNative.Remove(SessionClosedHandle);
	ModeChangedHandle.Reset();
	DialogueEndedHandle.Reset();
	SessionClosedHandle.Reset();
	BoundSubsystem = nullptr;
}

void UDialogueUIControllerSubsystem::OnDialogueModeChanged(const EDialogueSessionMode NewMode)
{
	if (!BoundSubsystem || !BoundSubsystem->IsDialogueSessionActive())
	{
		DestroyDialogueWidget();
		return;
	}

	if (NewMode != EDialogueSessionMode::Story && NewMode != EDialogueSessionMode::PlayerInteraction)
	{
		return;
	}

	if (!DialogueWidget)
	{
		CreateDialogueWidget();
	}
	else
	{
		RefreshDialogueWidget();
	}
}

void UDialogueUIControllerSubsystem::OnDialogueEnded()
{
	// Don't auto-destroy — the widget may be in interaction menu mode
	if (!BoundSubsystem || !DialogueWidget)
	{
		return;
	}

	if (BoundSubsystem->GetSessionMode() != EDialogueSessionMode::PlayerInteraction)
	{
		if (!BoundSubsystem->GetCurrentDialogueNPC())
		{
			DestroyDialogueWidget();
		}
	}
}

APlayerCharacter* UDialogueUIControllerSubsystem::ResolveLocalPlayerCharacter() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer)
	{
		return nullptr;
	}

	APlayerController* PC = LocalPlayer->GetPlayerController(GetWorld());
	if (!PC)
	{
		return nullptr;
	}

	return Cast<APlayerCharacter>(PC->GetPawn());
}
