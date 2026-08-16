// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "Story/State/StoryStateTypes.h"
#include "Mailbox.generated.h"

class APlayerCharacter;
class UBoxComponent;
class UNiagaraComponent;
class UPrimitiveComponent;
class UStoryNavigationTargetComponent;
class UStaticMeshComponent;
class ULetterDefinition;
class ULetterWidgetBase;
struct FHitResult;

UCLASS(Blueprintable)
class DISPATCH_API AMailbox : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	AMailbox();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox")
	UStaticMeshComponent* MailboxMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox|Interaction")
	UBoxComponent* InteractionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox|Letter")
	UNiagaraComponent* LetterNiagara;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox|Story")
	TObjectPtr<UStoryNavigationTargetComponent> StoryNavigationTarget;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox|Letter")
	bool bHasLetter = false;

	/** Direct letter content used by new Story: Deliver Letter nodes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mailbox|Letter")
	TObjectPtr<ULetterDefinition> CurrentLetter = nullptr;

	/** Widget Blueprint used to present directly delivered letter definitions. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mailbox|Letter UI")
	TSubclassOf<ULetterWidgetBase> LetterWidgetClass;

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Mailbox|Interaction")
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION(BlueprintCallable, Category = "Mailbox|Letter")
	void RefreshMailboxState();

	UFUNCTION(BlueprintCallable, Category = "Mailbox|Letter")
	bool DeliverLetter(ULetterDefinition* Letter);

	/** Called by the letter UI when the player closes a directly delivered letter. */
	UFUNCTION(BlueprintCallable, Category = "Mailbox|Letter")
	bool CompleteLetterReading(APlayerCharacter* Reader);

	/** Builds the generic signal used for every opened letter. */
	static FStorySignal BuildLetterOpenedSignal(FName LetterID);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APlayerCharacter>> InteractorsInRange;

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const;
	bool TryOpenLetterWidget(APlayerCharacter* Reader);
	void SetHasLetter(bool bNewHasLetter);

	UPROPERTY(Transient)
	TObjectPtr<ULetterWidgetBase> ActiveLetterWidget = nullptr;

	UFUNCTION(BlueprintImplementableEvent, Category = "Mailbox|Letter")
	void OnLetterOpened(AActor* Interactor, ULetterDefinition* Letter);

	UFUNCTION(BlueprintImplementableEvent, Category = "Mailbox|Letter")
	void OnMailboxEmpty(AActor* Interactor);
};
