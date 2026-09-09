#include "Widget/DialogueUIControllerSubsystem.h"

#include "Characters/PlayerCharacter.h"
#include "Characters/NPCCharacter.h"
#include "Commission/CommissionSubsystem.h"
#include "Engine/GameInstance.h"
#include "NPC/NPCInteractionTypes.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "Widget/DialogueOptionEntryWidget.h"
#include "Widget/DialogueOptionViewModel.h"
#include "Widget/DialogueScreenWidget.h"
#include "Widget/UCommissionUIBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogueUIController, Log, All);

void UDialogueUIControllerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	BindToDialogueSubsystem();
}

void UDialogueUIControllerSubsystem::Deinitialize()
{
	UnbindFromDialogueSubsystem();
	DestroyCommissionWidget(true);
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
	DestroyCommissionWidget(true);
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
	SpecialInteractionHandle = BoundSubsystem->OnSpecialInteractionRequested.AddUObject(
		this, &UDialogueUIControllerSubsystem::OnSpecialInteractionRequested);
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
	BoundSubsystem->OnSpecialInteractionRequested.Remove(SpecialInteractionHandle);
	ModeChangedHandle.Reset();
	DialogueEndedHandle.Reset();
	SessionClosedHandle.Reset();
	SpecialInteractionHandle.Reset();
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

void UDialogueUIControllerSubsystem::OnSpecialInteractionRequested(
	const ENPCInteractionActionType ActionType,
	ANPCCharacter* TargetNPC)
{
	if (ActionType != ENPCInteractionActionType::OpenCommission)
	{
		return;
	}
	if (!CreateCommissionWidget(TargetNPC))
	{
		if (DialogueWidget)
		{
			DialogueWidget->SetVisibility(ESlateVisibility::Visible);
			RefreshDialogueWidget();
		}
	}
}

bool UDialogueUIControllerSubsystem::CreateCommissionWidget(ANPCCharacter* TargetNPC)
{
	if (CommissionWidget || !IsValid(TargetNPC))
	{
		UE_LOG(LogDialogueUIController, Warning,
			TEXT("CreateCommissionWidget: existing widget or invalid NPC '%s'."), *GetNameSafe(TargetNPC));
		return false;
	}
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	APlayerController* PC = LocalPlayer ? LocalPlayer->GetPlayerController(GetWorld()) : nullptr;
	const UDispatchContentSettings* Settings = GetDefault<UDispatchContentSettings>();
	TSubclassOf<UCommissionUIBase> WidgetClass = Settings->CommissionWidgetClass.LoadSynchronous();
	if (!PC || !WidgetClass)
	{
		UE_LOG(LogDialogueUIController, Warning,
			TEXT("CreateCommissionWidget: player controller or CommissionWidgetClass is unavailable for NPC '%s'."),
			*GetNameSafe(TargetNPC));
		return false;
	}

	CommissionWidget = CreateWidget<UCommissionUIBase>(PC, WidgetClass);
	if (!CommissionWidget || !CommissionWidget->InitializeCommissionDraft(TargetNPC))
	{
		UE_LOG(LogDialogueUIController, Warning,
			TEXT("CreateCommissionWidget: unified draft initialization failed for NPC '%s'."), *GetNameSafe(TargetNPC));
		if (CommissionWidget)
		{
			CommissionWidget->RemoveFromParent();
			CommissionWidget = nullptr;
		}
		return false;
	}

	CommissionCancelledHandle = CommissionWidget->OnCommissionCancelledNative.AddUObject(
		this, &UDialogueUIControllerSubsystem::OnCommissionCancelled);
	CommissionDispatchedHandle = CommissionWidget->OnCommissionDispatchedNative.AddUObject(
		this, &UDialogueUIControllerSubsystem::OnCommissionDispatched);
	CommissionWidget->AddToViewport(110);
	if (DialogueWidget)
	{
		DialogueWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	return true;
}

bool UDialogueUIControllerSubsystem::OpenStoryCommission(ANPCCharacter* TargetNPC)
{
	if (CommissionWidget || (BoundSubsystem && BoundSubsystem->IsDialogueSessionActive())) return false;
	if (!CreateCommissionWidget(TargetNPC)) return false;
	if (APlayerCharacter* Player = ResolveLocalPlayerCharacter()) Player->EnterNPCDialogueMode(CommissionWidget);
	return CommissionWidget && CommissionWidget->IsInViewport();
}

void UDialogueUIControllerSubsystem::CloseStoryCommission(UCommissionUIBase* OwnedWidget)
{
	if (OwnedWidget && CommissionWidget == OwnedWidget) DestroyCommissionWidget(true);
	if (!CommissionWidget && (!BoundSubsystem || !BoundSubsystem->IsDialogueSessionActive()))
		if (APlayerCharacter* Player = ResolveLocalPlayerCharacter()) Player->ExitNPCDialogueMode();
}

void UDialogueUIControllerSubsystem::DestroyCommissionWidget(const bool bCancelDraft)
{
	if (!CommissionWidget)
	{
		return;
	}
	CommissionWidget->OnCommissionCancelledNative.Remove(CommissionCancelledHandle);
	CommissionWidget->OnCommissionDispatchedNative.Remove(CommissionDispatchedHandle);
	CommissionCancelledHandle.Reset();
	CommissionDispatchedHandle.Reset();
	if (bCancelDraft)
	{
		CommissionWidget->CancelCommission();
	}
	CommissionWidget->RemoveFromParent();
	CommissionWidget = nullptr;
}

void UDialogueUIControllerSubsystem::OnCommissionCancelled()
{
	DestroyCommissionWidget(false);
	if (DialogueWidget && BoundSubsystem && BoundSubsystem->IsDialogueSessionActive())
	{
		DialogueWidget->SetVisibility(ESlateVisibility::Visible);
		RefreshDialogueWidget();
	}
}

void UDialogueUIControllerSubsystem::OnCommissionDispatched(const FCommissionInstance& Instance)
{
	DestroyCommissionWidget(false);
	if (BoundSubsystem)
	{
		BoundSubsystem->CloseDialogueSession();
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
