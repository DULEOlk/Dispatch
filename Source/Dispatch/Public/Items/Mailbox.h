// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "Items/Item.h"
#include "Mailbox.generated.h"

class APlayerCharacter;
class UBoxComponent;
class UNiagaraComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mailbox|Letter")
	bool bHasLetter = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mailbox|Letter")
	FDispatchItemInfo LetterItemInfo;

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Mailbox|Interaction")
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION(BlueprintCallable, Category = "Mailbox|Letter")
	void SetHasLetter(bool bNewHasLetter);

	UFUNCTION(BlueprintCallable, Category = "Mailbox|Letter")
	void RefreshMailboxState();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APlayerCharacter>> InteractorsInRange;

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const;

	UFUNCTION(BlueprintImplementableEvent, Category = "Mailbox|Letter")
	void OnLetterTaken(AActor* Interactor, const FDispatchItemInfo& TakenLetterItemInfo);

	UFUNCTION(BlueprintImplementableEvent, Category = "Mailbox|Letter")
	void OnMailboxEmpty(AActor* Interactor);
};
