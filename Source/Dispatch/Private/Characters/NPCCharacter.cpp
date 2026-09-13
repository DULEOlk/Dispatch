#include "Characters/NPCCharacter.h"

#include "AIController.h"
#include "Characters/PlayerCharacter.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Component/NPCStoryMemoryComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/GameInstance.h"
#include "Quest/DialogueSubsystem.h"

namespace
{
FText GetNPCSpeakerName(const ANPCCharacter* NPC)
{
	if (NPC && NPC->NPCInfoComponent && !NPC->NPCInfoComponent->NPCInfo.DisplayName.IsEmpty())
	{
		return NPC->NPCInfoComponent->NPCInfo.DisplayName;
	}

	return NPC ? FText::FromString(NPC->GetName()) : FText::GetEmpty();
}

FText GetDialogueLineOrFallback(const UNPCDialogueComponent* DialogueComponent, ENPCDialogueContext Context, const FText& Fallback)
{
	if (!DialogueComponent)
	{
		return Fallback;
	}

	const FText Line = DialogueComponent->GetDialogueLine(Context);
	if (Line.IsEmpty() || Line.ToString() == TEXT("..."))
	{
		return Fallback;
	}

	return Line;
}
}

ANPCCharacter::ANPCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(GetRootComponent());
	InteractionBox->SetBoxExtent(FVector(250.0f, 250.0f, 160.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &ANPCCharacter::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &ANPCCharacter::OnInteractionBoxEndOverlap);

	VisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("VisionSphere"));
	VisionSphere->SetupAttachment(GetRootComponent());
	VisionSphere->SetSphereRadius(NoticeRadius);
	VisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	VisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	VisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	VisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	VisionSphere->SetGenerateOverlapEvents(true);
	VisionSphere->OnComponentBeginOverlap.AddDynamic(this, &ANPCCharacter::OnVisionSphereBeginOverlap);

	NPCInfoComponent = CreateDefaultSubobject<UNPCInfoComponent>(TEXT("NPCInfoComponent"));
	NPCDialogueComponent = CreateDefaultSubobject<UNPCDialogueComponent>(TEXT("NPCDialogueComponent"));
	NPCCommissionComponent = CreateDefaultSubobject<UNPCCommissionComponent>(TEXT("NPCCommissionComponent"));
	NPCRoutineComponent = CreateDefaultSubobject<UNPCRoutineComponent>(TEXT("NPCRoutineComponent"));
	NPCStoryMemoryComponent = CreateDefaultSubobject<UNPCStoryMemoryComponent>(TEXT("NPCStoryMemoryComponent"));
}

void ANPCCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (ProximityTalkState == ENPCProximityTalkState::ApproachingPlayer)
	{
		UpdateApproachPlayer(DeltaTime);
	}
}

void ANPCCharacter::InteractWithPlayer(AActor* Interactor)
{
	UGameInstance* GameInstance = GetGameInstance();
	UDialogueSubsystem* DialogueSubsystem = GameInstance ? GameInstance->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (DialogueSubsystem && DialogueSubsystem->StartNPCInteraction(this))
	{
		return;
	}

	// Fallback: old-style conversation
	EnterConversation(Interactor);
}

// DEPRECATED: Use StartNPCInteraction through DialogueSubsystem instead.
void ANPCCharacter::OpenDialogue(AActor* Interactor)
{
	EnterConversation(Interactor);
	OnOpenDialogue(Interactor);
}

void ANPCCharacter::OpenNPCInfo()
{
	OnOpenNPCInfo();
	OnRequestNPCInfo();
}

bool ANPCCharacter::TryAssignCommission(FName CommissionID)
{
	if (!NPCCommissionComponent || !NPCCommissionComponent->AssignCommission(CommissionID))
	{
		return false;
	}

	if (NPCRoutineComponent)
	{
		NPCRoutineComponent->SetRoutineState(ENPCRoutineState::OnCommission);
	}
	if (NPCInfoComponent)
	{
		NPCInfoComponent->SetCurrentState(ENPCCurrentState::OnCommission);
	}

	OnNPCStateChanged();
	OnCommissionAssigned(CommissionID);
	return true;
}

bool ANPCCharacter::TryAssignCommissionInstance(const FCommissionInstance& Instance)
{
	if (!NPCCommissionComponent || !NPCCommissionComponent->AssignCommission(Instance))
	{
		return false;
	}

	if (NPCRoutineComponent)
	{
		NPCRoutineComponent->SetRoutineState(ENPCRoutineState::OnCommission);
	}
	if (NPCInfoComponent)
	{
		NPCInfoComponent->SetCurrentState(ENPCCurrentState::OnCommission);
	}

	OnNPCStateChanged();
	OnCommissionAssigned(Instance.CommissionID);
	return true;
}

void ANPCCharacter::SetBehaviorMode(ENPCBehaviorMode NewMode)
{
	if (BehaviorMode == NewMode)
	{
		return;
	}

	if (NewMode == ENPCBehaviorMode::StoryLocked)
	{
		AbortProximityTalk();
	}

	BehaviorMode = NewMode;
}

bool ANPCCharacter::TryNoticePlayer(APlayerCharacter* PlayerCharacter)
{
	if (!CanStartProximityTalk(PlayerCharacter) || !CanSeePlayer(PlayerCharacter))
	{
		return false;
	}

	bHasOfferedProximityStory = true;
	ProximityTargetPlayer = PlayerCharacter;
	ProximityTalkState = ENPCProximityTalkState::NoticedPlayer;

	const FText Line = NPCStoryMemoryComponent
		? NPCStoryMemoryComponent->GetAvailableHook(0)
		: FText::FromString(TEXT("\u6211\u6709\u4E9B\u8BDD\u60F3\u8DDF\u4F60\u8BF4\u3002"));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	BeginApproachPlayer(PlayerCharacter);
	return true;
}

void ANPCCharacter::AbortProximityTalk()
{
	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	ProximityTargetPlayer = nullptr;
	ProximityTalkState = ENPCProximityTalkState::Idle;

	if (BehaviorMode == ENPCBehaviorMode::InConversation)
	{
		BehaviorMode = BehaviorModeBeforeConversation;
	}
}

void ANPCCharacter::EnterConversation(AActor* Interactor)
{
	BehaviorModeBeforeConversation = BehaviorMode;
	BehaviorMode = ENPCBehaviorMode::InConversation;
	ProximityTalkState = ENPCProximityTalkState::WaitingForChoice;

	ConversationPlayer = Cast<APlayerCharacter>(Interactor);
	if (ConversationPlayer)
	{
		ConversationPlayer->EnterNPCDialogueMode(nullptr);
	}

	if (NPCRoutineComponent)
	{
		NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Talking);
	}

	OnEnterConversation(Interactor);
	OnShowManualChoices();
}

void ANPCCharacter::StartProactiveStoryOffer(AActor* Interactor)
{
	BehaviorModeBeforeConversation = BehaviorMode;
	BehaviorMode = ENPCBehaviorMode::InConversation;
	ProximityTalkState = ENPCProximityTalkState::WaitingForChoice;

	ConversationPlayer = Cast<APlayerCharacter>(Interactor);
	if (ConversationPlayer)
	{
		ConversationPlayer->EnterNPCDialogueMode(nullptr);
	}

	if (NPCRoutineComponent)
	{
		NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Talking);
	}

	const FText Line = NPCStoryMemoryComponent
		? NPCStoryMemoryComponent->GetAvailableHook(0)
		: FText::FromString(TEXT("\u6211\u6709\u4E9B\u4E8B\u60F3\u544A\u8BC9\u4F60\u3002"));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	OnShowStoryOfferChoices();
}

void ANPCCharacter::ExitConversation()
{
	const FText Line = NPCDialogueComponent ? NPCDialogueComponent->GetDialogueLine(ENPCDialogueContext::Goodbye) : FText::FromString(TEXT("..."));
	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);

	if (NPCRoutineComponent)
	{
		const bool bIsOnCommission = NPCCommissionComponent && NPCCommissionComponent->GetCommissionState() == ENPCCommissionState::OnCommission;
		NPCRoutineComponent->SetRoutineState(bIsOnCommission ? ENPCRoutineState::OnCommission : ENPCRoutineState::Idle);
	}

	OnExitConversation();
	if (ConversationPlayer)
	{
		ConversationPlayer->ExitNPCDialogueMode();
		ConversationPlayer = nullptr;
	}

	ProximityTargetPlayer = nullptr;
	ProximityTalkState = ENPCProximityTalkState::Idle;
	BehaviorMode = BehaviorModeBeforeConversation;
}

void ANPCCharacter::AcceptStoryOffer()
{
	const FText Line = NPCStoryMemoryComponent
		? NPCStoryMemoryComponent->GetAvailableStory(0)
		: FText::FromString(TEXT("\u6211\u73B0\u5728\u8FD8\u6CA1\u6709\u66F4\u591A\u6D88\u606F\u3002"));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	OnHideStoryOfferChoices();
	if (ConversationPlayer)
	{
		ConversationPlayer->ExitNPCDialogueMode();
		ConversationPlayer = nullptr;
	}

	ProximityTargetPlayer = nullptr;
	ProximityTalkState = ENPCProximityTalkState::Idle;
	BehaviorMode = BehaviorModeBeforeConversation;
}

void ANPCCharacter::DeclineStoryOffer()
{
	const FText Line = GetDialogueLineOrFallback(
		NPCDialogueComponent,
		ENPCDialogueContext::StoryDeclined,
		FText::FromString(TEXT("\u90A3\u5C31\u7B49\u4F60\u6709\u7A7A\u518D\u8BF4\u3002")));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	OnHideStoryOfferChoices();
	if (ConversationPlayer)
	{
		ConversationPlayer->ExitNPCDialogueMode();
		ConversationPlayer = nullptr;
	}

	ProximityTargetPlayer = nullptr;
	ProximityTalkState = ENPCProximityTalkState::Idle;
	BehaviorMode = BehaviorModeBeforeConversation;
}

void ANPCCharacter::AskRecentEvent()
{
	const FText Line = NPCStoryMemoryComponent
		? NPCStoryMemoryComponent->GetAvailableStory(0)
		: FText::FromString(TEXT("\u6211\u73B0\u5728\u8FD8\u6CA1\u6709\u66F4\u591A\u6D88\u606F\u3002"));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
}

FText ANPCCharacter::AskOutsideStory()
{
	const FText Line = NPCStoryMemoryComponent
		? NPCStoryMemoryComponent->GetAvailableStory(0)
		: FText::FromString(TEXT("\u6211\u73B0\u5728\u8FD8\u6CA1\u6709\u66F4\u591A\u6D88\u606F\u3002"));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	return Line;
}

FText ANPCCharacter::AskPersonalTalk()
{
	const FText Line = NPCDialogueComponent ? NPCDialogueComponent->GetDialogueLine(ENPCDialogueContext::AskPersonal) : FText::FromString(TEXT("..."));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	return Line;
}

void ANPCCharacter::RequestCommissionUI()
{
	const FText Line = NPCDialogueComponent ? NPCDialogueComponent->GetDialogueLine(ENPCDialogueContext::CommissionIntro) : FText::FromString(TEXT("..."));

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	OnRequestCommissionUI();
}

FText ANPCCharacter::GetCommissionOpinion(FName CommissionID)
{
	FText Line;
	if (!NPCCommissionComponent || NPCCommissionComponent->GetCommissionState() != ENPCCommissionState::Available)
	{
		Line = FText::FromString(TEXT("\u6211\u73B0\u5728\u6CA1\u529E\u6CD5\u63A5\u65B0\u7684\u59D4\u6258\u3002"));
	}
	else
	{
		Line = NPCDialogueComponent ? NPCDialogueComponent->GetDialogueLine(ENPCDialogueContext::CommissionOpinion) : FText::FromString(TEXT("..."));
	}

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	return Line;
}

FText ANPCCharacter::GetSupplyResponse(FName CommissionID, const TArray<FName>& Supplies)
{
	FText Line;
	if (Supplies.Contains(TEXT("Medicine")))
	{
		Line = FText::FromString(TEXT("\u6709\u836F\u7684\u8BDD\uFF0C\u6211\u4F1A\u5B89\u5FC3\u5F88\u591A\u3002"));
	}
	else if (Supplies.Contains(TEXT("Food")))
	{
		Line = FText::FromString(TEXT("\u8DEF\u4E0A\u81F3\u5C11\u4E0D\u7528\u6D6A\u8D39\u65F6\u95F4\u627E\u5403\u7684\u3002"));
	}
	else if (Supplies.IsEmpty())
	{
		Line = FText::FromString(TEXT("\u5C31\u8FD9\u6837\u51FA\u53D1\uFF1F\u8FD9\u53EF\u4E0D\u7B97\u7A33\u59A5\u3002"));
	}
	else
	{
		Line = NPCDialogueComponent ? NPCDialogueComponent->GetDialogueLine(ENPCDialogueContext::SupplyResponse) : FText::FromString(TEXT("..."));
	}

	OnNPCSubtitleRequested(GetNPCSpeakerName(this), Line);
	return Line;
}

FText ANPCCharacter::GetInteractText_Implementation() const
{
	return FText::FromString(TEXT("E \u8BF4\u8BDD"));
}

void ANPCCharacter::Interact(AActor* Interactor)
{
	InteractWithPlayer(Interactor);
}

void ANPCCharacter::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	TScriptInterface<IInteractInterface> NPCInteractable;
	NPCInteractable.SetObject(this);
	NPCInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(NPCInteractable);
}

void ANPCCharacter::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->ClearCurrentInteractable(this);
}

void ANPCCharacter::OnVisionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// DEPRECATED: Proximity talk is now driven by StateTree / NPC Scene.
	// This callback is disabled to prevent the old VisionSphere-based trigger.
	return;

	/*
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	TryNoticePlayer(PlayerCharacter);
	*/
}

bool ANPCCharacter::CanStartProximityTalk(APlayerCharacter* PlayerCharacter) const
{
	return PlayerCharacter
		&& BehaviorMode == ENPCBehaviorMode::FreeRoam
		&& ProximityTalkState == ENPCProximityTalkState::Idle
		&& !bHasOfferedProximityStory
		&& !PlayerCharacter->IsInNPCDialogueMode();
}

bool ANPCCharacter::CanSeePlayer(APlayerCharacter* PlayerCharacter) const
{
	if (!PlayerCharacter)
	{
		return false;
	}

	const FVector ToPlayer = PlayerCharacter->GetActorLocation() - GetActorLocation();
	if (ToPlayer.SizeSquared() > FMath::Square(NoticeRadius))
	{
		return false;
	}

	const FVector DirectionToPlayer = ToPlayer.GetSafeNormal();
	if (DirectionToPlayer.IsNearlyZero())
	{
		return true;
	}

	const float Dot = FVector::DotProduct(GetActorForwardVector(), DirectionToPlayer);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(VisionHalfAngle));
	return Dot >= MinDot;
}

void ANPCCharacter::BeginApproachPlayer(APlayerCharacter* PlayerCharacter)
{
	if (!PlayerCharacter)
	{
		AbortProximityTalk();
		return;
	}

	ProximityTargetPlayer = PlayerCharacter;
	ProximityTalkState = ENPCProximityTalkState::ApproachingPlayer;

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->MoveToActor(PlayerCharacter, ConversationRadius);
	}
}

void ANPCCharacter::UpdateApproachPlayer(float DeltaTime)
{
	if (!ProximityTargetPlayer)
	{
		AbortProximityTalk();
		return;
	}

	const float DistanceSquared = FVector::DistSquared(GetActorLocation(), ProximityTargetPlayer->GetActorLocation());
	if (DistanceSquared > FMath::Square(LoseInterestRadius))
	{
		AbortProximityTalk();
		return;
	}

	if (DistanceSquared <= FMath::Square(ConversationRadius))
	{
		FinishApproachAndShowChoices();
	}
}

void ANPCCharacter::FinishApproachAndShowChoices()
{
	if (!ProximityTargetPlayer)
	{
		AbortProximityTalk();
		return;
	}

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	BehaviorModeBeforeConversation = BehaviorMode;
	BehaviorMode = ENPCBehaviorMode::InConversation;
	ProximityTalkState = ENPCProximityTalkState::WaitingForChoice;
	ConversationPlayer = ProximityTargetPlayer;

	ConversationPlayer->EnterNPCDialogueMode(nullptr);

	if (NPCRoutineComponent)
	{
		NPCRoutineComponent->SetRoutineState(ENPCRoutineState::Talking);
	}

	OnShowStoryOfferChoices();
}
