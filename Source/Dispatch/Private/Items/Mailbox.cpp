// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/Mailbox.h"

#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "Story/Flow/StoryFlowBlueprintLibrary.h"
#include "Story/Navigation/StoryNavigationTargetComponent.h"
#include "Story/StoryDirector.h"

AMailbox::AMailbox()
{
	PrimaryActorTick.bCanEverTick = false;

	MailboxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MailboxMesh"));
	SetRootComponent(MailboxMesh);

	LetterNiagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("LetterNiagara"));
	LetterNiagara->SetupAttachment(MailboxMesh);
	LetterNiagara->bAutoActivate = false;
	LetterNiagara->SetVisibility(false, true);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(MailboxMesh);
	InteractionBox->SetBoxExtent(FVector(120.0f, 120.0f, 120.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &AMailbox::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &AMailbox::OnInteractionBoxEndOverlap);

	StoryNavigationTarget = CreateDefaultSubobject<UStoryNavigationTargetComponent>(TEXT("StoryNavigationTarget"));
	StoryNavigationTarget->TargetID = TEXT("Location.Mailbox.Main");
}

void AMailbox::BeginPlay()
{
	Super::BeginPlay();

	RefreshMailboxState();
}

FText AMailbox::GetInteractText_Implementation() const
{
	return bHasLetter ? FText::FromString(TEXT("E \u6253\u5F00\u90AE\u7BB1")) : FText::FromString(TEXT("E \u65E0\u90AE\u4EF6"));
}

void AMailbox::Interact(AActor* Interactor)
{
	if (Interactor)
	{
		const APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor);
		if (!PlayerCharacter || !IsInteractorInRange(PlayerCharacter))
		{
			return;
		}
	}

	if (bHasLetter)
	{
		const FDispatchItemInfo TakenLetter = LetterItemInfo;
		OnLetterTaken(Interactor, TakenLetter);
		if (AStoryDirector* Director = UStoryFlowBlueprintLibrary::GetStoryDirector(this))
		{
			Director->SubmitStorySignal(BuildLetterOpenedSignal(TakenLetter.ItemID));
		}
		SetHasLetter(false);

		if (APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor))
		{
			TScriptInterface<IInteractInterface> MailboxInteractable;
			MailboxInteractable.SetObject(this);
			MailboxInteractable.SetInterface(Cast<IInteractInterface>(this));
			PlayerCharacter->ClearCurrentInteractable(this);
			PlayerCharacter->SetCurrentInteractable(MailboxInteractable);
		}

		return;
	}

	OnMailboxEmpty(Interactor);
}

void AMailbox::SetHasLetter(bool bNewHasLetter)
{
	bHasLetter = bNewHasLetter;
	RefreshMailboxState();
}

void AMailbox::RefreshMailboxState()
{
	if (!LetterNiagara)
	{
		return;
	}

	LetterNiagara->SetVisibility(bHasLetter, true);
	if (bHasLetter)
	{
		LetterNiagara->Activate(true);
	}
	else
	{
		LetterNiagara->Deactivate();
	}
}

bool AMailbox::DeliverLetterByID(const FName LetterID)
{
	if (!LetterDataTable || LetterID.IsNone())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Mailbox delivery failed: LetterDataTable=%s LetterID=%s"),
			*GetNameSafe(LetterDataTable), *LetterID.ToString());
		return false;
	}

	const FMailboxLetterRow* LetterRow = LetterDataTable->FindRow<FMailboxLetterRow>(
		LetterID, TEXT("Mailbox DeliverLetterByID"), false);
	if (!LetterRow)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Mailbox delivery failed: row '%s' was not found in '%s'."),
			*LetterID.ToString(), *GetNameSafe(LetterDataTable));
		return false;
	}

	FDispatchItemInfo DeliveredItem = LetterRow->ItemInfo;
	DeliveredItem.ItemID = LetterID;
	LetterItemInfo = MoveTemp(DeliveredItem);
	SetHasLetter(true);
	return true;
}

FStorySignal AMailbox::BuildLetterOpenedSignal(const FName LetterID)
{
	FStorySignal Signal;
	Signal.Trigger = FGameplayTag::RequestGameplayTag(
		TEXT("Story.Trigger.MailOpened"), false);
	Signal.SourceID = TEXT("Mailbox");
	Signal.ContextName = LetterID;
	return Signal;
}

void AMailbox::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Add(PlayerCharacter);

	TScriptInterface<IInteractInterface> MailboxInteractable;
	MailboxInteractable.SetObject(this);
	MailboxInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(MailboxInteractable);
}

void AMailbox::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Remove(PlayerCharacter);
	PlayerCharacter->ClearCurrentInteractable(this);
}

bool AMailbox::IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const
{
	return PlayerCharacter && InteractorsInRange.Contains(PlayerCharacter);
}

