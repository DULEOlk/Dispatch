#pragma once

#include "CoreMinimal.h"
#include "Commission/CommissionTypes.h"
#include "GameFramework/Character.h"
#include "Interface/InteractInterface.h"
#include "NPCCharacter.generated.h"

class UBoxComponent;
class USphereComponent;
class UPrimitiveComponent;
class UNPCCommissionComponent;
class UNPCDialogueComponent;
class UNPCInfoComponent;
class UNPCRoutineComponent;
class UNPCStoryMemoryComponent;
class APlayerCharacter;
struct FHitResult;

UENUM(BlueprintType)
enum class ENPCBehaviorMode : uint8
{
	StoryLocked,
	FreeRoam,
	InConversation
};

UENUM(BlueprintType)
enum class ENPCProximityTalkState : uint8
{
	Idle,
	NoticedPlayer,
	ApproachingPlayer,
	WaitingForChoice,
	Cooldown
};

UCLASS()
class DISPATCH_API ANPCCharacter : public ACharacter, public IInteractInterface
{
	GENERATED_BODY()

public:
	ANPCCharacter();

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UBoxComponent* InteractionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	USphereComponent* VisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UNPCInfoComponent* NPCInfoComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UNPCDialogueComponent* NPCDialogueComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UNPCCommissionComponent* NPCCommissionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UNPCRoutineComponent* NPCRoutineComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UNPCStoryMemoryComponent* NPCStoryMemoryComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Behavior")
	ENPCBehaviorMode BehaviorMode = ENPCBehaviorMode::StoryLocked;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Behavior")
	ENPCProximityTalkState ProximityTalkState = ENPCProximityTalkState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Vision", meta = (ClampMin = "0.0"))
	float NoticeRadius = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Vision", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float VisionHalfAngle = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Vision", meta = (ClampMin = "0.0"))
	float ConversationRadius = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Vision", meta = (ClampMin = "0.0"))
	float LoseInterestRadius = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Story")
	bool bHasOfferedProximityStory = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "NPC|Conversation")
	TObjectPtr<APlayerCharacter> ConversationPlayer;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "NPC|Proximity")
	TObjectPtr<APlayerCharacter> ProximityTargetPlayer;

	UFUNCTION(BlueprintCallable, Category = "NPC|Interaction")
	void InteractWithPlayer(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	// DEPRECATED: Use UDialogueSubsystem::StartNPCInteraction() instead.
	void OpenDialogue(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	void OpenNPCInfo();

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	bool TryAssignCommission(FName CommissionID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	bool TryAssignCommissionInstance(const FCommissionInstance& Instance);

	UFUNCTION(BlueprintCallable, Category = "NPC|Behavior")
	void SetBehaviorMode(ENPCBehaviorMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "NPC|Proximity")
	// DEPRECATED: Proximity talk is now driven by StateTree / NPC Scene.
	bool TryNoticePlayer(APlayerCharacter* PlayerCharacter);

	UFUNCTION(BlueprintCallable, Category = "NPC|Proximity")
	// DEPRECATED: Proximity talk is now driven by StateTree / NPC Scene.
	void AbortProximityTalk();

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	// DEPRECATED: Use UDialogueSubsystem::StartNPCInteraction() for E-key interaction.
	void EnterConversation(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	// DEPRECATED: Proximity story offers are now driven by StateTree / NPC Scene.
	void StartProactiveStoryOffer(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	void ExitConversation();

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	void AcceptStoryOffer();

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	void DeclineStoryOffer();

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	void AskRecentEvent();

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	FText AskOutsideStory();

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	FText AskPersonalTalk();

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	void RequestCommissionUI();

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	FText GetCommissionOpinion(FName CommissionID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	FText GetSupplyResponse(FName CommissionID, const TArray<FName>& Supplies);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Dialogue")
	void OnOpenDialogue(AActor* Interactor);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Info")
	void OnOpenNPCInfo();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Commission")
	void OnCommissionAssigned(FName CommissionID);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|State")
	void OnNPCStateChanged();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Conversation")
	void OnEnterConversation(AActor* Interactor);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Conversation")
	void OnShowStoryOfferChoices();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Conversation")
	void OnHideStoryOfferChoices();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Conversation")
	void OnShowManualChoices();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Conversation")
	void OnExitConversation();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Conversation")
	void OnNPCSubtitleRequested(const FText& SpeakerName, const FText& Line);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Info")
	void OnRequestNPCInfo();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC|Commission")
	void OnRequestCommissionUI();

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	virtual void Interact(AActor* Interactor) override;

protected:
	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	UFUNCTION()
	void OnVisionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	bool CanStartProximityTalk(APlayerCharacter* PlayerCharacter) const;
	bool CanSeePlayer(APlayerCharacter* PlayerCharacter) const;
	void BeginApproachPlayer(APlayerCharacter* PlayerCharacter);
	void UpdateApproachPlayer(float DeltaTime);
	void FinishApproachAndShowChoices();

private:
	ENPCBehaviorMode BehaviorModeBeforeConversation = ENPCBehaviorMode::StoryLocked;
};
