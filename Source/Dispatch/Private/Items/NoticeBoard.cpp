#include "Items/NoticeBoard.h"

#include "Camera/CameraComponent.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

ANoticeBoard::ANoticeBoard()
{
	PrimaryActorTick.bCanEverTick = false;

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	SetRootComponent(BoardMesh);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(BoardMesh);
	InteractionBox->SetBoxExtent(FVector(160.0f, 80.0f, 140.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &ANoticeBoard::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &ANoticeBoard::OnInteractionBoxEndOverlap);

	InspectCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("InspectCamera"));
	InspectCamera->SetupAttachment(BoardMesh);
	InspectCamera->SetRelativeLocation(FVector(180.0f, 0.0f, 80.0f));
	InspectCamera->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
	InspectCamera->bAutoActivate = true;

	InteractText = FText::FromString(TEXT("E \u67E5\u770B\u544A\u793A\u724C"));
}

FText ANoticeBoard::GetInteractText_Implementation() const
{
	return InteractText;
}

void ANoticeBoard::Interact(AActor* Interactor)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor);
	if (!PlayerCharacter || !IsInteractorInRange(PlayerCharacter))
	{
		return;
	}

	PlayerCharacter->EnterInspectMode(this);
}

void ANoticeBoard::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Add(PlayerCharacter);

	TScriptInterface<IInteractInterface> NoticeBoardInteractable;
	NoticeBoardInteractable.SetObject(this);
	NoticeBoardInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(NoticeBoardInteractable);
}

void ANoticeBoard::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Remove(PlayerCharacter);
	PlayerCharacter->ClearCurrentInteractable(this);
}

bool ANoticeBoard::IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const
{
	return PlayerCharacter && InteractorsInRange.Contains(PlayerCharacter);
}
