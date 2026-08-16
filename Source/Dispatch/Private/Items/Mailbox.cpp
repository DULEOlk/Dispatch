// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/Mailbox.h"

#include "Blueprint/UserWidget.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraComponent.h"
#include "Quest/LetterDefinition.h"
#include "Story/Flow/StoryFlowBlueprintLibrary.h"
#include "Story/Navigation/StoryNavigationTargetComponent.h"
#include "Story/StoryDirector.h"
#include "Widget/LetterWidgetBase.h"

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

	SetHasLetter(IsValid(CurrentLetter));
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

	if (IsValid(CurrentLetter))
	{
		if (TryOpenLetterWidget(Cast<APlayerCharacter>(Interactor)))
		{
			return;
		}
		OnLetterOpened(Interactor, CurrentLetter);
		return;
	}
	if (bHasLetter)
	{
		SetHasLetter(false);
	}

	OnMailboxEmpty(Interactor);
}

bool AMailbox::TryOpenLetterWidget(APlayerCharacter* Reader)
{
	if (!IsValid(Reader) || !LetterWidgetClass)
	{
		return false;
	}

	if (IsValid(ActiveLetterWidget) && ActiveLetterWidget->IsInViewport())
	{
		return true;
	}

	APlayerController* PlayerController = Cast<APlayerController>(Reader->GetController());
	if (!PlayerController)
	{
		return false;
	}

	ULetterWidgetBase* LetterWidget = CreateWidget<ULetterWidgetBase>(
		PlayerController,
		LetterWidgetClass);
	if (!IsValid(LetterWidget)
		|| !LetterWidget->InitializeLetter(CurrentLetter, this, Reader))
	{
		return false;
	}

	ActiveLetterWidget = LetterWidget;
	LetterWidget->AddToViewport();
	return true;
}

bool AMailbox::DeliverLetter(ULetterDefinition* Letter)
{
	if (!IsValid(Letter) || !Letter->IsDefinitionValid())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Mailbox direct delivery failed: Letter=%s"),
			*GetNameSafe(Letter));
		return false;
	}

	CurrentLetter = Letter;
	SetHasLetter(true);
	return true;
}

bool AMailbox::CompleteLetterReading(APlayerCharacter* Reader)
{
	if (!IsValid(Reader) || !IsValid(CurrentLetter))
	{
		return false;
	}

	ULetterDefinition* CompletedLetter = CurrentLetter;
	if (!Reader->CollectLetter(CompletedLetter))
	{
		return false;
	}

	if (AStoryDirector* Director = UStoryFlowBlueprintLibrary::GetStoryDirector(this))
	{
		Director->SubmitStorySignal(BuildLetterOpenedSignal(CompletedLetter->LetterID));
	}

	CurrentLetter = nullptr;
	SetHasLetter(false);
	return true;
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

