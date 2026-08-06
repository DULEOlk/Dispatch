// Fill out your copyright notice in the Description page of Project Settings.

#include "Widget/UCommissionUIBase.h"

#include "Characters/NPCCharacter.h"
#include "Commission/CommissionSubsystem.h"
#include "Component/NPCCommissionComponent.h"
#include "Components/Button.h"
#include "Components/ListView.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Widget/CommissionPreparationViewModel.h"

void UCommissionUIBase::NativeConstruct()
{
	Super::NativeConstruct();
	if (List_AvailablePreparations)
	{
		List_AvailablePreparations->OnItemClicked().AddUObject(this, &UCommissionUIBase::HandlePreparationClicked);
	}
	if (Button_PreparationSlot0) Button_PreparationSlot0->OnClicked.AddDynamic(this, &UCommissionUIBase::HandleSlot0Clicked);
	if (Button_PreparationSlot1) Button_PreparationSlot1->OnClicked.AddDynamic(this, &UCommissionUIBase::HandleSlot1Clicked);
	if (Button_PreparationSlot2) Button_PreparationSlot2->OnClicked.AddDynamic(this, &UCommissionUIBase::HandleSlot2Clicked);
	if (Button_Dispatch) Button_Dispatch->OnClicked.AddDynamic(this, &UCommissionUIBase::HandleDispatchClicked);
	if (Button_Return) Button_Return->OnClicked.AddDynamic(this, &UCommissionUIBase::HandleReturnClicked);
}

void UCommissionUIBase::NativeDestruct()
{
	if (List_AvailablePreparations) List_AvailablePreparations->OnItemClicked().RemoveAll(this);
	if (Button_PreparationSlot0) Button_PreparationSlot0->OnClicked.RemoveAll(this);
	if (Button_PreparationSlot1) Button_PreparationSlot1->OnClicked.RemoveAll(this);
	if (Button_PreparationSlot2) Button_PreparationSlot2->OnClicked.RemoveAll(this);
	if (Button_Dispatch) Button_Dispatch->OnClicked.RemoveAll(this);
	if (Button_Return) Button_Return->OnClicked.RemoveAll(this);
	Super::NativeDestruct();
}

void UCommissionUIBase::InitializeCommissionUI(ANPCCharacter* InTargetNPC, const TArray<FQuestInfo>& InAvailableQuests)
{
	bUsingUnifiedDraft = false;
	TargetNPC = InTargetNPC;
	AvailableQuests = InAvailableQuests;
	SelectedQuestIndex = INDEX_NONE;
	SelectedQuest = FQuestInfo();
	CurrentNPCInfo = FNPCInfo();

	if (!IsValid(InTargetNPC))
	{
		UE_LOG(LogTemp, Warning, TEXT("InitializeCommissionUI failed: target NPC is invalid."));
		OnNPCInfoUpdated();
		OnQuestListUpdated();
		return;
	}

	UNPCInfoComponent* NPCInfoComponent = InTargetNPC->NPCInfoComponent;
	if (!IsValid(NPCInfoComponent))
	{
		UE_LOG(LogTemp, Warning, TEXT("InitializeCommissionUI failed: NPCInfoComponent is invalid on '%s'."), *GetNameSafe(InTargetNPC));
		OnNPCInfoUpdated();
		OnQuestListUpdated();
		return;
	}

	CurrentNPCInfo = NPCInfoComponent->GetNPCInfo();
	OnNPCInfoUpdated();
	OnQuestListUpdated();
}

bool UCommissionUIBase::SelectQuestByIndex(const int32 QuestIndex)
{
	if (!AvailableQuests.IsValidIndex(QuestIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("SelectQuestByIndex failed: invalid quest index %d."), QuestIndex);
		return false;
	}

	SelectedQuestIndex = QuestIndex;
	SelectedQuest = AvailableQuests[QuestIndex];
	OnSelectedQuestUpdated();
	return true;
}

bool UCommissionUIBase::InitializeCommissionDraft(ANPCCharacter* InTargetNPC)
{
	bUsingUnifiedDraft = false;
	bCanDispatch = false;
	CurrentErrorMessage = FText::GetEmpty();
	TargetNPC = InTargetNPC;
	CurrentNPCInfo = FNPCInfo();
	CurrentDefinition = FResolvedCommissionDefinition();
	PreparationSlots.Reset();
	AvailablePreparationViewModels.Reset();
	SelectedPreparationSlotIndex = INDEX_NONE;

	UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
	if (!IsValid(InTargetNPC) || !InTargetNPC->NPCInfoComponent || !Commissions)
	{
		CurrentErrorMessage = FText::FromString(TEXT("Cannot open commission: NPC or commission subsystem is invalid."));
		UE_LOG(LogTemp, Warning, TEXT("InitializeCommissionDraft failed: NPC or CommissionSubsystem is invalid."));
		RefreshBoundWidgets();
		return false;
	}

	const FName CommissionID = Commissions->GetPendingDispatchCommissionID();
	if (CommissionID.IsNone() || !Commissions->BeginDraft(CommissionID, InTargetNPC)
		|| !Commissions->ResolveCommissionDefinition(CommissionID, CurrentDefinition))
	{
		CurrentErrorMessage = Commissions->GetLastErrorText();
		RefreshBoundWidgets();
		return false;
	}

	CurrentNPCInfo = InTargetNPC->NPCInfoComponent->GetNPCInfo();
	bUsingUnifiedDraft = true;
	RefreshDraftPresentation();
	OnNPCInfoUpdated();
	OnSelectedQuestUpdated();
	return true;
}

bool UCommissionUIBase::SelectPreparationSlot(const int32 SlotIndex)
{
	if (!bUsingUnifiedDraft || !PreparationSlots.IsValidIndex(SlotIndex))
	{
		CurrentErrorMessage = FText::FromString(TEXT("The requested preparation slot is invalid."));
		RefreshBoundWidgets();
		return false;
	}
	SelectedPreparationSlotIndex = SlotIndex;
	RebuildAvailablePreparations();
	RefreshBoundWidgets();
	return true;
}

bool UCommissionUIBase::ChoosePreparation(UCommissionPreparationViewModel* PreparationViewModel)
{
	UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
	if (!bUsingUnifiedDraft || !Commissions || !IsValid(PreparationViewModel)
		|| !PreparationSlots.IsValidIndex(SelectedPreparationSlotIndex))
	{
		CurrentErrorMessage = FText::FromString(TEXT("Select a valid slot and preparation first."));
		RefreshBoundWidgets();
		return false;
	}
	if (!Commissions->SetPreparationSlot(SelectedPreparationSlotIndex, PreparationViewModel->Preparation))
	{
		CurrentErrorMessage = Commissions->GetLastErrorText();
		RefreshBoundWidgets();
		return false;
	}
	RefreshDraftPresentation();
	return true;
}

bool UCommissionUIBase::ClearUnifiedPreparationSlot(const int32 SlotIndex)
{
	UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
	if (!bUsingUnifiedDraft || !Commissions || !Commissions->ClearPreparationSlot(SlotIndex))
	{
		CurrentErrorMessage = Commissions ? Commissions->GetLastErrorText()
			: FText::FromString(TEXT("Commission subsystem is unavailable."));
		RefreshBoundWidgets();
		return false;
	}
	RefreshDraftPresentation();
	return true;
}

void UCommissionUIBase::RefreshDraftPresentation()
{
	UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
	bCanDispatch = false;
	CurrentOutcomeID = NAME_None;
	CurrentPreviewReaction = FText::GetEmpty();
	if (!bUsingUnifiedDraft || !Commissions || !Commissions->HasCurrentDraft())
	{
		CurrentErrorMessage = FText::FromString(TEXT("Commission draft is no longer available."));
		PreparationSlots.Reset();
		RefreshBoundWidgets();
		return;
	}

	PreparationSlots = Commissions->GetCurrentDraft().Preparations;
	FCommissionEvaluation Evaluation;
	if (Commissions->EvaluateCurrentDraft(Evaluation))
	{
		CurrentOutcomeID = Evaluation.OutcomeID;
		CurrentPreviewReaction = Evaluation.PreviewReactionText;
		CurrentErrorMessage = FText::GetEmpty();
		bCanDispatch = true;
	}
	else
	{
		CurrentErrorMessage = Commissions->GetLastErrorText();
	}
	if (SelectedPreparationSlotIndex != INDEX_NONE)
	{
		RebuildAvailablePreparations();
	}
	RefreshBoundWidgets();
}

TArray<UCommissionPreparationViewModel*> UCommissionUIBase::GetAvailablePreparationViewModels() const
{
	TArray<UCommissionPreparationViewModel*> Result;
	Result.Reserve(AvailablePreparationViewModels.Num());
	for (UCommissionPreparationViewModel* ViewModel : AvailablePreparationViewModels)
	{
		Result.Add(ViewModel);
	}
	return Result;
}

bool UCommissionUIBase::ConfirmCommission()
{
	if (bUsingUnifiedDraft)
	{
		UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
		FCommissionInstance Instance;
		const bool bSuccess = bCanDispatch && Commissions && Commissions->ConfirmDispatch(Instance);
		if (!bSuccess)
		{
			CurrentErrorMessage = Commissions ? Commissions->GetLastErrorText()
				: FText::FromString(TEXT("Commission subsystem is unavailable."));
			RefreshBoundWidgets();
		}
		else
		{
			bUsingUnifiedDraft = false;
			bCanDispatch = false;
			OnCommissionDispatchedNative.Broadcast(Instance);
		}
		OnCommissionAssigned(bSuccess);
		return bSuccess;
	}

	if (!IsValid(TargetNPC))
	{
		UE_LOG(LogTemp, Warning, TEXT("ConfirmCommission failed: target NPC is invalid."));
		OnCommissionAssigned(false);
		return false;
	}

	UNPCCommissionComponent* CommissionComponent = TargetNPC->NPCCommissionComponent;
	if (!IsValid(CommissionComponent))
	{
		UE_LOG(LogTemp, Warning, TEXT("ConfirmCommission failed: NPCCommissionComponent is invalid on '%s'."), *GetNameSafe(TargetNPC));
		OnCommissionAssigned(false);
		return false;
	}

	const bool bSuccess = CommissionComponent->AssignCommission(SelectedQuest);
	OnCommissionAssigned(bSuccess);
	return bSuccess;
}

void UCommissionUIBase::CancelCommission()
{
	if (bUsingUnifiedDraft)
	{
		if (UCommissionSubsystem* Commissions = ResolveCommissionSubsystem())
		{
			Commissions->CancelDraft();
		}
	}
	bUsingUnifiedDraft = false;
	bCanDispatch = false;
	PreparationSlots.Reset();
	AvailablePreparationViewModels.Reset();
	if (List_AvailablePreparations) List_AvailablePreparations->ClearListItems();
	OnCommissionCancelledNative.Broadcast();
}

UCommissionSubsystem* UCommissionUIBase::ResolveCommissionSubsystem() const
{
	if (CommissionSubsystemForTesting)
	{
		return CommissionSubsystemForTesting;
	}
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UCommissionSubsystem>();
	}
	return nullptr;
}

void UCommissionUIBase::RebuildAvailablePreparations()
{
	AvailablePreparationViewModels.Reset();
	if (List_AvailablePreparations) List_AvailablePreparations->ClearListItems();
	UCommissionSubsystem* Commissions = ResolveCommissionSubsystem();
	TArray<FCommissionPreparationViewData> ViewData;
	if (!Commissions || !Commissions->GetAvailablePreparations(ViewData))
	{
		CurrentErrorMessage = Commissions ? Commissions->GetLastErrorText()
			: FText::FromString(TEXT("Commission subsystem is unavailable."));
		return;
	}
	for (const FCommissionPreparationViewData& Data : ViewData)
	{
		UCommissionPreparationViewModel* ViewModel = NewObject<UCommissionPreparationViewModel>(this);
		ViewModel->Initialize(Data);
		AvailablePreparationViewModels.Add(ViewModel);
		if (List_AvailablePreparations) List_AvailablePreparations->AddItem(ViewModel);
	}
}

void UCommissionUIBase::RefreshBoundWidgets()
{
	if (Text_CommissionTitle) Text_CommissionTitle->SetText(CurrentDefinition.QuestContent.Title);
	if (Text_CommissionSummary) Text_CommissionSummary->SetText(CurrentDefinition.QuestContent.QuestSummary);
	if (Text_NPCName) Text_NPCName->SetText(CurrentNPCInfo.DisplayName);
	if (Text_PreviewReaction) Text_PreviewReaction->SetText(CurrentPreviewReaction);
	if (Text_Error) Text_Error->SetText(CurrentErrorMessage);
	UTextBlock* SlotTexts[] = {Text_PreparationSlot0, Text_PreparationSlot1, Text_PreparationSlot2};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SlotTexts); ++Index)
	{
		if (SlotTexts[Index])
		{
			const FText SlotText = PreparationSlots.IsValidIndex(Index) && PreparationSlots[Index].IsValid()
				? FText::FromName(PreparationSlots[Index].ContentID)
				: FText::GetEmpty();
			SlotTexts[Index]->SetText(SlotText);
		}
	}
	if (Button_Dispatch) Button_Dispatch->SetIsEnabled(bCanDispatch);
}

void UCommissionUIBase::HandlePreparationClicked(UObject* Item) { ChoosePreparation(Cast<UCommissionPreparationViewModel>(Item)); }
void UCommissionUIBase::HandleSlot0Clicked() { SelectPreparationSlot(0); }
void UCommissionUIBase::HandleSlot1Clicked() { SelectPreparationSlot(1); }
void UCommissionUIBase::HandleSlot2Clicked() { SelectPreparationSlot(2); }
void UCommissionUIBase::HandleDispatchClicked() { ConfirmCommission(); }
void UCommissionUIBase::HandleReturnClicked() { CancelCommission(); }

#if WITH_DEV_AUTOMATION_TESTS
void UCommissionUIBase::SetCommissionSubsystemForTesting(UCommissionSubsystem* InSubsystem)
{
	CommissionSubsystemForTesting = InSubsystem;
}
#endif
