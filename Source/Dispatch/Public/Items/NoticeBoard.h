#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "Quest/QuestTypes.h"
#include "NoticeBoard.generated.h"

class APlayerCharacter;
class UCommissionDefinition;
class UBoxComponent;
class UCameraComponent;
class UNiagaraComponent;
class UPrimitiveComponent;
class UQuestContentSubsystem;
class UStaticMeshComponent;
class UTexture2D;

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Commission")
	TObjectPtr<UCommissionDefinition> Commission = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook", meta = (MultiLine = "true"))
	FText QuestSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText QuestMeta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	FText QuestLocation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestListIcon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestDetailImage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Notebook")
	TSoftObjectPtr<UTexture2D> QuestMapImage;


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

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Quest")
	TArray<TObjectPtr<AActor>> QuestNoticeActors;

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void RefreshQuestNoticeActors();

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

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool SetQuestSlotData(int32 SlotIndex, const FNoticeQuest& Quest);

	UFUNCTION(BlueprintCallable, Category = "Quest", meta = (DeprecatedFunction,
		DeprecationMessage = "Legacy quest ID lookup. Use SetCommissionSlot with a UCommissionDefinition."))
	bool SetQuestSlotByID(int32 SlotIndex, FName QuestID, EQuestState State);

	UFUNCTION(BlueprintCallable, Category = "Commission")
	bool SetCommissionSlot(int32 SlotIndex, UCommissionDefinition* Commission, EQuestState State);

	UFUNCTION(BlueprintPure, Category = "Quest")
	static FQuestInfo MakeQuestInfoFromNoticeQuest(const FNoticeQuest& Quest);

	UFUNCTION(BlueprintPure, Category = "Commission")
	static FNoticeQuest MakeNoticeQuestFromDefinition(const UCommissionDefinition* Commission, EQuestState State);

#if WITH_DEV_AUTOMATION_TESTS
	void SetQuestContentSubsystemForTesting(UQuestContentSubsystem* InContentSubsystem);
#endif

	UFUNCTION(BlueprintImplementableEvent, Category = "Quest", meta = (DisplayName = "On Quest Slot Updated"))
	void OnQuestSlotUpdated(int32 SlotIndex, const FNoticeQuest& Quest);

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

	static constexpr int32 MaxQuestSlots = 3;

	UPROPERTY(Transient)
	TObjectPtr<UQuestContentSubsystem> QuestContentSubsystemForTesting;

public:
	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "NoticeBoard|Interaction")
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION(BlueprintCallable, Category = "NoticeBoard|Inspect")
	UCameraComponent* GetInspectCamera() const { return InspectCamera; }
};
