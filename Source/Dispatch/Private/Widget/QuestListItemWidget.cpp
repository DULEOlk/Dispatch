#include "Widget/QuestListItemWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommissionIllustrationLayout.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "QuestListItemWidget"

void UQuestListItemWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Button_Quest)
	{
		Button_Quest->OnClicked.RemoveDynamic(this, &ThisClass::HandleQuestButtonClicked);
		Button_Quest->OnClicked.AddDynamic(this, &ThisClass::HandleQuestButtonClicked);
		Button_Quest->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleQuestButtonHovered);
		Button_Quest->OnUnhovered.AddUniqueDynamic(this, &ThisClass::HandleQuestButtonUnhovered);
		Button_Quest->OnPressed.AddUniqueDynamic(this, &ThisClass::HandleQuestButtonPressed);
		Button_Quest->OnReleased.AddUniqueDynamic(this, &ThisClass::HandleQuestButtonReleased);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s is missing the optional Button_Quest binding."), *GetName());
	}

	if (Button_StatusTag)
	{
		Button_StatusTag->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleStatusTagHovered);
		Button_StatusTag->OnUnhovered.AddUniqueDynamic(this, &ThisClass::HandleStatusTagUnhovered);
		Button_StatusTag->OnPressed.AddUniqueDynamic(this, &ThisClass::HandleStatusTagPressed);
		Button_StatusTag->OnReleased.AddUniqueDynamic(this, &ThisClass::HandleStatusTagReleased);
		Button_StatusTag->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStatusTagClicked);
	}
	if (Image_2) DefaultStatusTagBrush = Image_2->GetBrush();
	auto RememberStatusLayout = [this](UImage* Image)
	{
		if (const UCanvasPanelSlot* ImageSlot = Image ? Cast<UCanvasPanelSlot>(Image->Slot) : nullptr)
			DefaultStatusImageLayouts.Add(Image, FBox2D(ImageSlot->GetPosition(), ImageSlot->GetPosition() + ImageSlot->GetSize()));
	};
	RememberStatusLayout(Image_2);
	if (Text_Status) DefaultStatusTextColor = Text_Status->GetColorAndOpacity();
	if (Shadow_StatusTag)
		for (UWidget* Child : Shadow_StatusTag->GetAllChildren())
			RememberStatusLayout(Cast<UImage>(Child));
	if (const UCanvasPanelSlot* TextSlot = Text_Status ? Cast<UCanvasPanelSlot>(Text_Status->Slot) : nullptr)
	{
		DefaultStatusTextSize = TextSlot->GetSize();
		DefaultStatusTextPosition = TextSlot->GetPosition();
	}
	if (!Image_StatusClasp && WidgetTree && Group_StatusTag)
	{
		Image_StatusClasp = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_StatusClasp"));
		UCanvasPanelSlot* ClaspSlot = Group_StatusTag->AddChildToCanvas(Image_StatusClasp);
		ClaspSlot->SetZOrder(2);
		Image_StatusClasp->SetBrush(ActiveStatusTagBrush);
		const UCanvasPanelSlot* PaperSlot = Image_2 ? Cast<UCanvasPanelSlot>(Image_2->Slot) : nullptr;
		const float PaperHeight = PaperSlot ? PaperSlot->GetSize().Y : 104.f;
		const float ClaspHeight = PaperHeight * 0.30f;
		ClaspSlot->SetSize(FVector2D(ClaspHeight * ActiveStatusTagBrush.ImageSize.X / FMath::Max(1.0, static_cast<double>(ActiveStatusTagBrush.ImageSize.Y)), ClaspHeight));
		ClaspSlot->SetPosition(FVector2D(DefaultStatusTextPosition.X + DefaultStatusTextSize.X - 5.f, (PaperHeight - ClaspHeight) * 0.5f));
		Image_StatusClasp->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetQuestSelected(false);
	for (UCanvasPanel* Shadow : {Shadow_QuestPaper.Get(), Shadow_StatusTag.Get()})
		if (Shadow)
			for (UWidget* Child : Shadow->GetAllChildren())
				if (UImage* Image = Cast<UImage>(Child)) ShadowBaseColors.Add(Image, Image->GetColorAndOpacity());
	ResetInteraction();
	ConfigureStatusTagAppearance();
}

void UQuestListItemWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Child-tag enter also enters the row. Only the paper button owns the card lift.
	const bool bHover = !bStatusHovered && (bButtonHovered || (!Button_Quest && bRowHovered));
	const bool bPress = bHover && (bButtonPressed || PressHoldRemaining > 0.f);
	PressHoldRemaining = FMath::Max(0.f, PressHoldRemaining - InDeltaTime);
	auto Blend = [InDeltaTime](float Current, float Target, float Rate)
	{
		const float Value = FMath::Lerp(Current, Target, 1.f - FMath::Exp(-Rate * FMath::Max(0.f, InDeltaTime)));
		return FMath::IsNearlyEqual(Value, Target, 0.0001f) ? Target : Value;
	};
	HoverAmount = Blend(HoverAmount, bHover ? 1.f : 0.f, bHover ? 9.f : 7.f);
	PressAmount = Blend(PressAmount, bPress ? 1.f : 0.f, 16.f);
	StatusHoverAmount = Blend(StatusHoverAmount, bStatusHovered ? 1.f : 0.f, 9.f);
	StatusPressHoldRemaining = FMath::Max(0.f, StatusPressHoldRemaining - InDeltaTime);
	if (IsStatusTagLocked())
	{
		// A locked paper tab compresses once and returns monotonically, without a spring.
		const bool bLockedPress = bStatusPressed || StatusPressHoldRemaining > 0.f;
		StatusSpringPosition = Blend(StatusSpringPosition, bLockedPress ? -1.f : 0.f, bLockedPress ? 32.f : 24.f);
		StatusSpringVelocity = 0.f;
	}
	else
	{
	// Closed-form damped spring: stable across frame rates and bounded under rapid clicks.
	const float Target = IsStatusTagClickable() && bStatusPressed ? 3.f : 0.f;
	const float Dt = FMath::Max(0.f, InDeltaTime);
	constexpr float Omega = 28.f, Damping = 0.45f;
	const float Frequency = Omega * FMath::Sqrt(1.f - Damping * Damping);
	const float Decay = FMath::Exp(-Damping * Omega * Dt);
	const float Cos = FMath::Cos(Frequency * Dt), Sin = FMath::Sin(Frequency * Dt);
	const float Offset = StatusSpringPosition - Target;
	const float Velocity = StatusSpringVelocity;
	StatusSpringPosition = FMath::Clamp(Target + Decay * (Offset * Cos + (Velocity + Damping * Omega * Offset) / Frequency * Sin), -2.f, 5.f);
	StatusSpringVelocity = Decay * (Velocity * Cos - (Damping * Omega * Velocity + Omega * Omega * Offset) / Frequency * Sin);
	if (FMath::Abs(StatusSpringPosition - Target) < 0.001f && FMath::Abs(StatusSpringVelocity) < 0.01f)
	{
		StatusSpringPosition = Target; StatusSpringVelocity = 0.f;
	}
	}
	UpdateInteractionVisuals();
}

void UQuestListItemWidget::NativeOnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Super::NativeOnMouseEnter(Geometry, Event);
	bRowHovered = true;
}

void UQuestListItemWidget::NativeOnMouseLeave(const FPointerEvent& Event)
{
	Super::NativeOnMouseLeave(Event);
	bRowHovered = bButtonHovered = bButtonPressed = false;
	bStatusHovered = bStatusPressed = false;
	StatusPressHoldRemaining = 0.f;
	PressHoldRemaining = 0.f;
}

void UQuestListItemWidget::NativeDestruct()
{
	ResetInteraction();
	Super::NativeDestruct();
}

void UQuestListItemWidget::HandleQuestButtonHovered() { bButtonHovered = true; }
void UQuestListItemWidget::HandleQuestButtonUnhovered() { bButtonHovered = false; }
void UQuestListItemWidget::HandleQuestButtonPressed() { bButtonPressed = true; PressHoldRemaining = 0.1f; }
void UQuestListItemWidget::HandleQuestButtonReleased() { bButtonPressed = false; }

bool UQuestListItemWidget::IsStatusTagActive() const { return QuestData.NotebookStage == EQuestNotebookStage::Active; }
bool UQuestListItemWidget::IsAwaitingReport() const { return IsStatusTagActive() && QuestData.bAwaitingReport; }
bool UQuestListItemWidget::IsStatusTagClickable() const
{
	return IsStatusTagActive() || QuestData.NotebookStage == EQuestNotebookStage::Completed;
}
bool UQuestListItemWidget::IsStatusTagLocked() const
{
	return QuestData.NotebookStage == EQuestNotebookStage::Pending
		|| (QuestData.NotebookStage == EQuestNotebookStage::Unspecified && QuestData.QuestState == EQuestRuntimeState::Accepted);
}
void UQuestListItemWidget::HandleStatusTagHovered() { bStatusHovered = true; }
void UQuestListItemWidget::HandleStatusTagUnhovered() { bStatusHovered = bStatusPressed = false; StatusPressHoldRemaining = 0.f; }
void UQuestListItemWidget::HandleStatusTagPressed()
{
	bStatusPressed = IsStatusTagClickable() || IsStatusTagLocked();
	if (IsStatusTagLocked()) StatusPressHoldRemaining = .08f;
}
void UQuestListItemWidget::HandleStatusTagReleased() { bStatusPressed = false; }
void UQuestListItemWidget::HandleStatusTagClicked()
{
	if (IsStatusTagLocked())
	{
		// Feedback only: never broadcast the selection/page entry event for a locked tab.
		StatusPressHoldRemaining = .08f;
		return;
	}
	if (!IsStatusTagClickable()) return;
	StatusSpringVelocity = FMath::Clamp(StatusSpringVelocity + 120.f, -150.f, 150.f);
	// Let the notebook select this row, independently of whichever row was selected before.
	OnQuestStatusTagClicked.Broadcast(this);
}

void UQuestListItemWidget::ConfigureStatusTagAppearance()
{
	// All stages share the same paper. The separate clasp marks clickable stages.
	const FSlateBrush& Brush = DefaultStatusTagBrush;
	if (Image_2 && Brush.GetResourceObject()) Image_2->SetBrush(Brush);
	if (Shadow_StatusTag && Brush.GetResourceObject())
		for (UWidget* Child : Shadow_StatusTag->GetAllChildren())
			if (UImage* Image = Cast<UImage>(Child)) Image->SetBrush(Brush);
	for (const auto& Pair : DefaultStatusImageLayouts)
	{
		UImage* Image = Pair.Key.Get();
		UCanvasPanelSlot* ImageSlot = Image ? Cast<UCanvasPanelSlot>(Image->Slot) : nullptr;
		if (!ImageSlot) continue;
		ImageSlot->SetPosition(Pair.Value.Min);
		ImageSlot->SetSize(Pair.Value.GetSize());
	}
	if (UCanvasPanelSlot* TextSlot = Text_Status ? Cast<UCanvasPanelSlot>(Text_Status->Slot) : nullptr)
	{
		TextSlot->SetSize(DefaultStatusTextSize);
		TextSlot->SetPosition(DefaultStatusTextPosition);
        if(IsAwaitingReport())
            if(const auto* PaperSlot=Image_2?Cast<UCanvasPanelSlot>(Image_2->Slot):nullptr)
                // Optical baseline correction: the font's visible strokes sit above its layout-box center.
                TextSlot->SetPosition(FVector2D(DefaultStatusTextPosition.X,PaperSlot->GetPosition().Y+(PaperSlot->GetSize().Y-DefaultStatusTextSize.Y)*.5f+4.f));
	}
	if (Image_StatusClasp)
	{
		// Authored decoration owns its brush and layout; state changes only toggle visibility.
		const bool bShowClasp = IsStatusTagClickable() && Image_StatusClasp->GetBrush().GetResourceObject();
		Image_StatusClasp->SetVisibility(bShowClasp ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Button_StatusTag)
	{
		Button_StatusTag->SetCursor(IsStatusTagClickable() || IsStatusTagLocked() ? EMouseCursor::Hand : EMouseCursor::Default);
		Button_StatusTag->SetToolTipText(FText::GetEmpty());
		Button_StatusTag->SetVisibility(ESlateVisibility::Visible);
	}
	SynchronizeStatusTagSupportGeometry();
}

FBox2D UQuestListItemWidget::GetStatusTagBounds(const bool bIncludeClasp) const
{
	FBox2D Bounds(ForceInit);
	for (const UImage* Image : {Image_2.Get(), bIncludeClasp ? Image_StatusClasp.Get() : nullptr})
		if (const UCanvasPanelSlot* ImageSlot = Image ? Cast<UCanvasPanelSlot>(Image->Slot) : nullptr)
		{
			Bounds += ImageSlot->GetPosition();
			Bounds += ImageSlot->GetPosition() + ImageSlot->GetSize();
		}
	if (Bounds.bIsValid)
		if (const UCanvasPanelSlot* GroupSlot = Group_StatusTag ? Cast<UCanvasPanelSlot>(Group_StatusTag->Slot) : nullptr)
			return FBox2D(Bounds.Min + GroupSlot->GetPosition(), Bounds.Max + GroupSlot->GetPosition());
	return Bounds;
}

float UQuestListItemWidget::GetNotebookContentRightExtent() const
{
	// Reserve space for the clasp even on Pending rows so category switches stay aligned.
	const FBox2D Bounds = GetStatusTagBounds(true);
	return Bounds.bIsValid ? FMath::Max(616.f, static_cast<float>(Bounds.Max.X) + 15.f) : 616.f;
}

void UQuestListItemWidget::SynchronizeStatusTagSupportGeometry()
{
	const UCanvasPanelSlot* GroupSlot = Group_StatusTag ? Cast<UCanvasPanelSlot>(Group_StatusTag->Slot) : nullptr;
	const UCanvasPanelSlot* PaperSlot = Image_2 ? Cast<UCanvasPanelSlot>(Image_2->Slot) : nullptr;
	if (UCanvasPanelSlot* ShadowSlot = Shadow_StatusTag ? Cast<UCanvasPanelSlot>(Shadow_StatusTag->Slot) : nullptr)
		if (GroupSlot && PaperSlot)
		{
			ShadowSlot->SetPosition(GroupSlot->GetPosition() + PaperSlot->GetPosition());
			ShadowSlot->SetSize(PaperSlot->GetSize());
		}
	UCanvasPanelSlot* HitSlot = Button_StatusTag ? Cast<UCanvasPanelSlot>(Button_StatusTag->Slot) : nullptr;
	const UCanvasPanelSlot* CardSlot = Button_Quest ? Cast<UCanvasPanelSlot>(Button_Quest->Slot) : nullptr;
	const FBox2D Bounds = GetStatusTagBounds(IsStatusTagClickable());
	if (HitSlot && CardSlot && Bounds.bIsValid)
	{
		// Only the exposed tag owns this fixed input region; do not cover the paper button.
		const double Left = CardSlot->GetPosition().X + CardSlot->GetSize().X;
		HitSlot->SetPosition(FVector2D(Left, Bounds.Min.Y - 4.0));
		HitSlot->SetSize(FVector2D(FMath::Max(1.0, Bounds.Max.X + 15.0 - Left), Bounds.GetSize().Y + 8.0));
	}
}

void UQuestListItemWidget::ResetInteraction()
{
	bRowHovered = bButtonHovered = bButtonPressed = false;
	HoverAmount = PressAmount = PressHoldRemaining = 0.f;
	bStatusHovered = bStatusPressed = false;
	StatusHoverAmount = StatusSpringPosition = StatusSpringVelocity = 0.f;
	StatusPressHoldRemaining = 0.f;
	UpdateInteractionVisuals();
}

void UQuestListItemWidget::UpdateInteractionVisuals()
{
	if (!Lift_QuestSurface) return;
	const float Scale = 1.f + 0.018f * HoverAmount - 0.014f * PressAmount;
	const FVector2D Translation(0.f, -2.5f * HoverAmount + 2.1f * PressAmount);
	Lift_QuestSurface->SetRenderTransformPivot(FVector2D(0.5f));
	Lift_QuestSurface->SetRenderScale(FVector2D(Scale));
	Lift_QuestSurface->SetRenderTranslation(Translation);
	const float StatusOffset = StatusHoverAmount * (IsStatusTagClickable() ? 6.f : IsStatusTagLocked() ? 2.5f : 0.f) + StatusSpringPosition;
	if (Group_StatusTag) Group_StatusTag->SetRenderTranslation(FVector2D(StatusOffset, 0.f));
	const FVector2D SurfacePivot = Lift_QuestSurface->GetCachedGeometry().GetLocalSize() * 0.5f;
	for (UCanvasPanel* Shadow : {Shadow_QuestPaper.Get(), Shadow_StatusTag.Get()})
	{
		if (!Shadow) continue;
		const UCanvasPanelSlot* ShadowSlot = Cast<UCanvasPanelSlot>(Shadow->Slot);
		if (!ShadowSlot) continue;
		const FVector2D Center = ShadowSlot->GetPosition() + ShadowSlot->GetSize() * 0.5f;
		const FVector2D Drop(1.2f * HoverAmount + (Shadow == Shadow_StatusTag ? StatusOffset : 0.f), 2.f * HoverAmount);
		// Counter the paper lift so the cast shadow stays on the page underneath it.
		Shadow->SetRenderTransformPivot(FVector2D(0.5f));
		Shadow->SetRenderScale(FVector2D((1.f + 0.012f * HoverAmount - 0.008f * PressAmount) / Scale));
		Shadow->SetRenderTranslation((Center - SurfacePivot) * (1.f / Scale - 1.f) + (Drop - Translation) / Scale);
	}
	for (const auto& Pair : ShadowBaseColors)
		if (UImage* Image = Pair.Key.Get())
		{
			FLinearColor Color = Pair.Value;
			Color.A *= 1.f + 0.22f * HoverAmount - 0.12f * PressAmount;
			Image->SetColorAndOpacity(Color);
		}
}

void UQuestListItemWidget::ConfigureQuestItem(const FQuestInfo& InQuestData)
{
	QuestData = InQuestData;
	ResetInteraction();
	ConfigureStatusTagAppearance();
	ConfigureStatusStamp();

	if (Text_Title)
	{
		Text_Title->SetText(QuestData.QuestTitle);
        Text_Title->SetToolTipText(QuestData.QuestTitle);
        Text_Title->SetAutoWrapText(false);
        Text_Title->SetWrapTextAt(0.f);
        Text_Title->SetClipping(EWidgetClipping::ClipToBounds);
        Text_Title->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        if(const auto* TitleSlot=Cast<UCanvasPanelSlot>(Text_Title->Slot))
        {
            auto Font=Text_Title->GetFont();
            if(AuthoredCardTitleFontSize<=0)AuthoredCardTitleFontSize=Font.Size;
            const float Width=TitleSlot->GetSize().X;
            if(Width>0)
                for(int32 Size=FMath::RoundToInt(AuthoredCardTitleFontSize);Size>=10;--Size)
                {
                    Font.Size=Size;Text_Title->SetFont(Font);
                    Text_Title->TakeWidget()->SlatePrepass(1.f);
                    if(Text_Title->GetDesiredSize().X<=Width)break;
                }
        }
	}
	if (Text_Summary)
	{
		Text_Summary->SetText(QuestData.QuestSummary);
		Text_Summary->SetAutoWrapText(true);
		Text_Summary->SetClipping(EWidgetClipping::ClipToBounds);
		Text_Summary->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		if (const auto* SummarySlot=Cast<UCanvasPanelSlot>(Text_Summary->Slot))
		{
			auto Font=Text_Summary->GetFont();
			if (AuthoredSummaryFontSize<=0) AuthoredSummaryFontSize=Font.Size;
			const FVector2D Bounds=SummarySlot->GetSize();
			if (Bounds.X>0 && Bounds.Y>0)
				for (int32 Size=FMath::RoundToInt(AuthoredSummaryFontSize); Size>=10; --Size)
				{
					Font.Size=Size;Text_Summary->SetFont(Font);
					Text_Summary->TakeWidget()->SlatePrepass(1.f);
					if (Text_Summary->GetDesiredSize().Y<=Bounds.Y+1.f) break;
				}
		}
	}
	if (Text_Location)
	{
		Text_Location->SetText(QuestData.QuestLocation);
        Text_Location->SetToolTipText(QuestData.QuestLocation);
        Text_Location->SetAutoWrapText(false);
        Text_Location->SetClipping(EWidgetClipping::ClipToBounds);
        Text_Location->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        if(auto* LocationSlot=Cast<UCanvasPanelSlot>(Text_Location->Slot))
        {
            auto Font=Text_Location->GetFont();
            if(AuthoredLocationFontSize<=0)AuthoredLocationFontSize=Font.Size;
            const float Width=LocationSlot->GetSize().X;
            if(Width>0)
            {
                for(int32 Size=FMath::RoundToInt(AuthoredLocationFontSize);Size>=11;--Size)
                {
                    Font.Size=Size;Text_Location->SetFont(Font);
                    Text_Location->TakeWidget()->SlatePrepass(1.f);
                    if(Text_Location->GetDesiredSize().X<=Width)break;
                }
                FString Short=QuestData.QuestLocation.ToString();
                while(Text_Location->GetDesiredSize().X>Width && Short.Len()>2)
                {
                    Short.LeftChopInline(1);
                    Text_Location->SetText(FText::FromString(Short+TEXT("…")));
                    Text_Location->TakeWidget()->SlatePrepass(1.f);
                }
            }
        }
	}
	if (Text_Status)
	{
		EQuestNotebookStage Stage = QuestData.NotebookStage;
		if (Stage == EQuestNotebookStage::Unspecified && QuestData.QuestState == EQuestRuntimeState::Accepted)
		{
			Stage = EQuestNotebookStage::Pending;
		}
		FText Status = GetQuestStateDisplayText(QuestData.QuestState);
		switch (Stage)
		{
		case EQuestNotebookStage::Pending: Status = LOCTEXT("NotebookPendingDispatch", "待派遣"); break;
		case EQuestNotebookStage::Active: Status = IsAwaitingReport()?LOCTEXT("NotebookAwaitingReport", "待听报告"):LOCTEXT("NotebookDispatchActive", "派遣中"); break;
		case EQuestNotebookStage::Completed: Status = LOCTEXT("NotebookDispatchCompleted", "已完成"); break;
		default: break;
		}
		Text_Status->SetText(Status);
		Text_Status->SetColorAndOpacity(IsAwaitingReport()?FSlateColor(FLinearColor::FromSRGBColor(FColor(138,103,44))):Stage == EQuestNotebookStage::Pending
			? FSlateColor(FLinearColor::FromSRGBColor(FColor(113, 87, 62)))
			: Stage == EQuestNotebookStage::Active
				? FSlateColor(FLinearColor::FromSRGBColor(FColor(119, 75, 61)))
				: Stage == EQuestNotebookStage::Completed
					? FSlateColor(FLinearColor::FromSRGBColor(FColor(101, 94, 49)))
					: DefaultStatusTextColor);
	}

	ApplyQuestTexture(Image_QuestIcon, QuestData.QuestListIcon, TEXT("QuestListIcon"));
	SetQuestSelected(false);
}

void UQuestListItemWidget::ConfigureStatusStamp()
{
	EQuestNotebookStage Stage = QuestData.NotebookStage;
	if (Stage == EQuestNotebookStage::Unspecified && QuestData.QuestState == EQuestRuntimeState::Accepted)
		Stage = EQuestNotebookStage::Pending;
	const FSlateBrush* Brush = nullptr;
	FText Date;
	FLinearColor Ink;
	switch (Stage)
	{
	case EQuestNotebookStage::Pending: Brush = &PendingStampBrush; break;
	case EQuestNotebookStage::Active:
        if(IsAwaitingReport())
        {
            Brush=&AwaitingReportStampBrush;
            Ink=FLinearColor::FromSRGBColor(FColor(138,103,44));
            break;
        }
		Brush = &ActiveStampBrush;
		Ink = FLinearColor::FromSRGBColor(FColor(117, 46, 29));
		Date = QuestData.DispatchDay > 0
			? FText::Format(LOCTEXT("StampDispatchedDay", "第 {0} 天派遣"), FText::AsNumber(QuestData.DispatchDay))
			: LOCTEXT("StampDispatchDayUnknown", "派遣日未记录");
		break;
	case EQuestNotebookStage::Completed:
		Brush = &CompletedStampBrush;
		Ink = FLinearColor::FromSRGBColor(FColor(37, 78, 62));
		Date = QuestData.CompletedDay > 0
			? FText::Format(LOCTEXT("StampCompletedDay", "第 {0} 天完成"), FText::AsNumber(QuestData.CompletedDay))
			: LOCTEXT("StampCompletedDayUnknown", "完成日未记录");
		break;
	default: break;
	}
	if (Image_StatusStamp)
	{
		if (Brush) Image_StatusStamp->SetBrush(*Brush);
		Image_StatusStamp->SetVisibility(Brush && Brush->GetResourceObject() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* StampImageSlot = Cast<UCanvasPanelSlot>(Image_StatusStamp->Slot))
		{
			// Preserve source aspect, while keeping the three stamps equally wide.
			const float Width = StampImageSlot->GetSize().X;
			const float Height = Brush ? Width * Brush->ImageSize.Y / FMath::Max(1.f, static_cast<float>(Brush->ImageSize.X)) : 0.f;
			StampImageSlot->SetSize(FVector2D(Width, Height));
			const UCanvasPanelSlot* StampGroupSlot = Image_StatusStamp->GetParent() ? Cast<UCanvasPanelSlot>(Image_StatusStamp->GetParent()->Slot) : nullptr;
			const float GroupHeight = StampGroupSlot ? StampGroupSlot->GetSize().Y : Height;
			StampImageSlot->SetPosition(FVector2D(0.f, Stage == EQuestNotebookStage::Pending || IsAwaitingReport() ? (GroupHeight - Height) * .5f : 0.f));
		}
	}
	if (Text_StampDate)
	{
		Text_StampDate->SetText(Date);
		Text_StampDate->SetColorAndOpacity(FSlateColor(Ink));
		Text_StampDate->SetVisibility(Date.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UQuestListItemWidget::SetQuestSelected(const bool bSelected)
{
	bQuestSelected = bSelected;
	if (Image_Selected)
	{
		Image_Selected->SetVisibility(
			bQuestSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

FText UQuestListItemWidget::GetQuestStateDisplayText(const EQuestRuntimeState State)
{
	switch (State)
	{
	case EQuestRuntimeState::Available:
		return LOCTEXT("QuestStatusAvailable", "可接取");
	case EQuestRuntimeState::Accepted:
		return LOCTEXT("QuestStatusAccepted", "进行中");
	case EQuestRuntimeState::Sealed:
		return LOCTEXT("QuestStatusSealed", "已完成");
	case EQuestRuntimeState::None:
	default:
		return FText::GetEmpty();
	}
}

void UQuestListItemWidget::HandleQuestButtonClicked()
{
	OnQuestItemClicked.Broadcast(this);
}

void UQuestListItemWidget::ApplyQuestTexture(
	UImage* TargetImage,
	const TSoftObjectPtr<UTexture2D>& Texture,
	const TCHAR* FieldName) const
{
	if (!TargetImage)
	{
		return;
	}

	if (Texture.IsNull())
	{
		TargetImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	UTexture2D* LoadedTexture = Texture.LoadSynchronous();
	if (!LoadedTexture)
	{
		TargetImage->SetVisibility(ESlateVisibility::Collapsed);
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Quest '%s' could not load %s texture '%s'."),
			*QuestData.QuestID.ToString(),
			FieldName,
			*Texture.ToString());
		return;
	}

	TargetImage->SetBrushFromTexture(LoadedTexture);
    FitCommissionIllustration(TargetImage);
	TargetImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
