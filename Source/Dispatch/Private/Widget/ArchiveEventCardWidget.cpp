#include "Widget/ArchiveEventCardWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Input/SButton.h"

// The original UMG button owns input. Only its paper and lettering move.
class SArchiveEventPaper final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SArchiveEventPaper) {}
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args, UButton* InButton)
    {
        Button = InButton;
        SetVisibility(EVisibility::HitTestInvisible);
        ChildSlot
        [
            SAssignNew(Face, SBorder)
            .BorderImage(&PaperBrush)
            .Padding(0)
            [Args._Content.Widget]
        ];
        Face->SetRenderTransformPivot(FVector2D(0.5));
    }

    void SetPaper(const FSlateBrush& Brush)
    {
        PaperBrush = Brush;
        Face->Invalidate(EInvalidateWidgetReason::Paint);
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    void StartPress() { PressHoldRemaining = 0.1f; }

    virtual void Tick(const FGeometry&, double, float DeltaTime) override
    {
        UButton* Source = Button.Get();
        if (!Source) return;
        const bool bRaised = Source->GetIsEnabled() && Source->IsHovered();
        const bool bDown = bRaised && (Source->IsPressed() || PressHoldRemaining > 0.f);
        PressHoldRemaining = FMath::Max(0.f, PressHoldRemaining - DeltaTime);
        auto Approach = [DeltaTime](float Value, bool bActive, float Rate)
        {
            const float Target = bActive ? 1.f : 0.f;
            const float Result = FMath::Lerp(Value, Target, 1.f - FMath::Exp(-Rate * DeltaTime));
            return FMath::IsNearlyEqual(Result, Target, 0.0001f) ? Target : Result;
        };
        // Use the same lift and press response as the notebook's commission paper.
        const float NewLift = Approach(Lift, bRaised, bRaised ? 9.f : 7.f);
        const float NewPress = Approach(Press, bDown, 16.f);
        bMoving = Lift != NewLift || Press != NewPress;
        if (!bMoving) return;
        // An editor preview can sleep immediately after the last mouse event.
        if (!WakeTimer.IsValid())
        {
            WakeTimer = RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SArchiveEventPaper::KeepPreviewAwake));
        }
        Lift = NewLift;
        Press = NewPress;
        Face->SetRenderTransform(FSlateRenderTransform(FScale2D(1.f + .018f * Lift - .014f * Press),
            FVector2f(0, -2.5f * Lift + 2.1f * Press)));
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
    {
        // Match the notebook paper's feathered alpha silhouette, cast onto the stationary board.
        const FVector2D Size = Geometry.GetLocalSize();
        const float Scale = 1.f + .012f * Lift - .008f * Press;
        const FVector2D Drop = Size * ((1.f - Scale) * .5f) + FVector2D(1.5f + 1.2f * Lift, 2.5f + 2.f * Lift);
        auto DrawShadow = [&](FVector2D Offset, float Alpha)
        {
            const FLinearColor Ink(.006f, .003f, .001f, Alpha * (1.f + .22f * Lift - .12f * Press));
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size,
                FSlateLayoutTransform(Scale, Drop + Offset)), &PaperBrush, ESlateDrawEffect::None,
                Style.GetColorAndOpacityTint() * Ink);
        };
        DrawShadow(FVector2D::ZeroVector, .16f);
        for (int32 Tap = 0; Tap < 8; ++Tap)
        {
            const float Angle = Tap * UE_PI / 4.f;
            const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
            DrawShadow(Direction * 3.f, .018f);
            DrawShadow(Direction * 5.5f, .006f);
        }
        return SCompoundWidget::OnPaint(Args, Geometry, Cull, Elements, Layer + 1, Style, bEnabled);
    }

private:
    EActiveTimerReturnType KeepPreviewAwake(double, float)
    {
        return bMoving ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
    }

    TWeakObjectPtr<UButton> Button;
    FSlateBrush PaperBrush;
    TSharedPtr<SBorder> Face;
    bool bMoving = false;
    TWeakPtr<FActiveTimerHandle> WakeTimer;
    float Lift = 0.f;
    float Press = 0.f;
    float PressHoldRemaining = 0.f;
};

TSharedRef<SWidget> UArchiveEventCardWidget::RebuildWidget()
{
    TSharedRef<SWidget> Root = Super::RebuildWidget();
    auto* Button = WidgetTree ? Cast<UButton>(WidgetTree->FindWidget(TEXT("Button_Event"))) : nullptr;
    if (!IsDesignTime() && Button && Button->GetContent() && Button->GetCachedWidget())
    {
        auto Surface = SNew(SArchiveEventPaper, Button)[Button->GetContent()->TakeWidget()];
        Surface->SetPaper(Button->GetStyle().Normal);
        PaperSurface = Surface;
        StaticCastSharedPtr<SButton>(Button->GetCachedWidget())->SetContent(Surface);
        Button->SetBackgroundColor(FLinearColor::Transparent);
        Button->OnPressed.AddUniqueDynamic(this, &ThisClass::HandleCardPressed);
    }
    return Root;
}

void UArchiveEventCardWidget::HandleCardPressed()
{
    if (auto Surface = PaperSurface.Pin()) Surface->StartPress();
}

void UArchiveEventCardWidget::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    auto* Button = WidgetTree ? Cast<UButton>(WidgetTree->FindWidget(TEXT("Button_Event"))) : nullptr;
    if (!Button || !CardTexture) return;
    FButtonStyle Style = Button->GetStyle();
    for (FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled})
    {
        Brush->SetResourceObject(CardTexture);
        Brush->DrawAs = ESlateBrushDrawType::Image;
        Brush->TintColor = FSlateColor(FLinearColor::White);
        Brush->ImageSize = FVector2D(CardTexture->GetSizeX(), CardTexture->GetSizeY());
    }
    Button->SetStyle(Style);
    if (auto Surface = PaperSurface.Pin()) Surface->SetPaper(Style.Normal);
}
