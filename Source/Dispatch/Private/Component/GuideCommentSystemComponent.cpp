// Fill out your copyright notice in the Description page of Project Settings.

#include "Component/GuideCommentSystemComponent.h"

#include "TimerManager.h"

UGuideCommentSystemComponent::UGuideCommentSystemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	CurrentGuideStage = TEXT("None");
}

void UGuideCommentSystemComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UGuideCommentSystemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UGuideCommentSystemComponent::InitGuideCommentSystem()
{
	CurrentGuideStage = TEXT("None");
	HandleGuideEvent(TEXT("Start"));
}

void UGuideCommentSystemComponent::HandleGuideEvent(FName EventID)
{
	if (!GuideCommentTable)
	{
		return;
	}

	const FGuideCommentRow* BestRow = nullptr;
	FName BestRowName;

	for (const FName& RowName : GuideCommentTable->GetRowNames())
	{
		const FGuideCommentRow* Row = GuideCommentTable->FindRow<FGuideCommentRow>(RowName, TEXT("GuideCommentSystem"));
		if (!Row)
		{
			continue;
		}

		if (Row->EventID != EventID || Row->NeedStage != CurrentGuideStage)
		{
			continue;
		}

		if (Row->bOnlyOnce && ShownCommentIDs.Contains(RowName))
		{
			continue;
		}

		if (!BestRow || Row->Priority > BestRow->Priority)
		{
			BestRow = Row;
			BestRowName = RowName;
		}
	}

	if (!BestRow)
	{
		return;
	}

	OnGuideCommentShown.Broadcast(BestRow->CommentText, BestRow->Duration);

	if (BestRow->bOnlyOnce)
	{
		ShownCommentIDs.Add(BestRowName);
	}

	CurrentGuideStage = BestRow->NextStage;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HideCommentTimerHandle);
		World->GetTimerManager().SetTimer(HideCommentTimerHandle, this, &UGuideCommentSystemComponent::HideCurrentComment, BestRow->Duration, false);
	}
}

void UGuideCommentSystemComponent::HideCurrentComment()
{
	OnGuideCommentHidden.Broadcast();
}