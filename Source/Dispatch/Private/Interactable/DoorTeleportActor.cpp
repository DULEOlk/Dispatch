#include "Interactable/DoorTeleportActor.h"

#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"

ADoorTeleportActor::ADoorTeleportActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 120.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &ADoorTeleportActor::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &ADoorTeleportActor::OnInteractionBoxEndOverlap);
}

FText ADoorTeleportActor::GetInteractText_Implementation() const
{
	return FText::FromString(TEXT("E \u5F00\u95E8"));
}

void ADoorTeleportActor::Interact(AActor* Interactor)
{
	if (bUseLevelTravel && !TargetLevelName.IsNone())
	{
		UGameplayStatics::OpenLevel(this, TargetLevelName);
		return;
	}

	if (!Interactor)
	{
		return;
	}

	if (IsValid(TargetActor))
	{
		const FRotator TargetRotation = TargetActor->GetActorRotation();
		Interactor->TeleportTo(TargetActor->GetActorLocation(), TargetRotation, false, true);

		if (APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor))
		{
			PlayerCharacter->BeginTeleportViewBlend(TargetRotation);
		}
		return;
	}

	Interactor->TeleportTo(TargetLocation, Interactor->GetActorRotation(), false, true);
}

void ADoorTeleportActor::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->SetCurrentInteractable(this);
}

void ADoorTeleportActor::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->ClearCurrentInteractable(this);
}