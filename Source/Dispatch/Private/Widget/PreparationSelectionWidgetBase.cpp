#include "Widget/PreparationSelectionWidgetBase.h"
#include "Widget/PreparationEntryRowWidgetBase.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/CanvasPanelSlot.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

UPreparationSelectionWidgetBase::UPreparationSelectionWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FClassFinder<UPreparationEntryRowWidgetBase> RowWidgetClass(
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow"));
	if (RowWidgetClass.Succeeded()) PreparationEntryRowClass = RowWidgetClass.Class;
}

void UPreparationSelectionWidgetBase::NativeConstruct()
{
    Super::NativeConstruct();
    if (Button_ReturnToDossier) Button_ReturnToDossier->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleReturn);
    if (Button_ConfirmPreparation) Button_ConfirmPreparation->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleConfirm);
    if (Button_PreparationScrollUp) Button_PreparationScrollUp->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePreparationScrollUp);
    if (Button_PreparationScrollDown) Button_PreparationScrollDown->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePreparationScrollDown);
    RefreshDetail();
    UpdateScrollThumb();
}
void UPreparationSelectionWidgetBase::NativeDestruct()
{
    bDraggingScrollThumb = false;
    if (Button_ReturnToDossier) Button_ReturnToDossier->OnClicked.RemoveDynamic(this, &ThisClass::HandleReturn);
    if (Button_ConfirmPreparation) Button_ConfirmPreparation->OnClicked.RemoveDynamic(this, &ThisClass::HandleConfirm);
    if (Button_PreparationScrollUp) Button_PreparationScrollUp->OnClicked.RemoveDynamic(this, &ThisClass::HandlePreparationScrollUp);
    if (Button_PreparationScrollDown) Button_PreparationScrollDown->OnClicked.RemoveDynamic(this, &ThisClass::HandlePreparationScrollDown);
    Super::NativeDestruct();
}
void UPreparationSelectionWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    UpdateScrollThumb();
}
void UPreparationSelectionWidgetBase::UpdateScrollThumb()
{
    if (!Scroll_Preparations || !Image_PreparationScrollTrack || !Image_PreparationScrollThumb) return;
    const float End = Scroll_Preparations->GetScrollOffsetOfEnd();
    const bool bCanScroll = End > .5f;
    const auto ArtVisibility = bCanScroll ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
    Image_PreparationScrollTrack->SetVisibility(ArtVisibility);
    Image_PreparationScrollThumb->SetVisibility(ArtVisibility);
    const auto ArrowVisibility = bCanScroll ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
    if (Button_PreparationScrollUp) Button_PreparationScrollUp->SetVisibility(ArrowVisibility);
    if (Button_PreparationScrollDown) Button_PreparationScrollDown->SetVisibility(ArrowVisibility);
    const auto* TrackSlot = Cast<UCanvasPanelSlot>(Image_PreparationScrollTrack->Slot);
    auto* ThumbSlot = Cast<UCanvasPanelSlot>(Image_PreparationScrollThumb->Slot);
    if (!TrackSlot || !ThumbSlot) return;
    const float TrackHeight = TrackSlot->GetSize().Y;
    const float ViewFraction = FMath::Clamp(Scroll_Preparations->GetViewFraction(), 0.f, 1.f);
    const float ThumbHeight = FMath::Clamp(TrackHeight * ViewFraction, 120.f, TrackHeight);
    const FVector2D ThumbSize(ThumbSlot->GetSize().X, ThumbHeight);
    if (!ThumbSlot->GetSize().Equals(ThumbSize, .25f)) ThumbSlot->SetSize(ThumbSize);
    const float Travel = FMath::Max(0.f, TrackHeight - ThumbHeight);
    const float Fraction = End > KINDA_SMALL_NUMBER
        ? FMath::Clamp(Scroll_Preparations->GetScrollOffset() / End, 0.f, 1.f) : 0.f;
    const FVector2D Position(ThumbSlot->GetPosition().X, TrackSlot->GetPosition().Y + Travel * Fraction);
    if (!ThumbSlot->GetPosition().Equals(Position, .25f)) ThumbSlot->SetPosition(Position);
}
void UPreparationSelectionWidgetBase::DragScrollThumb(const FVector2D& ScreenPosition)
{
    if (!Scroll_Preparations || !Image_PreparationScrollTrack || !Image_PreparationScrollThumb) return;
    const auto* TrackSlot = Cast<UCanvasPanelSlot>(Image_PreparationScrollTrack->Slot);
    const auto* ThumbSlot = Cast<UCanvasPanelSlot>(Image_PreparationScrollThumb->Slot);
    if (!TrackSlot || !ThumbSlot) return;
    const float Travel = TrackSlot->GetSize().Y - ThumbSlot->GetSize().Y;
    if (Travel <= KINDA_SMALL_NUMBER) return;
    const float LocalY = Image_PreparationScrollTrack->GetCachedGeometry().AbsoluteToLocal(ScreenPosition).Y;
    const float Fraction = FMath::Clamp((LocalY - ScrollThumbGrabOffset) / Travel, 0.f, 1.f);
    Scroll_Preparations->SetScrollOffset(Fraction * Scroll_Preparations->GetScrollOffsetOfEnd());
    UpdateScrollThumb();
}
FReply UPreparationSelectionWidgetBase::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton
        && Scroll_Preparations && Scroll_Preparations->GetScrollOffsetOfEnd() > .5f
        && Image_PreparationScrollTrack && Image_PreparationScrollThumb
        && Image_PreparationScrollTrack->IsVisible()
        && Image_PreparationScrollTrack->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition()))
    {
        const float LocalY = Image_PreparationScrollTrack->GetCachedGeometry()
            .AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()).Y;
        const auto* TrackSlot = Cast<UCanvasPanelSlot>(Image_PreparationScrollTrack->Slot);
        const auto* ThumbSlot = Cast<UCanvasPanelSlot>(Image_PreparationScrollThumb->Slot);
        if (TrackSlot && ThumbSlot)
        {
            const float ThumbTop = ThumbSlot->GetPosition().Y - TrackSlot->GetPosition().Y;
            ScrollThumbGrabOffset = LocalY >= ThumbTop && LocalY <= ThumbTop + ThumbSlot->GetSize().Y
                ? LocalY - ThumbTop : ThumbSlot->GetSize().Y * .5f;
            bDraggingScrollThumb = true;
            DragScrollThumb(InMouseEvent.GetScreenSpacePosition());
            return FReply::Handled().CaptureMouse(GetCachedWidget().ToSharedRef());
        }
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}
FReply UPreparationSelectionWidgetBase::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (bDraggingScrollThumb)
    {
        DragScrollThumb(InMouseEvent.GetScreenSpacePosition());
        return FReply::Handled();
    }
    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}
FReply UPreparationSelectionWidgetBase::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (bDraggingScrollThumb && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        bDraggingScrollThumb = false;
        return FReply::Handled().ReleaseMouseCapture();
    }
    return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}
void UPreparationSelectionWidgetBase::SetSelectedSlotIndex(int32 SlotIndex)
{
    if (SlotIndex >= 0 && SlotIndex < 3 && Text_SelectedPreparationSlot)
    {
        static const TCHAR* Numerals[] = {TEXT("I"), TEXT("II"), TEXT("III")};
        Text_SelectedPreparationSlot->SetText(FText::FromString(
            FString::Printf(TEXT("准备位 · %s"), Numerals[SlotIndex])));
    }
}
void UPreparationSelectionWidgetBase::FocusReturnButton()
{
    if (GetOwningPlayer() && Button_ReturnToDossier) Button_ReturnToDossier->SetUserFocus(GetOwningPlayer());
}
void UPreparationSelectionWidgetBase::HandleReturn() { OnReturnRequestedNative.Broadcast(); }
void UPreparationSelectionWidgetBase::HandlePreparationScrollUp()
{
    if (Scroll_Preparations)
        Scroll_Preparations->SetScrollOffset(FMath::Max(0.f, Scroll_Preparations->GetScrollOffset() - 91.f));
}
void UPreparationSelectionWidgetBase::HandlePreparationScrollDown()
{
    if (Scroll_Preparations)
        Scroll_Preparations->SetScrollOffset(Scroll_Preparations->GetScrollOffset() + 91.f);
}
void UPreparationSelectionWidgetBase::HandleConfirm()
{
    if (AvailablePreparations.IsValidIndex(HighlightedPreparationIndex)
        && !UnavailablePreparationIndices.Contains(HighlightedPreparationIndex))
        OnPreparationCommitRequestedNative.Broadcast(HighlightedPreparationIndex);
}

void UPreparationSelectionWidgetBase::SetAvailablePreparations(
    const TArray<FCommissionPreparationViewData>& InPreparations, int32 CurrentSelectionIndex,
    const TSet<int32>& UnavailableIndices)
{
    AvailablePreparations = InPreparations;
    UnavailablePreparationIndices = UnavailableIndices;
    HighlightedPreparationIndex = INDEX_NONE;
    if (Button_ConfirmPreparation)
        Button_ConfirmPreparation->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleConfirm);
    if (!Scroll_Preparations) return;
    RowEntries.Reset();
    RowEntryIndices.Reset();
    Scroll_Preparations->ClearChildren();
    if (!PreparationEntryRowClass)
    {
        UE_LOG(LogTemp, Error, TEXT("PreparationSelection: row widget class is missing; expected WBP_PreparationEntryRow"));
        return;
    }
    for (int32 Index = 0; Index < AvailablePreparations.Num(); ++Index)
    {
        const auto& Data = AvailablePreparations[Index];
        auto* Row = CreateWidget<UPreparationEntryRowWidgetBase>(this, PreparationEntryRowClass);
        if (!Row) continue;
        Row->SetEntryData(Data, Index, !UnavailablePreparationIndices.Contains(Index), false);
        Row->OnEntrySelected.AddUniqueDynamic(this, &ThisClass::HandlePreparationEntrySelected);
        Scroll_Preparations->AddChild(Row);
        RowEntries.Add(Row);
        RowEntryIndices.Add(Index);
    }
    if (Text_EmptyState) Text_EmptyState->SetVisibility(AvailablePreparations.IsEmpty()
        ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    SelectPreparation(CurrentSelectionIndex);
}

void UPreparationSelectionWidgetBase::SelectPreparation(int32 Index)
{
    HighlightedPreparationIndex = AvailablePreparations.IsValidIndex(Index)
        && !UnavailablePreparationIndices.Contains(Index) ? Index : INDEX_NONE;
    for (int32 RowIndex = 0; RowIndex < RowEntries.Num(); ++RowIndex)
        if (RowEntries[RowIndex]) RowEntries[RowIndex]->SetSelected(RowEntryIndices[RowIndex] == HighlightedPreparationIndex);
    RefreshDetail();
}

void UPreparationSelectionWidgetBase::HandlePreparationEntrySelected(int32 EntryIndex)
{
    SelectPreparation(EntryIndex);
}

void UPreparationSelectionWidgetBase::ShowSelectionError(const FText& Message)
{
    if (Text_SelectionMessage)
    {
        Text_SelectionMessage->SetText(Message);
        Text_SelectionMessage->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
}

void UPreparationSelectionWidgetBase::RefreshDetail()
{
    const bool bValid = AvailablePreparations.IsValidIndex(HighlightedPreparationIndex);
    if (Button_ConfirmPreparation) Button_ConfirmPreparation->SetIsEnabled(bValid);
    if (Border_ConfirmSurface) Border_ConfirmSurface->SetBrushColor(bValid
        ? FLinearColor(.23f, .045f, .022f, .94f) : FLinearColor(.16f, .10f, .05f, .82f));
    if (Text_ConfirmPreparation) Text_ConfirmPreparation->SetColorAndOpacity(FSlateColor(bValid
        ? FLinearColor(.92f, .76f, .52f) : FLinearColor(.62f, .49f, .32f)));
    if (Text_DetailEmpty) Text_DetailEmpty->SetVisibility(bValid ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    if (Text_SelectionMessage)
    {
        Text_SelectionMessage->SetText(FText::GetEmpty());
        Text_SelectionMessage->SetVisibility(ESlateVisibility::Collapsed);
    }
    const FCommissionPreparationViewData* Data = bValid ? &AvailablePreparations[HighlightedPreparationIndex] : nullptr;
    // These decorative widgets were authored independently in the designer.
    // Their visibility must follow the data, just like the icon and type text.
    for (const FName Decoration : {FName(TEXT("Border_DetailIconFrame")), FName(TEXT("Border_DetailIconPaper"))})
        if (UWidget* Widget = GetWidgetFromName(Decoration))
            Widget->SetVisibility(Data && Data->Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (UWidget* TypePaper = GetWidgetFromName(TEXT("Image_11")))
        TypePaper->SetVisibility(bValid ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (Text_DetailName)
    {
        Text_DetailName->SetText(Data ? Data->DisplayName : FText::GetEmpty());
        Text_DetailName->SetColorAndOpacity(FSlateColor(FLinearColor(.018f, .008f, .003f)));
        Text_DetailName->SetVisibility(bValid ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Text_DetailDescription)
    {
        Text_DetailDescription->SetText(Data ? Data->Description : FText::GetEmpty());
        Text_DetailDescription->SetColorAndOpacity(FSlateColor(FLinearColor(.045f, .023f, .009f)));
        Text_DetailDescription->SetVisibility(bValid ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Text_DetailType)
    {
        FText TypeLabel = FText::GetEmpty();
        if (Data)
        {
            switch (Data->Preparation.Type)
            {
            case ECommissionPreparationType::Item: TypeLabel = NSLOCTEXT("Commission", "PreparationTypeItem", "物品"); break;
            case ECommissionPreparationType::Clue: TypeLabel = NSLOCTEXT("Commission", "PreparationTypeClue", "线索"); break;
            case ECommissionPreparationType::Evidence: TypeLabel = NSLOCTEXT("Commission", "PreparationTypeEvidence", "证物"); break;
            default: break;
            }
        }
        Text_DetailType->SetText(TypeLabel);
        Text_DetailType->SetColorAndOpacity(FSlateColor(FLinearColor(.025f, .012f, .004f)));
        Text_DetailType->SetVisibility(bValid ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Image_DetailIcon)
    {
        if (Data && Data->Icon) Image_DetailIcon->SetBrushFromTexture(Data->Icon);
        Image_DetailIcon->SetVisibility(Data && Data->Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
