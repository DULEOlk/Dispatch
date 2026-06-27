#include "Actors/InteractableDoor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"

AInteractableDoor::AInteractableDoor()
{
	PrimaryActorTick.bCanEverTick = false;

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	SetRootComponent(DoorMesh);
	DoorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	DoorMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	InteractText = FText::FromString(FString(TEXT("\u6309 E \u8fdb\u5165")));
}

FText AInteractableDoor::GetInteractText_Implementation() const
{
	return InteractText;
}

void AInteractableDoor::Interact(AActor* Interactor)
{
	UE_LOG(LogTemp, Log, TEXT("Interactable door triggered: %s by %s"), *GetName(), *GetNameSafe(Interactor));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Green, TEXT("Door Interact"));
	}
}