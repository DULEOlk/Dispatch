#include "Interactable/CageDoorActor.h"

#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ACageDoorActor::ACageDoorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	DoorPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorPivot"));
	DoorPivot->SetupAttachment(Root);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(DoorPivot);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(120.0f, 120.0f, 120.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &ACageDoorActor::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &ACageDoorActor::OnInteractionBoxEndOverlap);
}

void ACageDoorActor::BeginPlay()
{
	Super::BeginPlay();

	ClosedRelativeRotation = DoorPivot->GetRelativeRotation();
	bIsOpen = bStartsOpen;
	SetDoorYaw(ClosedRelativeRotation.Yaw + (bIsOpen ? OpenAngle : 0.0f));
}

void ACageDoorActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsMoving)
	{
		return;
	}

	MovementElapsed += FMath::Max(0.0f, DeltaSeconds);
	const float Duration = FMath::Max(0.0f, OpenDuration);
	const float Alpha = Duration <= 0.0f
		? 1.0f
		: FMath::Clamp(MovementElapsed / Duration, 0.0f, 1.0f);
	const float SmoothAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
	SetDoorYaw(FMath::Lerp(MovementStartYaw, MovementTargetYaw, SmoothAlpha));

	if (Alpha >= 1.0f)
	{
		FinishMovement();
	}
}

FText ACageDoorActor::GetInteractText_Implementation() const
{
	return bIsOpen
		? NSLOCTEXT("CageDoor", "CloseDoor", "E \u5173\u95E8")
		: NSLOCTEXT("CageDoor", "OpenDoor", "E \u5F00\u95E8");
}

void ACageDoorActor::Interact(AActor* Interactor)
{
	if (bIsMoving || !IsValid(DoorPivot))
	{
		return;
	}

	bIsOpen = !bIsOpen;
	MovementStartYaw = DoorPivot->GetRelativeRotation().Yaw;
	MovementTargetYaw = ClosedRelativeRotation.Yaw + (bIsOpen ? OpenAngle : 0.0f);
	MovementElapsed = 0.0f;
	bIsMoving = true;
	SetActorTickEnabled(true);

	if (USoundBase* Sound = bIsOpen ? OpenSound : CloseSound; IsValid(Sound) && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}

	if (OpenDuration <= 0.0f)
	{
		FinishMovement();
	}
}

void ACageDoorActor::OnInteractionBoxBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	TScriptInterface<IInteractInterface> DoorInteractable;
	DoorInteractable.SetObject(this);
	DoorInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(DoorInteractable);
}

void ACageDoorActor::OnInteractionBoxEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor))
	{
		PlayerCharacter->ClearCurrentInteractable(this);
	}
}

void ACageDoorActor::SetDoorYaw(const float Yaw)
{
	if (!IsValid(DoorPivot))
	{
		return;
	}

	FRotator Rotation = ClosedRelativeRotation;
	Rotation.Yaw = Yaw;
	DoorPivot->SetRelativeRotation(Rotation);
}

void ACageDoorActor::FinishMovement()
{
	SetDoorYaw(MovementTargetYaw);
	bIsMoving = false;
	SetActorTickEnabled(false);
}
