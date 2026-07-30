#include "Items/WritingDesk.h"

#include "Camera/CameraComponent.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Story/StoryDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogWritingDesk, Log, All);

AWritingDesk::AWritingDesk()
{
	PrimaryActorTick.bCanEverTick = false;

	DeskMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DeskMesh"));
	SetRootComponent(DeskMesh);

	InspectCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("InspectCamera"));
	InspectCamera->SetupAttachment(DeskMesh);
	InspectCamera->SetRelativeLocation(FVector(180.0f, 0.0f, 80.0f));
	InspectCamera->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(DeskMesh);
	InteractionBox->SetBoxExtent(FVector(120.0f, 120.0f, 100.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &AWritingDesk::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &AWritingDesk::OnInteractionBoxEndOverlap);
}

FText AWritingDesk::GetInteractText_Implementation() const
{
	return FText::FromString(TEXT("E 撰写报告"));
}

void AWritingDesk::Interact(AActor* Interactor)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(Interactor);
	if (!PlayerCharacter || !IsInteractorInRange(PlayerCharacter))
	{
		return;
	}

	PlayerCharacter->EnterWritingMode(this);
}

void AWritingDesk::SubmitWritingCompleteSignal()
{
	AStoryDirector* Director = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(GetWorld(), AStoryDirector::StaticClass()));
	if (!Director)
	{
		UE_LOG(LogWritingDesk, Warning, TEXT("Report sealed signal failed: StoryDirector not found."));
		return;
	}

	FStorySignal Signal;
	Signal.Trigger = FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.ReportSealed"), false);
	Signal.SourceID = TEXT("WritingDesk");
	Signal.ContextName = QuestID;
	Director->SubmitStorySignal(Signal);

	OnWritingSessionEnded();
}

void AWritingDesk::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}
	InteractorsInRange.Add(PlayerCharacter);
	TScriptInterface<IInteractInterface> DeskInteractable;
	DeskInteractable.SetObject(this);
	DeskInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(DeskInteractable);
}

void AWritingDesk::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}
	InteractorsInRange.Remove(PlayerCharacter);
	PlayerCharacter->ClearCurrentInteractable(this);
}

bool AWritingDesk::IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const
{
	return PlayerCharacter && InteractorsInRange.Contains(PlayerCharacter);
}
