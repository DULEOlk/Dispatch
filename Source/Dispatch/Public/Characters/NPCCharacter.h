#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Interface/InteractInterface.h"
#include "NPCCharacter.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class UNPCCommissionComponent;
class UNPCDialogueComponent;
class UNPCInfoComponent;
class UNPCRoutineComponent;
class UNPCStoryMemoryComponent;
class APlayerCharacter;
struct FHitResult;

UCLASS()
class DISPATCH_API ANPCCharacter : public ACharacter, public IInteractInterface
{
	GENERATED_BODY()

public:
	ANPCCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Components")
	UBoxComponent* InteractionBox;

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

	UPROPERTY(Transient, BlueprintReadOnly, Category = "NPC|Conversation")
	TObjectPtr<APlayerCharacter> ConversationPlayer;


	UFUNCTION(BlueprintCallable, Category = "NPC|Interaction")
	void InteractWithPlayer(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	void OpenDialogue(AActor* Interactor);

	UFUNCTION(BlueprintCallable, Category = "NPC|Info")
	void OpenNPCInfo();

	UFUNCTION(BlueprintCallable, Category = "NPC|Commission")
	bool TryAssignCommission(FName CommissionID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
	void EnterConversation(AActor* Interactor);


	UFUNCTION(BlueprintCallable, Category = "NPC|Conversation")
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
};
