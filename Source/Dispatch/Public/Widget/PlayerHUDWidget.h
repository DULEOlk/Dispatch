#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerHUDWidget.generated.h"

class ADayFlowManager;
class UGuideCommentWidget;
class USoundBase;
class UStoryHUDMessageWidget;
class UTextBlock;
class UWidget;

UCLASS()
class DISPATCH_API UPlayerHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD|Interaction")
	void ShowInteractPrompt(const FText& PromptText);

	UFUNCTION(BlueprintCallable, Category = "HUD|Interaction")
	void HideInteractPrompt();

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Status")
	void UpdateStoryDayDisplay(int32 CurrentDay, int32 MaxDays);

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Status")
	void ShowDayCountdown();

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Status")
	void HideDayCountdown();

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Status")
	void SetCurrentObjective(const FText& Objective);

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Status")
	void ClearCurrentObjective();

	UFUNCTION(BlueprintCallable, Category = "HUD|Guide Comment")
	bool PresentGuideComment(
		const FText& Text,
		float TypeSpeed = 0.04f,
		USoundBase* TypeSound = nullptr,
		int32 SoundEveryChars = 2,
		float TypeSoundVolume = 0.45f);

	UFUNCTION(BlueprintCallable, Category = "HUD|Guide Comment")
	void DismissGuideComment();

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Messages")
	bool ShowTutorialText(FText Message, float FadeInDuration = 0.2f);

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Messages")
	void BeginHideTutorialText(float FadeOutDuration = 0.35f);

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Messages")
	void FinishHideTutorialText();

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Messages")
	bool ShowStoryBanner(FText Message, float FadeInDuration = 0.2f);

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Messages")
	void BeginHideStoryBanner(float FadeOutDuration = 0.35f);

	UFUNCTION(BlueprintCallable, Category = "HUD|Story Messages")
	void FinishHideStoryBanner();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Interaction")
	TObjectPtr<UTextBlock> Text_InteractPrompt;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Story Status")
	TObjectPtr<UTextBlock> Text_Day;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Story Status")
	TObjectPtr<UTextBlock> Text_Objective;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Story Status")
	TObjectPtr<UWidget> DayTimePanel;

	/** Existing designer child name; resolved at runtime after WBP_CommentBox is reparented. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD|Guide Comment")
	FName GuideCommentWidgetName = TEXT("CommentBoxWidget");

	UPROPERTY(Transient, BlueprintReadOnly, Category = "HUD|Guide Comment")
	TObjectPtr<UGuideCommentWidget> GuideCommentPresenter;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Story Messages")
	TObjectPtr<UStoryHUDMessageWidget> TutorialCardWidget;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "HUD|Story Messages")
	TObjectPtr<UStoryHUDMessageWidget> StoryBannerWidget;

	/** The panel is permanent; this controls only whether its number starts revealed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD|Story Status")
	bool bShowDayCountdownByDefault = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD|Story Status|Animation", meta = (ClampMin = "0.0"))
	float RightStatusRevealDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD|Story Status|Animation")
	float RightStatusRevealOffsetX = 48.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD|Story Status|Audio")
	TObjectPtr<USoundBase> DayCountdownRevealSound = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HUD|Story Status|Audio")
	TObjectPtr<USoundBase> ObjectiveRevealSound = nullptr;

private:
	UFUNCTION()
	void HandleStoryDayStarted(int32 Day);

	UFUNCTION()
	void HandleStoryFinished();

	void BindToDayFlowManager();
	void UnbindFromDayFlowManager();
	void StartRightStatusReveal(UWidget* Widget, float OffsetX, USoundBase* Sound);
	void TickRightStatusReveal(UWidget* Widget, float& ElapsedTime, bool& bActive, float DeltaTime);
	void ResetRightStatusReveal(UWidget* Widget);

	bool bDayCountdownRevealed = false;
	float DayRevealElapsedTime = 0.0f;
	float ObjectiveRevealElapsedTime = 0.0f;
	bool bDayRevealActive = false;
	bool bObjectiveRevealActive = false;
	TWeakObjectPtr<ADayFlowManager> BoundDayFlowManager;
};
