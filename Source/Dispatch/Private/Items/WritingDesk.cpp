#include "Items/WritingDesk.h"

#include "Camera/CameraComponent.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Story/StoryDirector.h"
#include "Writing/DailyWritingSubsystem.h"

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
	if (!PlayerCharacter || !IsInteractorInRange(PlayerCharacter) || !CanStartWritingSession())
	{
		return;
	}

	PlayerCharacter->EnterWritingMode(this);
}

bool AWritingDesk::CanStartWritingSession() const
{
	const AStoryDirector* Director = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(GetWorld(), AStoryDirector::StaticClass()));
	return !Director || Director->CanStartDailyWritingSession();
}

bool AWritingDesk::SubmitDailyWriting(FSubmittedDailyRecord& OutRecord)
{
	OutRecord = FSubmittedDailyRecord();
	AStoryDirector* Director = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(GetWorld(), AStoryDirector::StaticClass()));
	const FGameplayTag SubmittedTag = FGameplayTag::RequestGameplayTag(
		TEXT("Story.Trigger.DailyWritingSubmitted"), false);

	UGameInstance* GameInstance = GetGameInstance();
	UDailyWritingSubsystem* Writing = GameInstance
		? GameInstance->GetSubsystem<UDailyWritingSubsystem>()
		: nullptr;
	if (!Writing || !Writing->SubmitCurrentDay(OutRecord))
	{
		UE_LOG(LogWritingDesk, Warning, TEXT("Daily writing submit failed: the current record is incomplete or already submitted."));
		return false;
	}

	FStorySignal Signal;
	Signal.Trigger = SubmittedTag;
	Signal.SourceID = TEXT("WritingDesk");
	Signal.ContextName = FName(*FString::Printf(TEXT("Day.%d"), OutRecord.Day));
	if (Director && SubmittedTag.IsValid()) Director->SubmitStorySignal(Signal);

	OnWritingSessionEnded();
	return true;
}

void AWritingDesk::SubmitWritingCompleteSignal()
{
	FSubmittedDailyRecord Record;
	SubmitDailyWriting(Record);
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
