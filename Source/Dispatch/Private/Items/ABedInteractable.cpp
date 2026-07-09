// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/ABedInteractable.h"

#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DayNight/ADayNightManager.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogBedInteractable, Log, All);

ABedInteractable::ABedInteractable()
{
	PrimaryActorTick.bCanEverTick = false;

	BedMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BedMesh"));
	SetRootComponent(BedMesh);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(BedMesh);
	InteractionBox->SetBoxExtent(FVector(120.0f, 120.0f, 100.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &ABedInteractable::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &ABedInteractable::OnInteractionBoxEndOverlap);
}

FText ABedInteractable::GetInteractText_Implementation() const
{
	return FText::FromString(TEXT("E \u7761\u89C9"));
}

void ABedInteractable::Interact(AActor* Interactor)
{
	if (Interactor)
	{
		const APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor);
		if (!PlayerCharacter || !IsInteractorInRange(PlayerCharacter))
		{
			return;
		}
	}

	ADayNightManager* DayNightManager = Cast<ADayNightManager>(UGameplayStatics::GetActorOfClass(GetWorld(), ADayNightManager::StaticClass()));
	if (!DayNightManager)
	{
		UE_LOG(LogBedInteractable, Warning, TEXT("Sleep: ADayNightManager not found"));
		return;
	}

	if (DayNightManager->bIsDay)
	{
		UE_LOG(LogBedInteractable, Log, TEXT("Sleep: End Current Day"));
		DayNightManager->EndCurrentDay();
		return;
	}

	UE_LOG(LogBedInteractable, Log, TEXT("Sleep: Start Next Day"));
	DayNightManager->StartNextDay();
}

void ABedInteractable::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Add(PlayerCharacter);

	TScriptInterface<IInteractInterface> BedInteractable;
	BedInteractable.SetObject(this);
	BedInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(BedInteractable);
}

void ABedInteractable::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Remove(PlayerCharacter);
	PlayerCharacter->ClearCurrentInteractable(this);
}

bool ABedInteractable::IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const
{
	return PlayerCharacter && InteractorsInRange.Contains(PlayerCharacter);
}

