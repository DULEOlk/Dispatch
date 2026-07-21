#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StoryHUDMessageComponent.generated.h"

class UPlayerHUDWidget;
class USoundBase;

UENUM(BlueprintType)
enum class EStoryHUDMessageChannel : uint8
{
	Tutorial,
	StoryBanner
};

USTRUCT()
struct FStoryHUDMessageRequest
{
	GENERATED_BODY()

	int32 Handle = INDEX_NONE;

	UPROPERTY()
	FText Text;

	UPROPERTY()
	TObjectPtr<USoundBase> Sound = nullptr;

	float Duration = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FStoryHUDMessageFinishedSignature,
	EStoryHUDMessageChannel,
	Channel,
	int32,
	RequestHandle);

/**
 * Owns the two non-blocking story HUD channels. Blueprint widgets only provide
 * fixed layout; this component owns opacity fades, timing, and FIFO queues.
 */
UCLASS(ClassGroup = (Story), meta = (BlueprintSpawnableComponent))
class DISPATCH_API UStoryHUDMessageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStoryHUDMessageComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|HUD Message", meta = (ClampMin = "0.01"))
	float DefaultTutorialDuration = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|HUD Message", meta = (ClampMin = "0.01"))
	float DefaultStoryBannerDuration = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|HUD Message|Audio")
	TObjectPtr<USoundBase> DefaultTutorialSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|HUD Message|Audio")
	TObjectPtr<USoundBase> DefaultStoryBannerSound = nullptr;
	float FadeInDuration = 0.2f;

	/** Must match the hide animation duration used by both fixed-layout widgets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|HUD Message", meta = (ClampMin = "0.0"))
	float FadeOutDuration = 0.35f;

	UPROPERTY(BlueprintAssignable, Category = "Story|HUD Message")
	FStoryHUDMessageFinishedSignature OnMessageFinished;

	UFUNCTION(BlueprintCallable, Category = "Story|HUD Message")
	int32 ShowTutorialText(FText Message, float DurationOverride = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "Story|HUD Message")
	int32 ShowStoryBanner(FText Message, USoundBase* Sound, float DurationOverride = 0.0f);

	UFUNCTION(BlueprintPure, Category = "Story|HUD Message")
	bool IsRequestPending(int32 RequestHandle) const;

	UFUNCTION(BlueprintCallable, Category = "Story|HUD Message")
	void ClearMessages();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	int32 EnqueueMessage(EStoryHUDMessageChannel Channel, FText Message, USoundBase* Sound, float DurationOverride);
	bool StartNextMessage(EStoryHUDMessageChannel Channel);
	bool PresentActiveMessage(EStoryHUDMessageChannel Channel);
	void BeginHideActiveMessage(EStoryHUDMessageChannel Channel);
	void FinishActiveMessage(EStoryHUDMessageChannel Channel);

	UPlayerHUDWidget* ResolvePlayerHUD() const;
	TArray<FStoryHUDMessageRequest>& GetQueue(EStoryHUDMessageChannel Channel);
	FStoryHUDMessageRequest& GetActiveRequest(EStoryHUDMessageChannel Channel);
	bool& GetActiveFlag(EStoryHUDMessageChannel Channel);
	FTimerHandle& GetHoldTimer(EStoryHUDMessageChannel Channel);
	FTimerHandle& GetFadeTimer(EStoryHUDMessageChannel Channel);

	UPROPERTY(Transient)
	TArray<FStoryHUDMessageRequest> TutorialQueue;

	UPROPERTY(Transient)
	TArray<FStoryHUDMessageRequest> StoryBannerQueue;

	UPROPERTY(Transient)
	FStoryHUDMessageRequest ActiveTutorial;

	UPROPERTY(Transient)
	FStoryHUDMessageRequest ActiveStoryBanner;

	UPROPERTY(Transient)
	TSet<int32> PendingRequestHandles;

	bool bTutorialActive = false;
	bool bStoryBannerActive = false;
	int32 NextRequestHandle = 1;
	FTimerHandle TutorialHoldTimer;
	FTimerHandle TutorialFadeTimer;
	FTimerHandle StoryBannerHoldTimer;
	FTimerHandle StoryBannerFadeTimer;
};
