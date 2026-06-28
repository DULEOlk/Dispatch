#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "NoticeBoard.generated.h"

class APlayerCharacter;
class UBoxComponent;
class UCameraComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

UCLASS()
class DISPATCH_API ANoticeBoard : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	ANoticeBoard();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NoticeBoard")
	UStaticMeshComponent* BoardMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NoticeBoard|Interaction")
	UBoxComponent* InteractionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NoticeBoard|Inspect")
	UCameraComponent* InspectCamera;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NoticeBoard|Interaction")
	FText InteractText;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APlayerCharacter>> InteractorsInRange;

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	bool IsInteractorInRange(const APlayerCharacter* PlayerCharacter) const;

public:
	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "NoticeBoard|Interaction")
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION(BlueprintCallable, Category = "NoticeBoard|Inspect")
	UCameraComponent* GetInspectCamera() const { return InspectCamera; }
};
