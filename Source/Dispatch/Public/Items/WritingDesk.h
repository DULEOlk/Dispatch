#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "Writing/DailyWritingTypes.h"
#include "WritingDesk.generated.h"

class APlayerCharacter;
class UBoxComponent;
class UCameraComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class DISPATCH_API AWritingDesk : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	AWritingDesk();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WritingDesk")
	TObjectPtr<UStaticMeshComponent> DeskMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WritingDesk|Interaction")
	TObjectPtr<UBoxComponent> InteractionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WritingDesk|Inspect")
	TObjectPtr<UCameraComponent> InspectCamera;

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "WritingDesk|Interaction")
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "WritingDesk|UI", meta = (DisplayName = "On Writing Session Started"))
	void OnWritingSessionStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "WritingDesk|UI", meta = (DisplayName = "On Writing Session Ended"))
	void OnWritingSessionEnded();

	UFUNCTION(BlueprintCallable, Category = "WritingDesk")
	bool SubmitDailyWriting(FSubmittedDailyRecord& OutRecord);

	UFUNCTION(BlueprintPure, Category = "WritingDesk")
	bool CanStartWritingSession() const;

	UFUNCTION(BlueprintCallable, Category = "WritingDesk",
		meta = (DeprecatedFunction, DeprecationMessage = "Use SubmitDailyWriting. This function now forwards to the daily writing system."))
	void SubmitWritingCompleteSignal();

protected:
	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APlayerCharacter>> InteractorsInRange;

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const;
};
