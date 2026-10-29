#include "Widget/CommissionDispatchUIBase.h"
#include "NotebookPageTextLayout.h"
#include "CommissionIllustrationLayout.h"
#include "WoodButtonHoverArtwork.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Widget/PreparationSelectionWidgetBase.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "Widget/CommissionDispatchPageBase.h"

UCommissionDispatchUIBase::UCommissionDispatchUIBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

UCommissionDispatchPageBase* UCommissionDispatchUIBase::GetPage(ECommissionDispatchPageMode Mode) const
{
    switch (Mode)
    {
    case ECommissionDispatchPageMode::Preparation: return Page_Preparation;
    case ECommissionDispatchPageMode::InProgress: return Page_InProgress;
    case ECommissionDispatchPageMode::Completed: return Page_Completed;
    default: return nullptr;
    }
}

UWidget* UCommissionDispatchUIBase::FindPreparationWidget(FName Name) const
{
    return Page_Preparation ? Page_Preparation->FindPageWidget(Name) : nullptr;
}

void UCommissionDispatchUIBase::RefreshPageMode()
{
    if (Switcher_DispatchPages)
        Switcher_DispatchPages->SetActiveWidgetIndex(static_cast<int32>(PageMode));
    RefreshDeskNavigation();
}

void UCommissionDispatchUIBase::SetPageMode(ECommissionDispatchPageMode Mode)
{
    if (static_cast<uint8>(Mode) > static_cast<uint8>(ECommissionDispatchPageMode::Completed)) return;
    if (PageMode != Mode)
    {
        // Release focus only when it belongs to the region that is disappearing.
        auto* OldPage = GetPage(PageMode);
        auto* Player = GetOwningPlayer();
        const bool bRestoreFocus = Player &&
            ((OldPage && (OldPage->HasUserFocus(Player) || OldPage->HasUserFocusedDescendants(Player)))
            || (PreparationSelection && (PreparationSelection->HasUserFocus(Player)
                || PreparationSelection->HasUserFocusedDescendants(Player))));
        ResetDeskNavigation();
        PageMode = Mode;
        bDispatchHoverTarget = bDispatchPressTarget = false;
        RefreshPageMode();
        if (bRestoreFocus) SetUserFocus(Player);
    }
    else RefreshPageMode();
}

bool UCommissionDispatchUIBase::InitializeFromDefinitions(const UCommissionDefinition* Commission, const UNPCDefinition* NPC)
{
	if (!IsValid(Commission) || !IsValid(NPC)) return false;
	const FCommissionPresentation CommissionPresentation = Commission->GetResolvedPresentation();
	FCommissionDispatchPresentation Data;
	Data.CommissionTitle = CommissionPresentation.Title;
	Data.CommissionDescription = CommissionPresentation.Description.IsEmpty()
		? CommissionPresentation.Summary : CommissionPresentation.Description;
	Data.CommissionImage = CommissionPresentation.DetailImage.LoadSynchronous();
	Data.SpecialRequirements = Commission->SpecialRequirements;
	Data.ExpectedDurationDays = Commission->ExecutionDays;
	Data.NPCName = NPC->DisplayName;
	Data.NPCPortrait = NPC->Portrait.LoadSynchronous();
	Data.NPCDescription = NPC->Description;
	// Display authored mood as 状态; the activity lifecycle remains internal to dispatch flow.
	Data.NPCHealth=StaticEnum<ENPCBodyState>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialBodyState));
	// An isolated notebook sample may supply a rating later; definitions alone cannot calculate it.
	Data.NPCState=StaticEnum<ENPCMoodState>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialMoodState));
	Data.NPCTrust=StaticEnum<ENPCTrustLevel>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialTrustLevel));
	Data.NPCStatus = FText::Format(NSLOCTEXT("Commission", "NPCInitialStructuredState", "健康：{0}\n身体：{1}\n状态：{2}\n信任：{3}"),
		Data.NPCHealth,Data.NPCBody,Data.NPCState,Data.NPCTrust);
	Data.NPCReaction = Commission->DefaultPreviewReactionText;
	ApplyPresentation(Data);
	return true;
}

void UCommissionDispatchUIBase::ApplyPresentation(const FCommissionDispatchPresentation& InPresentation)
{
	Presentation = InPresentation;
	bHasPresentation = true;
	RefreshPresentation();
}

bool UCommissionDispatchUIBase::InitializePreviewDraft(
	const UCommissionDefinition* Commission,
	const UNPCDefinition* NPC,
	const TArray<FCommissionPreparationViewData>& InAvailablePreparations)
{
	if (!IsValid(Commission) || !IsValid(NPC))
	{
		return false;
	}
	if (Commission->MaxPreparationSlots != 3)
	{
		return false;
	}

	const bool bRestoreOwnedFocus = GetOwningPlayer() && IsInViewport()
        && (HasUserFocus(GetOwningPlayer()) || HasUserFocusedDescendants(GetOwningPlayer()));
	ResetDeskNavigation();
	DraftCommissionID = Commission->CommissionID;
	DraftNPCID = NPC->NPCID;
	AvailablePreviewPreparations = InAvailablePreparations;
	PreviewDraftSlots.Reset();
	PreviewDraftSlots.SetNum(3);
	SelectedPreparationSlotIndex = INDEX_NONE;
	bPreviewDispatchConfirmed = false;
	bReturnRequested = false;
	RefreshPreparationSlotDisplay();

	InitializeFromDefinitions(Commission, NPC);
    if (bRestoreOwnedFocus) SetUserFocus(GetOwningPlayer());
	return true;
}

bool UCommissionDispatchUIBase::SelectPreparationSlot(const int32 SlotIndex)
{
	if (PageMode != ECommissionDispatchPageMode::Preparation || bReturnRequested || bPreviewDispatchConfirmed || !PreviewDraftSlots.IsValidIndex(SlotIndex))
	{
		return false;
	}
	SelectedPreparationSlotIndex = SlotIndex;
	RefreshPreparationSlotDisplay();
	return true;
}

bool UCommissionDispatchUIBase::IsPreparationPageOpen() const
{
    return DeskState == EDeskState::MovingToPreparation || DeskState == EDeskState::Preparation;
}
UUserWidget* UCommissionDispatchUIBase::GetPreparationPage() const { return PreparationSelection; }

bool UCommissionDispatchUIBase::OpenPreparationPageForSlot(int32 SlotIndex)
{
    if (BoundPreparationSlots.Num() != 3) EnsurePreparationSlotButtons();
    if (DeskState != EDeskState::Dossier || !Canvas_DeskContent || !Canvas_Root || !PreparationSelection
        || !SelectPreparationSlot(SlotIndex)) return false;
    PreparationSelection->OnReturnRequestedNative.RemoveAll(this);
    PreparationSelection->OnReturnRequestedNative.AddUObject(this, &ThisClass::ClosePreparationPage);
    PreparationSelection->OnPreparationCommitRequestedNative.RemoveAll(this);
    PreparationSelection->OnPreparationCommitRequestedNative.AddUObject(this, &ThisClass::HandlePreparationCommitRequested);
    PreparationSelection->SetSelectedSlotIndex(SlotIndex);
    int32 CurrentSelection = INDEX_NONE;
    TSet<int32> Unavailable;
    for (int32 I = 0; I < AvailablePreviewPreparations.Num(); ++I)
        for (int32 DraftSlotIndex = 0; DraftSlotIndex < PreviewDraftSlots.Num(); ++DraftSlotIndex)
            if (PreviewDraftSlots[DraftSlotIndex].IsValid()
                && PreviewDraftSlots[DraftSlotIndex] == AvailablePreviewPreparations[I].Preparation)
            {
                if (DraftSlotIndex == SlotIndex) CurrentSelection = I;
                else Unavailable.Add(I);
            }
    PreparationSelection->SetAvailablePreparations(AvailablePreviewPreparations, CurrentSelection, Unavailable);
    DeskState = EDeskState::MovingToPreparation;
    RefreshDeskNavigation();
    if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
    return true;
}
void UCommissionDispatchUIBase::ClosePreparationPage()
{
    if (!IsPreparationPageOpen()) return;
    DeskState = EDeskState::MovingToDossier;
    RefreshDeskNavigation();
    if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
}
void UCommissionDispatchUIBase::ResetDeskNavigation()
{
    DeskState = EDeskState::Dossier;
    DeskProgress = 0.f;
    RefreshDeskNavigation();
}
void UCommissionDispatchUIBase::RefreshDeskNavigation()
{
    if (Canvas_DeskContent)
        Canvas_DeskContent->SetRenderTranslation(FVector2D(-850.f * DeskProgress * DeskProgress * (3.f - 2.f * DeskProgress), 0.f));
    if (Canvas_Root) Canvas_Root->SetVisibility(DeskState == EDeskState::Dossier
        ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
    for(const TCHAR* Name:{TEXT("Image_FolioShadowContact"),TEXT("Image_FolioShadowSoft"),TEXT("Image_FolioShadowLeftContact")})
        if(auto* Shadow=GetWidgetFromName(Name))
            Shadow->SetVisibility(PageMode==ECommissionDispatchPageMode::Preparation ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (PreparationSelection) PreparationSelection->SetVisibility(PageMode != ECommissionDispatchPageMode::Preparation
        ? ESlateVisibility::Collapsed : DeskState == EDeskState::Preparation
            ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
}
void UCommissionDispatchUIBase::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (IsDesignTime()) return;
    const bool bDispatchActive = PageMode == ECommissionDispatchPageMode::Preparation
        && DeskState == EDeskState::Dossier && !bReturnRequested && !bPreviewDispatchConfirmed;
    DispatchHoverProgress = FMath::FInterpConstantTo(DispatchHoverProgress,
        bDispatchActive && bDispatchHoverTarget ? 1.f : 0.f, DeltaTime, 1.f / .18f);
    DispatchPressProgress = FMath::FInterpConstantTo(DispatchPressProgress,
        bDispatchActive && bDispatchPressTarget ? 1.f : 0.f, DeltaTime,
        bDispatchPressTarget ? 1.f / .07f : 1.f / .1f);
    if (auto* Hover = Cast<UImage>(FindPreparationWidget(TEXT("Image_DispatchAction_Hover"))))
        Hover->SetRenderOpacity(FMath::InterpEaseInOut(0.f, 1.f, DispatchHoverProgress, 2.f));
    if (auto* Press = Cast<UImage>(FindPreparationWidget(TEXT("Image_DispatchAction_Pressed"))))
        Press->SetRenderOpacity(FMath::InterpEaseInOut(0.f, 1.f, DispatchPressProgress, 2.f));
    if (auto* Return = Cast<UButton>(GetWidgetFromName(TEXT("Button_ReturnToSelection"))))
    {
        const bool bActive = DeskState == EDeskState::Dossier && !bReturnRequested
            && (PageMode != ECommissionDispatchPageMode::Preparation || !bPreviewDispatchConfirmed);
        ReturnHoverProgress = FMath::FInterpConstantTo(ReturnHoverProgress,
            bActive && Return->IsHovered() ? 1.f : 0.f, DeltaTime, 5.f);
        ReturnPressProgress = FMath::FInterpConstantTo(ReturnPressProgress,
            bActive && Return->IsPressed() ? 1.f : 0.f, DeltaTime, 12.5f);
        const float Hover = FMath::InterpEaseInOut(0.f, 1.f, ReturnHoverProgress, 2.f);
        const float Press = FMath::InterpEaseInOut(0.f, 1.f, ReturnPressProgress, 2.f);
        const float Brightness = 1.f - .08f * Press;
        Return->SetRenderScale(FVector2D(1.f));
        Return->SetRenderTranslation(FVector2D(0.f, 1.5f * Press));
        Return->SetBackgroundColor(FLinearColor(Brightness, Brightness, Brightness, 1.f));
        Dispatch::WoodButton::UpdateHoverArtwork(this, Return, Hover * (1.f - Press));
    }
    const bool bForward = DeskState == EDeskState::MovingToPreparation;
    if (!bForward && DeskState != EDeskState::MovingToDossier) return;
    DeskProgress = FMath::Clamp(DeskProgress + (bForward ? 1.f : -1.f) * FMath::Max(0.f, DeltaTime) / .85f, 0.f, 1.f);
    const bool bReached = bForward ? DeskProgress >= 1.f : DeskProgress <= 0.f;
    if (bReached) DeskState = bForward ? EDeskState::Preparation : EDeskState::Dossier;
    RefreshDeskNavigation();
    if (bReached && GetOwningPlayer())
    {
        if (bForward && PreparationSelection) PreparationSelection->FocusReturnButton();
        else if (BoundPreparationSlots.IsValidIndex(SelectedPreparationSlotIndex))
            BoundPreparationSlots[SelectedPreparationSlotIndex]->FocusSlotButton();
    }
}
FReply UCommissionDispatchUIBase::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape && DeskState != EDeskState::Dossier)
    {
        ClosePreparationPage();
        return FReply::Handled();
    }
    if (DeskState == EDeskState::MovingToPreparation || DeskState == EDeskState::MovingToDossier)
        return FReply::Handled();
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

bool UCommissionDispatchUIBase::ChoosePreviewPreparation(const int32 PreparationIndex)
{
	if (PageMode != ECommissionDispatchPageMode::Preparation || bReturnRequested || bPreviewDispatchConfirmed
		|| SelectedPreparationSlotIndex == INDEX_NONE
		|| !PreviewDraftSlots.IsValidIndex(SelectedPreparationSlotIndex)
		|| !AvailablePreviewPreparations.IsValidIndex(PreparationIndex))
	{
		return false;
	}

	const FCommissionPreparationRef& Chosen = AvailablePreviewPreparations[PreparationIndex].Preparation;
	if (!Chosen.IsValid())
	{
		return false;
	}
	for (int32 I = 0; I < PreviewDraftSlots.Num(); ++I)
	{
		if (I != SelectedPreparationSlotIndex && PreviewDraftSlots[I] == Chosen)
		{
			return false;
		}
	}

	PreviewDraftSlots[SelectedPreparationSlotIndex] = Chosen;
	RefreshPreparationSlotDisplay();
	return true;
}

void UCommissionDispatchUIBase::RefreshPreparationSlotDisplay()
{
    for (int32 SlotIndex = 0; SlotIndex < BoundPreparationSlots.Num(); ++SlotIndex)
    {
        const FCommissionPreparationViewData* Display = nullptr;
        if (PreviewDraftSlots.IsValidIndex(SlotIndex) && PreviewDraftSlots[SlotIndex].IsValid())
            for (const FCommissionPreparationViewData& Candidate : AvailablePreviewPreparations)
                if (Candidate.Preparation == PreviewDraftSlots[SlotIndex]) { Display = &Candidate; break; }
        if (BoundPreparationSlots[SlotIndex])
        {
            BoundPreparationSlots[SlotIndex]->SetPreviewPreparation(Display);
            BoundPreparationSlots[SlotIndex]->SetSlotSelected(SlotIndex == SelectedPreparationSlotIndex);
        }
    }
}

bool UCommissionDispatchUIBase::ClearPreviewPreparation(int32 SlotIndex)
{
    if (PageMode != ECommissionDispatchPageMode::Preparation || DeskState != EDeskState::Dossier || bReturnRequested || bPreviewDispatchConfirmed
        || !PreviewDraftSlots.IsValidIndex(SlotIndex) || !PreviewDraftSlots[SlotIndex].IsValid()) return false;
    PreviewDraftSlots[SlotIndex] = FCommissionPreparationRef();
    RefreshPreparationSlotDisplay();
    return true;
}

void UCommissionDispatchUIBase::HandlePreparationRemoveRequested(int32 SlotIndex)
{
    ClearPreviewPreparation(SlotIndex);
}

void UCommissionDispatchUIBase::HandlePreparationCommitRequested(int32 PreparationIndex)
{
    if (ChoosePreviewPreparation(PreparationIndex)) ClosePreparationPage();
    else if (PreparationSelection) PreparationSelection->ShowSelectionError(
        NSLOCTEXT("Commission", "PreparationCannotPlace", "无法放入当前准备格"));
}

bool UCommissionDispatchUIBase::RequestPreviewDispatch()
{
	if (PageMode != ECommissionDispatchPageMode::Preparation || DeskState != EDeskState::Dossier || bReturnRequested || bPreviewDispatchConfirmed || DraftCommissionID.IsNone() || DraftNPCID.IsNone())
	{
		return false;
	}

	FCommissionDispatchPreviewResult Result;
	Result.CommissionID = DraftCommissionID;
	Result.NPCID = DraftNPCID;
	Result.Preparations = PreviewDraftSlots;

	bPreviewDispatchConfirmed = true;
	OnCommissionDispatchPreviewConfirmedNative.Broadcast(Result);
	return true;
}

void UCommissionDispatchUIBase::RequestReturn()
{
	if (DeskState != EDeskState::Dossier || bReturnRequested
        || (PageMode == ECommissionDispatchPageMode::Preparation && bPreviewDispatchConfirmed))
	{
		return;
	}
	bReturnRequested = true;
	OnCommissionDispatchReturnRequestedNative.Broadcast();
}

void UCommissionDispatchUIBase::NativePreConstruct()
{
	Super::NativePreConstruct();
    // The preparation frame overlaps the wax seal's top edge. Both canvases
    // cover the same desk coordinates, so only this ornament needs to move.
    if (auto* ActionCanvas = Cast<UCanvasPanel>(FindPreparationWidget(TEXT("Canvas_ActionArtwork"))))
    {
        auto* Frame = Cast<UImage>(FindPreparationWidget(TEXT("Image_DecorPreparationFrame")));
        auto* Artwork = Cast<UImage>(FindPreparationWidget(TEXT("Image_DispatchActionArtwork")));
        auto* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
        auto* ArtworkSlot = Artwork ? Cast<UCanvasPanelSlot>(Artwork->Slot) : nullptr;
        if (FrameSlot && ArtworkSlot)
        {
            if (Frame->GetParent() != ActionCanvas)
            {
                const FAnchorData Layout = FrameSlot->GetLayout();
                const bool bAutoSize = FrameSlot->GetAutoSize();
                Frame->RemoveFromParent();
                FrameSlot = ActionCanvas->AddChildToCanvas(Frame);
                FrameSlot->SetLayout(Layout);
                FrameSlot->SetAutoSize(bAutoSize);
            }
            FrameSlot->SetZOrder(ArtworkSlot->GetZOrder() - 1);
        }
    }
    // Author the entire desk, but never widen the player's visible area.
    if (auto* DeskViewport = Cast<USizeBox>(GetWidgetFromName(TEXT("Size_DeskViewport"))))
    {
        DeskViewport->SetWidthOverride(IsDesignTime() ? 3240.f : 1920.f);
        DeskViewport->SetClipping(IsDesignTime() ? EWidgetClipping::Inherit : EWidgetClipping::ClipToBoundsAlways);
    }
	RefreshPresentation();
    RefreshPageMode();
}

void UCommissionDispatchUIBase::NativeConstruct()
{
    Super::NativeConstruct();
    ResetDeskNavigation();
    RefreshPageMode();
    // A standalone authored UI preview has no formal draft, but its three visible
    // slots must still navigate to the resident delivery sheet. No IDs or data
    // are fabricated: RequestPreviewDispatch continues to reject this preview.
    if (PreviewDraftSlots.IsEmpty()) PreviewDraftSlots.SetNum(3);
    EnsurePreparationSlotButtons();
    if (auto* Artwork = Cast<UImage>(FindPreparationWidget(TEXT("Image_DispatchActionArtwork"))))
    {
        auto* Canvas = Cast<UCanvasPanel>(Artwork->GetParent());
        auto* ArtworkSlot = Cast<UCanvasPanelSlot>(Artwork->Slot);
        auto* NormalTexture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Dispatch/T_DispatchWaxButton_Normal_v2.T_DispatchWaxButton_Normal_v2"));
        auto* HoverTexture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Dispatch/T_DispatchWaxButton_Hover_v2.T_DispatchWaxButton_Hover_v2"));
        auto* PressTexture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Dispatch/T_DispatchWaxButton_Pressed_v2.T_DispatchWaxButton_Pressed_v2"));
        if (Canvas && ArtworkSlot && NormalTexture && HoverTexture && PressTexture)
        {
            auto* Button = Cast<UButton>(FindPreparationWidget(TEXT("Button_DispatchAction")));
            if (!Button)
            {
                Button = Page_Preparation->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_DispatchAction"));
                Canvas->AddChildToCanvas(Button);
            }
            auto* ButtonSlot = CastChecked<UCanvasPanelSlot>(Button->Slot);
            ButtonSlot->SetLayout(ArtworkSlot->GetLayout());
            ButtonSlot->SetAutoSize(ArtworkSlot->GetAutoSize());
            ButtonSlot->SetZOrder(ArtworkSlot->GetZOrder() + 1);
            const FVector2D ButtonSize = ArtworkSlot->GetSize() * FVector2D(.784f, .672f);
            ButtonSlot->SetSize(ButtonSize);
            ButtonSlot->SetPosition(ArtworkSlot->GetPosition()
                + (ArtworkSlot->GetSize() - ButtonSize) * .5f);
            const FBox2f SharedCrop(FVector2f(96.f / 1536.f, 72.f / 1024.f),
                FVector2f(1440.f / 1536.f, 952.f / 1024.f));
            const auto MakeState = [&](UTexture2D* Texture)
            {
                FSlateBrush Brush;
                Brush.DrawAs = ESlateBrushDrawType::Image;
                Brush.SetResourceObject(Texture);
                Brush.SetUVRegion(SharedCrop);
                Brush.ImageSize = ButtonSize;
                return Brush;
            };
            FButtonStyle Style = Button->GetStyle();
            Style.Normal = MakeState(NormalTexture);
            const FSlateBrush HoverBrush = MakeState(HoverTexture);
            const FSlateBrush PressBrush = MakeState(PressTexture);
            Style.Hovered = Style.Pressed = Style.Normal;
            Style.Disabled = Style.Normal;
            Style.NormalPadding = Style.PressedPadding = FMargin(0.f);
            Button->SetStyle(Style);
            const auto AddFadeLayer = [&](const FName Name, const FSlateBrush& Brush, const int32 ZOffset)
            {
                auto* Layer = Cast<UImage>(FindPreparationWidget(Name));
                if (!Layer)
                {
                    Layer = Page_Preparation->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
                    Canvas->AddChildToCanvas(Layer);
                }
                auto* LayerSlot = CastChecked<UCanvasPanelSlot>(Layer->Slot);
                LayerSlot->SetLayout(ButtonSlot->GetLayout());
                LayerSlot->SetAutoSize(ButtonSlot->GetAutoSize());
                LayerSlot->SetSize(ButtonSize);
                LayerSlot->SetPosition(ButtonSlot->GetPosition());
                LayerSlot->SetZOrder(ButtonSlot->GetZOrder() + ZOffset);
                Layer->SetBrush(Brush);
                Layer->SetVisibility(ESlateVisibility::HitTestInvisible);
                Layer->SetRenderOpacity(0.f);
            };
            AddFadeLayer(TEXT("Image_DispatchAction_Hover"), HoverBrush, 1);
            AddFadeLayer(TEXT("Image_DispatchAction_Pressed"), PressBrush, 2);
            Button->OnHovered.RemoveAll(this);
            Button->OnUnhovered.RemoveAll(this);
            Button->OnPressed.RemoveAll(this);
            Button->OnReleased.RemoveAll(this);
            Button->OnHovered.AddDynamic(this, &ThisClass::HandleDispatchActionHovered);
            Button->OnUnhovered.AddDynamic(this, &ThisClass::HandleDispatchActionUnhovered);
            Button->OnPressed.AddDynamic(this, &ThisClass::HandleDispatchActionPressed);
            Button->OnReleased.AddDynamic(this, &ThisClass::HandleDispatchActionReleased);
            Artwork->SetRenderOpacity(0.f);
        }
    }
    ReturnHoverProgress = ReturnPressProgress = 0.f;
    DispatchHoverProgress = DispatchPressProgress = 0.f;
    bDispatchHoverTarget = bDispatchPressTarget = false;
    if (auto* Return = Cast<UButton>(GetWidgetFromName(TEXT("Button_ReturnToSelection"))))
    {
        FButtonStyle Style = Return->GetStyle();
        Style.Hovered = Style.Pressed = Style.Normal;
        Style.PressedPadding = Style.NormalPadding;
        Return->SetStyle(Style);
        Dispatch::WoodButton::UpdateHoverArtwork(this, Return, 0.f);
        Return->SetRenderTransformPivot(FVector2D(.5f, .5f));
        Return->OnClicked.RemoveAll(this);
        Return->OnClicked.AddDynamic(this, &ThisClass::RequestReturn);
    }
    // Hit-test visibility does not exclude keyboard navigation. Keep focus in
    // the active authored region without applying a disabled visual tint.
    if (Canvas_Root) Canvas_Root->SetAllNavigationRules(EUINavigationRule::Wrap, NAME_None);
    if (PreparationSelection)
    {
        PreparationSelection->SetAllNavigationRules(EUINavigationRule::Wrap, NAME_None);
        PreparationSelection->OnReturnRequestedNative.RemoveAll(this);
        PreparationSelection->OnReturnRequestedNative.AddUObject(this, &ThisClass::ClosePreparationPage);
        PreparationSelection->OnPreparationCommitRequestedNative.RemoveAll(this);
        PreparationSelection->OnPreparationCommitRequestedNative.AddUObject(this, &ThisClass::HandlePreparationCommitRequested);
    }
}
void UCommissionDispatchUIBase::HandleDispatchActionHovered() { bDispatchHoverTarget = true; }
void UCommissionDispatchUIBase::HandleDispatchActionUnhovered() { bDispatchHoverTarget = false; bDispatchPressTarget = false; }
void UCommissionDispatchUIBase::HandleDispatchActionPressed() { bDispatchPressTarget = true; }
void UCommissionDispatchUIBase::HandleDispatchActionReleased() { bDispatchPressTarget = false; }
void UCommissionDispatchUIBase::UnbindPreparationSlots()
{
    for (const auto& PreparationSlot : BoundPreparationSlots)
        if (PreparationSlot)
        {
            PreparationSlot->OnSlotClickedNative.RemoveAll(this);
            PreparationSlot->OnSlotRemoveRequestedNative.RemoveAll(this);
        }
    BoundPreparationSlots.Reset();
}
void UCommissionDispatchUIBase::NativeDestruct()
{
    UnbindPreparationSlots();
    if (PreparationSelection)
    {
        PreparationSelection->OnReturnRequestedNative.RemoveAll(this);
        PreparationSelection->OnPreparationCommitRequestedNative.RemoveAll(this);
    }
    ResetDeskNavigation();
    Super::NativeDestruct();
}
void UCommissionDispatchUIBase::EnsurePreparationSlotButtons()
{
    UnbindPreparationSlots();
    auto* Row = Cast<UHorizontalBox>(FindPreparationWidget(TEXT("Box_PreparationSlots")));
    if (!Row || Row->GetChildrenCount() != 3) return;
    for (int32 I = 0; I < 3; ++I)
    {
        auto* PreparationSlot = Cast<UPreparationSlotWidgetBase>(Row->GetChildAt(I));
        if (!PreparationSlot) { UnbindPreparationSlots(); return; }
        PreparationSlot->SetSlotIndex(I);
        PreparationSlot->OnSlotClickedNative.AddUObject(this, &ThisClass::HandlePreparationSlotClicked);
        PreparationSlot->OnSlotRemoveRequestedNative.AddUObject(this, &ThisClass::HandlePreparationRemoveRequested);
        BoundPreparationSlots.Add(PreparationSlot);
    }
    RefreshPreparationSlotDisplay();
}
void UCommissionDispatchUIBase::HandlePreparationSlotClicked(int32 SlotIndex) { OpenPreparationPageForSlot(SlotIndex); }

void UCommissionDispatchUIBase::RefreshPresentation()
{
	// Keep the artist's preview content until a caller explicitly supplies data.
	if (!bHasPresentation) return;
	if (Text_CommissionTitle)
    {
        Text_CommissionTitle->SetText(Presentation.CommissionTitle);
        Text_CommissionTitle->SetJustification(ETextJustify::Center);
    }
	if (Text_CommissionDescription) Text_CommissionDescription->SetText(IndentNotebookParagraphs(Presentation.CommissionDescription));
	FitNotebookPageText(Text_CommissionDescription,20,true);
	if (Text_SpecialRequirements) Text_SpecialRequirements->SetText(Presentation.SpecialRequirements.IsEmpty() ? NSLOCTEXT("Notebook", "NoSpecialRequirements", "暂无要求") : Presentation.SpecialRequirements);
    FitNotebookPageText(Text_SpecialRequirements,16);
	if (Image_Commission)
    {
        Image_Commission->SetBrushFromTexture(Presentation.CommissionImage, false);
        FitCommissionIllustration(Image_Commission);
        Image_Commission->SetVisibility(Presentation.CommissionImage
            ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
    for (auto* Page : {Page_Preparation.Get(), Page_InProgress.Get(), Page_Completed.Get()})
        if (Page) Page->ApplyPresentation(Presentation);
}
