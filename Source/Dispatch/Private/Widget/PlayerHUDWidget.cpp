#include "Widget/PlayerHUDWidget.h"

#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/StoryDirector.h"
#include "Widget/GuideCommentWidget.h"
#include "Widget/StoryHUDMessageWidget.h"
#include "Blueprint/WidgetTree.h"

void UPlayerHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	HideInteractPrompt();
	GuideCommentPresenter = WidgetTree
		? Cast<UGuideCommentWidget>(WidgetTree->FindWidget(GuideCommentWidgetName))
		: nullptr;
	if (!GuideCommentPresenter)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("PlayerHUDWidget could not resolve '%s' as a GuideCommentWidget. Reparent the child widget and keep this exact name."),
			*GuideCommentWidgetName.ToString());
	}
	BindToDayFlowManager();

	AStoryDirector* Director = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(GetWorld(), AStoryDirector::StaticClass()));
	if (Director)
	{
		bDayCountdownRevealed = bShowDayCountdownByDefault || Director->IsDayCountdownVisible();
		SetCurrentObjective(Director->GetCurrentObjective());
		if (bDayCountdownRevealed)
		{
			ShowDayCountdown();
		}
	}
	else
	{
		bDayCountdownRevealed = bShowDayCountdownByDefault;
		ClearCurrentObjective();
	}
}

void UPlayerHUDWidget::NativeDestruct()
{
	UnbindFromDayFlowManager();
	GuideCommentPresenter = nullptr;
	Super::NativeDestruct();
}

void UPlayerHUDWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickRightStatusReveal(Text_Day, DayRevealElapsedTime, bDayRevealActive, InDeltaTime);
	TickRightStatusReveal(Text_Objective, ObjectiveRevealElapsedTime, bObjectiveRevealActive, InDeltaTime);
}

void UPlayerHUDWidget::ShowInteractPrompt(const FText& PromptText)
{
	if (Text_InteractPrompt)
	{
		Text_InteractPrompt->SetText(PromptText);
		Text_InteractPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UPlayerHUDWidget::HideInteractPrompt()
{
	if (Text_InteractPrompt)
	{
		Text_InteractPrompt->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UPlayerHUDWidget::UpdateStoryDayDisplay(
	const int32 CurrentDay,
	const int32 MaxDays)
{
	const int32 Remaining =
		FMath::Clamp(MaxDays - CurrentDay + 1, 0, FMath::Max(0, MaxDays));
	const bool bShowPanel = MaxDays > 0;
	const bool bShowDayNumber = bDayCountdownRevealed && bShowPanel;
	if (Text_Day)
	{
		if (bShowPanel)
		{
			Text_Day->SetText(
				FText::FromString(FString::Printf(TEXT("%02d"), Remaining)));
		}
		Text_Day->SetVisibility(
			bShowDayNumber ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (DayTimePanel)
	{
		DayTimePanel->SetVisibility(
			bShowPanel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UPlayerHUDWidget::ShowDayCountdown()
{
	bDayCountdownRevealed = true;
	if (const ADayFlowManager* Flow = BoundDayFlowManager.Get())
	{
		UpdateStoryDayDisplay(Flow->CurrentDay, Flow->MaxDays);
	}
	StartRightStatusReveal(Text_Day, RightStatusRevealOffsetX, DayCountdownRevealSound);
}

void UPlayerHUDWidget::HideDayCountdown()
{
	bDayCountdownRevealed = false;
	if (Text_Day)
	{
		Text_Day->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (Text_Day)
	{
		Text_Day->SetVisibility(ESlateVisibility::Collapsed);
		ResetRightStatusReveal(Text_Day);
	}
}

void UPlayerHUDWidget::SetCurrentObjective(const FText& Objective)
{
	if (!Text_Objective)
	{
		return;
	}
	if (Objective.IsEmpty())
	{
		ClearCurrentObjective();
		return;
	}
	Text_Objective->SetText(Objective);
	Text_Objective->SetVisibility(ESlateVisibility::HitTestInvisible);
	StartRightStatusReveal(Text_Objective, RightStatusRevealOffsetX, ObjectiveRevealSound);
}

void UPlayerHUDWidget::ClearCurrentObjective()
{
	if (Text_Objective)
	{
		Text_Objective->SetText(FText::GetEmpty());
		Text_Objective->SetVisibility(ESlateVisibility::Collapsed);
		ResetRightStatusReveal(Text_Objective);
	}
}

void UPlayerHUDWidget::StartRightStatusReveal(
	UWidget* Widget,
	const float OffsetX,
	USoundBase* Sound)
{
	if (!Widget)
	{
		return;
	}

	Widget->SetRenderOpacity(0.0f);
	Widget->SetRenderTranslation(FVector2D(FMath::Abs(OffsetX), 0.0f));
	if (Widget == Text_Day)
	{
		DayRevealElapsedTime = 0.0f;
		bDayRevealActive = true;
	}
	else if (Widget == Text_Objective)
	{
		ObjectiveRevealElapsedTime = 0.0f;
		bObjectiveRevealActive = true;
	}
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

void UPlayerHUDWidget::TickRightStatusReveal(
	UWidget* Widget,
	float& ElapsedTime,
	bool& bActive,
	const float DeltaTime)
{
	if (!bActive || !Widget)
	{
		return;
	}

	ElapsedTime += FMath::Max(0.0f, DeltaTime);
	const float Alpha = RightStatusRevealDuration <= 0.0f
		? 1.0f
		: FMath::Clamp(ElapsedTime / RightStatusRevealDuration, 0.0f, 1.0f);
	Widget->SetRenderOpacity(Alpha);
	Widget->SetRenderTranslation(FVector2D((1.0f - Alpha) * FMath::Abs(RightStatusRevealOffsetX), 0.0f));
	if (Alpha >= 1.0f)
	{
		bActive = false;
	}
}

void UPlayerHUDWidget::ResetRightStatusReveal(UWidget* Widget)
{
	if (Widget)
	{
		Widget->SetRenderOpacity(1.0f);
		Widget->SetRenderTranslation(FVector2D::ZeroVector);
	}
	if (Widget == Text_Day)
	{
		bDayRevealActive = false;
		DayRevealElapsedTime = 0.0f;
	}
	else if (Widget == Text_Objective)
	{
		bObjectiveRevealActive = false;
		ObjectiveRevealElapsedTime = 0.0f;
	}
}

bool UPlayerHUDWidget::PresentGuideComment(
	const FText& Text,
	const float TypeSpeed,
	USoundBase* TypeSound,
	const int32 SoundEveryChars,
	const float TypeSoundVolume)
{
	if (!GuideCommentPresenter)
	{
		return false;
	}
	GuideCommentPresenter->PresentComment(
		Text,
		TypeSpeed,
		TypeSound,
		SoundEveryChars,
		TypeSoundVolume);
	return true;
}

void UPlayerHUDWidget::DismissGuideComment()
{
	if (GuideCommentPresenter)
	{
		GuideCommentPresenter->DismissComment();
	}
}

bool UPlayerHUDWidget::ShowTutorialText(
	FText Message,
	const float FadeInDuration)
{
	if (!TutorialCardWidget)
	{
		return false;
	}
	TutorialCardWidget->ShowMessage(Message, FadeInDuration);
	return true;
}

void UPlayerHUDWidget::BeginHideTutorialText(const float FadeOutDuration)
{
	if (TutorialCardWidget)
	{
		TutorialCardWidget->BeginHideMessage(FadeOutDuration);
	}
}

void UPlayerHUDWidget::FinishHideTutorialText()
{
	if (TutorialCardWidget)
	{
		TutorialCardWidget->FinishHideMessage();
	}
}

bool UPlayerHUDWidget::ShowStoryBanner(
	FText Message,
	const float FadeInDuration)
{
	if (!StoryBannerWidget)
	{
		return false;
	}
	StoryBannerWidget->ShowMessage(Message, FadeInDuration);
	return true;
}

void UPlayerHUDWidget::BeginHideStoryBanner(const float FadeOutDuration)
{
	if (StoryBannerWidget)
	{
		StoryBannerWidget->BeginHideMessage(FadeOutDuration);
	}
}

void UPlayerHUDWidget::FinishHideStoryBanner()
{
	if (StoryBannerWidget)
	{
		StoryBannerWidget->FinishHideMessage();
	}
}

void UPlayerHUDWidget::HandleStoryDayStarted(const int32 Day)
{
	if (const ADayFlowManager* Flow = BoundDayFlowManager.Get())
	{
		UpdateStoryDayDisplay(Day, Flow->MaxDays);
		if (bDayCountdownRevealed)
		{
			StartRightStatusReveal(Text_Day, RightStatusRevealOffsetX, DayCountdownRevealSound);
		}
	}
}

void UPlayerHUDWidget::HandleStoryFinished()
{
	if (const ADayFlowManager* Flow = BoundDayFlowManager.Get())
	{
		UpdateStoryDayDisplay(Flow->MaxDays + 1, Flow->MaxDays);
	}
}

void UPlayerHUDWidget::BindToDayFlowManager()
{
	UnbindFromDayFlowManager();
	ADayFlowManager* Flow = Cast<ADayFlowManager>(
		UGameplayStatics::GetActorOfClass(GetWorld(), ADayFlowManager::StaticClass()));
	if (!Flow)
	{
		UpdateStoryDayDisplay(0, 7);
		return;
	}
	BoundDayFlowManager = Flow;
	Flow->OnDayStarted.AddUniqueDynamic(this, &UPlayerHUDWidget::HandleStoryDayStarted);
	Flow->OnSevenDaysFinished.AddUniqueDynamic(this, &UPlayerHUDWidget::HandleStoryFinished);
	UpdateStoryDayDisplay(Flow->CurrentDay, Flow->MaxDays);
}

void UPlayerHUDWidget::UnbindFromDayFlowManager()
{
	if (ADayFlowManager* Flow = BoundDayFlowManager.Get())
	{
		Flow->OnDayStarted.RemoveDynamic(this, &UPlayerHUDWidget::HandleStoryDayStarted);
		Flow->OnSevenDaysFinished.RemoveDynamic(this, &UPlayerHUDWidget::HandleStoryFinished);
	}
	BoundDayFlowManager.Reset();
}
