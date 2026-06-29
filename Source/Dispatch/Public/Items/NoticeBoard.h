#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "NoticeBoard.generated.h"

class APlayerCharacter;
class UBoxComponent;
class UCameraComponent;
class UNiagaraComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EQuestState : uint8
{
	Locked UMETA(DisplayName = "Locked"),
	Available UMETA(DisplayName = "Available"),
	Accepted UMETA(DisplayName = "Accepted"),
	Completed UMETA(DisplayName = "Completed"),
	TurnedIn UMETA(DisplayName = "TurnedIn")
};

USTRUCT(BlueprintType)
struct FNoticeQuest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName QuestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	EQuestState State = EQuestState::Locked;
};
UCLASS()
class DISPATCH_API ANoticeBoard : public AActor, public IInteractInterface
{
	GENERATED_BODY()

public:
	ANoticeBoard();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FNoticeQuest> QuestList;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	UNiagaraComponent* NoticeNiagara;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool HasAvailableQuest() const;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void RefreshNoticeState();

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool AcceptQuest(FName QuestID);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool AcceptFirstAvailableQuest();

protected:
	virtual void BeginPlay() override;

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
