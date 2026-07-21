#include "Component/StoryHUDMessageComponent.h"

#include "Controller/DispatchPlayerController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Widget/PlayerHUDWidget.h"

UStoryHUDMessageComponent::UStoryHUDMessageComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UStoryHUDMessageComponent::ShowTutorialText(FText Message, const float DurationOverride)
{
	return EnqueueMessage(EStoryHUDMessageChannel::Tutorial, MoveTemp(Message), nullptr, DurationOverride);
}

int32 UStoryHUDMessageComponent::ShowStoryBanner(
	FText Message,
	USoundBase* Sound,
	const float DurationOverride)
{
	return EnqueueMessage(EStoryHUDMessageChannel::StoryBanner, MoveTemp(Message), Sound, DurationOverride);
}

bool UStoryHUDMessageComponent::IsRequestPending(const int32 RequestHandle) const
{
	return RequestHandle > 0 && PendingRequestHandles.Contains(RequestHandle);
}

void UStoryHUDMessageComponent::ClearMessages()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TutorialHoldTimer);
		World->GetTimerManager().ClearTimer(TutorialFadeTimer);
		World->GetTimerManager().ClearTimer(StoryBannerHoldTimer);
		World->GetTimerManager().ClearTimer(StoryBannerFadeTimer);
	}

	if (UPlayerHUDWidget* HUD = ResolvePlayerHUD())
	{
		HUD->FinishHideTutorialText();
		HUD->FinishHideStoryBanner();
	}

	TutorialQueue.Reset();
	StoryBannerQueue.Reset();
	ActiveTutorial = FStoryHUDMessageRequest();
	ActiveStoryBanner = FStoryHUDMessageRequest();
	PendingRequestHandles.Reset();
	bTutorialActive = false;
	bStoryBannerActive = false;
}

void UStoryHUDMessageComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearMessages();
	Super::EndPlay(EndPlayReason);
}

int32 UStoryHUDMessageComponent::EnqueueMessage(
	const EStoryHUDMessageChannel Channel,
	FText Message,
	USoundBase* Sound,
	const float DurationOverride)
{
	if (Message.IsEmpty() || !ResolvePlayerHUD())
	{
		return INDEX_NONE;
	}

	FStoryHUDMessageRequest Request;
	Request.Handle = NextRequestHandle++;
	Request.Text = MoveTemp(Message);
	Request.Sound = Sound ? Sound : (Channel == EStoryHUDMessageChannel::Tutorial
		? DefaultTutorialSound.Get()
		: DefaultStoryBannerSound.Get());
	const float DefaultDuration = Channel == EStoryHUDMessageChannel::Tutorial
		? DefaultTutorialDuration
		: DefaultStoryBannerDuration;
	Request.Duration = FMath::Max(0.01f, DurationOverride > 0.0f ? DurationOverride : DefaultDuration);

	const int32 RequestHandle = Request.Handle;
	GetQueue(Channel).Add(MoveTemp(Request));
	PendingRequestHandles.Add(RequestHandle);

	if (!GetActiveFlag(Channel))
	{
		StartNextMessage(Channel);
	}

	return PendingRequestHandles.Contains(RequestHandle) ? RequestHandle : INDEX_NONE;
}

bool UStoryHUDMessageComponent::StartNextMessage(const EStoryHUDMessageChannel Channel)
{
	TArray<FStoryHUDMessageRequest>& Queue = GetQueue(Channel);
	bool& bChannelActive = GetActiveFlag(Channel);
	if (bChannelActive)
	{
		return true;
	}

	while (!Queue.IsEmpty())
	{
		GetActiveRequest(Channel) = MoveTemp(Queue[0]);
		Queue.RemoveAt(0);
		bChannelActive = true;

		if (PresentActiveMessage(Channel))
		{
			return true;
		}

		PendingRequestHandles.Remove(GetActiveRequest(Channel).Handle);
		GetActiveRequest(Channel) = FStoryHUDMessageRequest();
		bChannelActive = false;
	}

	return false;
}

bool UStoryHUDMessageComponent::PresentActiveMessage(const EStoryHUDMessageChannel Channel)
{
	UPlayerHUDWidget* HUD = ResolvePlayerHUD();
	UWorld* World = GetWorld();
	if (!HUD || !World)
	{
		return false;
	}

	const FStoryHUDMessageRequest& Request = GetActiveRequest(Channel);
	const bool bPresented = Channel == EStoryHUDMessageChannel::Tutorial
		? HUD->ShowTutorialText(Request.Text, FadeInDuration)
		: HUD->ShowStoryBanner(Request.Text, FadeInDuration);
	if (!bPresented)
	{
		return false;
	}

	if (Request.Sound)
	{
		UGameplayStatics::PlaySound2D(this, Request.Sound);
	}

	FTimerDelegate HoldDelegate =
		FTimerDelegate::CreateUObject(this, &UStoryHUDMessageComponent::BeginHideActiveMessage, Channel);
	World->GetTimerManager().SetTimer(GetHoldTimer(Channel), HoldDelegate, Request.Duration, false);
	return true;
}

void UStoryHUDMessageComponent::BeginHideActiveMessage(const EStoryHUDMessageChannel Channel)
{
	if (!GetActiveFlag(Channel))
	{
		return;
	}

	if (UPlayerHUDWidget* HUD = ResolvePlayerHUD())
	{
		if (Channel == EStoryHUDMessageChannel::Tutorial)
		{
			HUD->BeginHideTutorialText(FadeOutDuration);
		}
		else
		{
			HUD->BeginHideStoryBanner(FadeOutDuration);
		}
	}

	if (FadeOutDuration <= 0.0f)
	{
		FinishActiveMessage(Channel);
		return;
	}

	if (UWorld* World = GetWorld())
	{
		FTimerDelegate FadeDelegate =
			FTimerDelegate::CreateUObject(this, &UStoryHUDMessageComponent::FinishActiveMessage, Channel);
		World->GetTimerManager().SetTimer(
			GetFadeTimer(Channel),
			FadeDelegate,
			FMath::Max(0.0f, FadeOutDuration),
			false);
	}
}

void UStoryHUDMessageComponent::FinishActiveMessage(const EStoryHUDMessageChannel Channel)
{
	bool& bChannelActive = GetActiveFlag(Channel);
	if (!bChannelActive)
	{
		return;
	}

	if (UPlayerHUDWidget* HUD = ResolvePlayerHUD())
	{
		if (Channel == EStoryHUDMessageChannel::Tutorial)
		{
			HUD->FinishHideTutorialText();
		}
		else
		{
			HUD->FinishHideStoryBanner();
		}
	}

	const int32 CompletedHandle = GetActiveRequest(Channel).Handle;
	PendingRequestHandles.Remove(CompletedHandle);
	GetActiveRequest(Channel) = FStoryHUDMessageRequest();
	bChannelActive = false;
	OnMessageFinished.Broadcast(Channel, CompletedHandle);
	StartNextMessage(Channel);
}

UPlayerHUDWidget* UStoryHUDMessageComponent::ResolvePlayerHUD() const
{
	const ADispatchPlayerController* Controller = Cast<ADispatchPlayerController>(GetOwner());
	return Controller ? Controller->GetPlayerHUDWidget() : nullptr;
}

TArray<FStoryHUDMessageRequest>& UStoryHUDMessageComponent::GetQueue(const EStoryHUDMessageChannel Channel)
{
	return Channel == EStoryHUDMessageChannel::Tutorial ? TutorialQueue : StoryBannerQueue;
}

FStoryHUDMessageRequest& UStoryHUDMessageComponent::GetActiveRequest(const EStoryHUDMessageChannel Channel)
{
	return Channel == EStoryHUDMessageChannel::Tutorial ? ActiveTutorial : ActiveStoryBanner;
}

bool& UStoryHUDMessageComponent::GetActiveFlag(const EStoryHUDMessageChannel Channel)
{
	return Channel == EStoryHUDMessageChannel::Tutorial ? bTutorialActive : bStoryBannerActive;
}

FTimerHandle& UStoryHUDMessageComponent::GetHoldTimer(const EStoryHUDMessageChannel Channel)
{
	return Channel == EStoryHUDMessageChannel::Tutorial ? TutorialHoldTimer : StoryBannerHoldTimer;
}

FTimerHandle& UStoryHUDMessageComponent::GetFadeTimer(const EStoryHUDMessageChannel Channel)
{
	return Channel == EStoryHUDMessageChannel::Tutorial ? TutorialFadeTimer : StoryBannerFadeTimer;
}
