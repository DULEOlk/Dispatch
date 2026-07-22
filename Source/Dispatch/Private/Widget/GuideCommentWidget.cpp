#include "Widget/GuideCommentWidget.h"

#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void UGuideCommentWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ResolveCommentLines();
	DismissComment();
}

void UGuideCommentWidget::NativeDestruct()
{
	StopTypewriter();
	Super::NativeDestruct();
}

void UGuideCommentWidget::PresentComment(
	const FText& Comment,
	const float TypeSpeed,
	USoundBase* TypeSound,
	const float TypeSoundVolume)
{
	StopTypewriter();
	FullCommentString = Comment.ToString();
	CurrentCharIndex = 0;
	ResolveCommentLines();
	BuildCommentLines();
	RefreshRenderedText();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Border_CommentBox)
	{
		Border_CommentBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	if (FullCommentString.IsEmpty() || TotalRevealCharacters <= 0)
	{
		DismissComment();
		return;
	}

	if (TypeSound)
	{
		UGameplayStatics::PlaySound2D(this, TypeSound, FMath::Max(0.0f, TypeSoundVolume));
	}

	const float Interval = FMath::Max(0.0f, TypeSpeed);
	if (Interval <= 0.0f)
	{
		CurrentCharIndex = TotalRevealCharacters;
		RefreshRenderedText();
		return;
	}

	bTypewriterActive = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			TypeTimerHandle,
			this,
			&UGuideCommentWidget::AdvanceTypewriter,
			Interval,
			true);
	}
}

void UGuideCommentWidget::DismissComment()
{
	StopTypewriter();
	FullCommentString.Reset();
	WrappedCommentLines.Reset();
	CurrentCharIndex = 0;
	TotalRevealCharacters = 0;
	ResolveCommentLines();
	RefreshRenderedText();
	if (bKeepFrameVisibleWhenEmpty)
	{
		ShowEmptyFrame();
		return;
	}
	if (Border_CommentBox)
	{
		Border_CommentBox->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetVisibility(ESlateVisibility::Collapsed);
}

void UGuideCommentWidget::ShowEmptyFrame()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Border_CommentBox)
	{
		Border_CommentBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UGuideCommentWidget::AdvanceTypewriter()
{
	if (!bTypewriterActive)
	{
		return;
	}
	if (CurrentCharIndex >= TotalRevealCharacters)
	{
		StopTypewriter();
		return;
	}

	++CurrentCharIndex;
	RefreshRenderedText();
	if (CurrentCharIndex >= TotalRevealCharacters)
	{
		StopTypewriter();
	}
}

void UGuideCommentWidget::StopTypewriter()
{
	bTypewriterActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TypeTimerHandle);
	}
	TypeTimerHandle.Invalidate();
}

TArray<FString> UGuideCommentWidget::DistributeTextByCapacities(const FString& Text, const TArray<int32>& LineCapacities)
{
	TArray<FString> Result;
	Result.SetNum(LineCapacities.Num());
	FString Remaining = Text.Replace(TEXT("\r"), TEXT(""));
	for (int32 LineIndex = 0; LineIndex < LineCapacities.Num(); ++LineIndex)
	{
		const int32 Capacity = FMath::Max(1, LineCapacities[LineIndex]);
		while (Remaining.StartsWith(TEXT(" ")) || Remaining.StartsWith(TEXT("\n"))) Remaining.RightChopInline(1, EAllowShrinking::No);
		if (Remaining.IsEmpty()) continue;
		if (LineIndex == LineCapacities.Num() - 1 && Remaining.Len() > Capacity)
		{
			Result[LineIndex] = Remaining.Left(FMath::Max(0, Capacity - 1)) + TEXT("…");
			break;
		}
		int32 TakeCount = FMath::Min(Capacity, Remaining.Len());
		const int32 NewlineIndex = Remaining.Find(TEXT("\n"));
		if (NewlineIndex != INDEX_NONE && NewlineIndex < TakeCount) TakeCount = NewlineIndex;
		else if (TakeCount == Capacity && TakeCount < Remaining.Len())
		{
			const FString Candidate = Remaining.Left(TakeCount);
			int32 BreakIndex = INDEX_NONE;
			if (Candidate.FindLastChar(TEXT(' '), BreakIndex) && BreakIndex > 0) TakeCount = BreakIndex;
		}
		Result[LineIndex] = Remaining.Left(TakeCount).TrimEnd();
		Remaining.RightChopInline(TakeCount, EAllowShrinking::No);
	}
	return Result;
}

void UGuideCommentWidget::ResolveCommentLines()
{
	CommentLineWidgets.Reset();
	for (UTextBlock* Line : { Text_Line01.Get(), Text_Line02.Get(), Text_Line03.Get(), Text_Line04.Get(), Text_Line05.Get() })
	{
		if (Line)
		{
			Line->SetAutoWrapText(false);
			CommentLineWidgets.Add(Line);
		}
	}
}

int32 UGuideCommentWidget::GetLineCharacterCapacity(const UTextBlock* Line) const
{
	if (!Line) return 1;
	float Width = Line->GetCachedGeometry().GetLocalSize().X;
	if (const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Line->Slot))
	{
		if (CanvasSlot->GetSize().X > 1.0f) Width = CanvasSlot->GetSize().X;
	}
	const float CharacterWidth = FMath::Max(1.0f, Line->GetFont().Size * 0.85f);
	return FMath::Max(1, FMath::FloorToInt(FMath::Max(1.0f, Width) / CharacterWidth));
}

void UGuideCommentWidget::BuildCommentLines()
{
	WrappedCommentLines.Reset();
	TotalRevealCharacters = 0;
	if (CommentLineWidgets.IsEmpty())
	{
		TotalRevealCharacters = FullCommentString.Len();
		return;
	}
	TArray<int32> Capacities;
	for (const UTextBlock* Line : CommentLineWidgets) Capacities.Add(GetLineCharacterCapacity(Line));
	WrappedCommentLines = DistributeTextByCapacities(FullCommentString, Capacities);
	for (const FString& LineText : WrappedCommentLines) TotalRevealCharacters += LineText.Len();
}

void UGuideCommentWidget::RefreshRenderedText()
{
	if (CommentLineWidgets.IsEmpty())
	{
		if (Text_Comment) Text_Comment->SetText(FText::FromString(FullCommentString.Left(CurrentCharIndex)));
		return;
	}
	if (Text_Comment) Text_Comment->SetText(FText::GetEmpty());
	int32 CharactersRemaining = CurrentCharIndex;
	for (int32 LineIndex = 0; LineIndex < CommentLineWidgets.Num(); ++LineIndex)
	{
		const FString LineText = WrappedCommentLines.IsValidIndex(LineIndex) ? WrappedCommentLines[LineIndex] : FString();
		const int32 VisibleCharacters = FMath::Clamp(CharactersRemaining, 0, LineText.Len());
		CommentLineWidgets[LineIndex]->SetText(FText::FromString(LineText.Left(VisibleCharacters)));
		CharactersRemaining -= VisibleCharacters;
	}
}
