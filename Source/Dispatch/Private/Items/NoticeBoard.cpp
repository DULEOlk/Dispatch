#include "Items/NoticeBoard.h"

#include "Camera/CameraComponent.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionDefinition.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "Quest/QuestContentSubsystem.h"

ANoticeBoard::ANoticeBoard()
{
	PrimaryActorTick.bCanEverTick = false;

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	SetRootComponent(BoardMesh);

	NoticeNiagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("NoticeNiagara"));
	NoticeNiagara->SetupAttachment(BoardMesh);
	NoticeNiagara->bAutoActivate = false;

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

void ANoticeBoard::BeginPlay()
{
	Super::BeginPlay();

	RefreshNoticeState();
	RefreshQuestNoticeActors();
}

void ANoticeBoard::RefreshQuestNoticeActors()
{
	for (int32 SlotIndex = 0; SlotIndex < QuestNoticeActors.Num(); ++SlotIndex)
	{
		AActor* NoticeActor = QuestNoticeActors[SlotIndex];
		if (!IsValid(NoticeActor))
		{
			continue;
		}

		const bool bShouldShow = QuestList.IsValidIndex(SlotIndex)
			&& !QuestList[SlotIndex].QuestID.IsNone()
			&& QuestList[SlotIndex].State == EQuestState::Available;
		NoticeActor->SetActorHiddenInGame(!bShouldShow);
		NoticeActor->SetActorEnableCollision(bShouldShow);
	}
}

bool ANoticeBoard::HasAvailableQuest() const
{
	for (const FNoticeQuest& Quest : QuestList)
	{
		if (Quest.State == EQuestState::Available)
		{
			return true;
		}
	}

	return false;
}

void ANoticeBoard::RefreshNoticeState()
{
	if (!NoticeNiagara)
	{
		return;
	}

	if (HasAvailableQuest())
	{
		NoticeNiagara->Activate();
	}
	else
	{
		NoticeNiagara->Deactivate();
	}
}

bool ANoticeBoard::AcceptQuest(FName QuestID)
{
	for (FNoticeQuest& Quest : QuestList)
	{
		if (Quest.QuestID == QuestID && Quest.State == EQuestState::Available)
		{
			Quest.State = EQuestState::Accepted;
			RefreshNoticeState();
			RefreshQuestNoticeActors();
			return true;
		}
	}

	return false;
}

bool ANoticeBoard::AcceptFirstAvailableQuest()
{
	for (FNoticeQuest& Quest : QuestList)
	{
		if (Quest.State == EQuestState::Available)
		{
			Quest.State = EQuestState::Accepted;
			RefreshNoticeState();
			RefreshQuestNoticeActors();
			return true;
		}
	}

	return false;
}

bool ANoticeBoard::SetQuestSlotData(const int32 SlotIndex, const FNoticeQuest& Quest)
{
	if (SlotIndex < 0 || SlotIndex >= MaxQuestSlots || Quest.QuestID.IsNone())
	{
		return false;
	}

	if (QuestList.Num() < MaxQuestSlots)
	{
		QuestList.SetNum(MaxQuestSlots);
	}

	QuestList[SlotIndex] = Quest;
	RefreshNoticeState();
	RefreshQuestNoticeActors();
	OnQuestSlotUpdated(SlotIndex, QuestList[SlotIndex]);
	return true;
}

bool ANoticeBoard::SetQuestSlotByID(const int32 SlotIndex, const FName QuestID, const EQuestState State)
{
	if (SlotIndex < 0 || SlotIndex >= MaxQuestSlots || QuestID.IsNone())
	{
		return false;
	}

	UQuestContentSubsystem* ContentSubsystem = nullptr;
#if WITH_DEV_AUTOMATION_TESTS
	ContentSubsystem = QuestContentSubsystemForTesting;
#endif
	if (!ContentSubsystem)
	{
		UGameInstance* GameInstance = GetGameInstance();
		ContentSubsystem = GameInstance ? GameInstance->GetSubsystem<UQuestContentSubsystem>() : nullptr;
	}
	if (!ContentSubsystem)
	{
		UE_LOG(LogTemp, Warning, TEXT("SetQuestSlotByID: QuestContentSubsystem not available."));
		return false;
	}

	FResolvedQuestContent Content;
	if (!ContentSubsystem->ResolveQuestContent(QuestID, Content))
	{
		UE_LOG(LogTemp, Warning, TEXT("SetQuestSlotByID: failed to resolve QuestID %s."), *QuestID.ToString());
		return false;
	}

	FNoticeQuest Quest;
	Quest.QuestID = QuestID;
	Quest.Title = Content.Title;
	Quest.QuestSummary = Content.QuestSummary;
	Quest.Description = Content.Description;
	Quest.QuestMeta = Content.QuestMeta;
	Quest.QuestLocation = Content.QuestLocation;
	Quest.QuestListIcon = Content.QuestListIcon;
	Quest.QuestDetailImage = Content.QuestDetailImage;
	Quest.QuestMapImage = Content.QuestMapImage;
	Quest.State = State;

	return SetQuestSlotData(SlotIndex, Quest);
}

bool ANoticeBoard::SetCommissionSlot(
	const int32 SlotIndex,
	UCommissionDefinition* Commission,
	const EQuestState State)
{
	if (!IsValid(Commission))
	{
		return false;
	}

	FString ValidationError;
	if (!Commission->ValidateDefinition(ValidationError))
	{
		UE_LOG(LogTemp, Warning, TEXT("SetCommissionSlot: invalid commission '%s': %s"),
			*GetNameSafe(Commission), *ValidationError);
		return false;
	}

	return SetQuestSlotData(SlotIndex, MakeNoticeQuestFromDefinition(Commission, State));
}

FNoticeQuest ANoticeBoard::MakeNoticeQuestFromDefinition(
	const UCommissionDefinition* Commission,
	const EQuestState State)
{
	FNoticeQuest Result;
	if (!IsValid(Commission))
	{
		return Result;
	}

	Result.QuestID = Commission->CommissionID;
	Result.Commission = const_cast<UCommissionDefinition*>(Commission);
	const FCommissionPresentation Presentation = Commission->GetResolvedPresentation();
	Result.Title = Presentation.Title;
	Result.QuestSummary = Presentation.Summary;
	Result.Description = Presentation.Description;
	Result.QuestMeta = Presentation.Meta;
	Result.QuestLocation = Presentation.Location;
	Result.QuestListIcon = Presentation.ListIcon;
	Result.QuestDetailImage = Presentation.DetailImage;
	Result.QuestMapImage = Presentation.MapImage;
	Result.State = State;
	return Result;
}

FQuestInfo ANoticeBoard::MakeQuestInfoFromNoticeQuest(const FNoticeQuest& Quest)
{
	FQuestInfo QuestInfo;
	QuestInfo.QuestID = Quest.QuestID;
	QuestInfo.QuestTitle = Quest.Title;
	QuestInfo.QuestSummary = Quest.QuestSummary;
	QuestInfo.QuestDescription = Quest.Description;
	QuestInfo.QuestMeta = Quest.QuestMeta;
	QuestInfo.QuestLocation = Quest.QuestLocation;
	if (Quest.Commission)
	{
		const FCommissionPresentation Presentation = Quest.Commission->GetResolvedPresentation();
		QuestInfo.QuestRequester = Presentation.Requester;
		QuestInfo.QuestReward = Presentation.Reward;
		QuestInfo.QuestSpecialRequirements = Quest.Commission->SpecialRequirements;
	}
	QuestInfo.QuestListIcon = Quest.QuestListIcon;
	QuestInfo.QuestDetailImage = Quest.QuestDetailImage;
	QuestInfo.QuestMapImage = Quest.QuestMapImage;

	switch (Quest.State)
	{
	case EQuestState::Available:
		QuestInfo.QuestState = EQuestRuntimeState::Available;
		break;
	case EQuestState::Accepted:
		QuestInfo.QuestState = EQuestRuntimeState::Accepted;
		break;
	case EQuestState::Completed:
	case EQuestState::TurnedIn:
		QuestInfo.QuestState = EQuestRuntimeState::Sealed;
		break;
	case EQuestState::Locked:
	default:
		QuestInfo.QuestState = EQuestRuntimeState::None;
		break;
	}

	return QuestInfo;
}

#if WITH_DEV_AUTOMATION_TESTS
void ANoticeBoard::SetQuestContentSubsystemForTesting(UQuestContentSubsystem* InContentSubsystem)
{
	QuestContentSubsystemForTesting = InContentSubsystem;
}
#endif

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
