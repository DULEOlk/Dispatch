#include "Widget/ObservationRichTextBlock.h"
#include "Framework/Text/SlateTextRun.h"
#include "Framework/Text/ITextDecorator.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
class FObservationMarkRun final : public FSlateTextRun
{
public:
    FObservationMarkRun(const FRunInfo& Info, const TSharedRef<const FString>& InText,
        const FTextBlockStyle& InStyle, const FTextRange& InRange, FLinearColor InColor,bool bInUnderline=false)
        : FSlateTextRun(Info, InText, InStyle, InRange), Color(InColor),bUnderline(bInUnderline) {}

    virtual TSharedRef<IRun> Clone() const override
    {
        return MakeShared<FObservationMarkRun>(RunInfo, Text, Style, Range, Color,bUnderline);
    }

    virtual int32 OnPaint(const FPaintArgs& Args, const FTextArgs& TextArgs, const FGeometry& Geometry,
        const FSlateRect& Clip, FSlateWindowElementList& Elements, int32 Layer,
        const FWidgetStyle& WidgetStyle, bool bEnabled) const override
    {
        // Layout blocks already carry the scaled size/offset for each wrapped fragment.
        const float Scale = 1.f / Geometry.Scale;
        const FVector2D Size = TextArgs.Block->GetSize() * Scale;
        const FVector2D Offset = TextArgs.Block->GetLocationOffset() * Scale;
        const FVector2D InkSize=bUnderline ? FVector2D(Size.X,.85f) : Size;
        const FVector2D InkOffset=bUnderline ? Offset+FVector2D(0.f,Size.Y-1.f) : Offset;
        FSlateDrawElement::MakeBox(Elements, Layer,
            Geometry.ToPaintGeometry(InkSize, FSlateLayoutTransform(InkOffset)),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            bEnabled ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect,
            Color * WidgetStyle.GetColorAndOpacityTint());
        return FSlateTextRun::OnPaint(Args, TextArgs, Geometry, Clip, Elements, Layer+1, WidgetStyle, bEnabled);
    }
private:
    FLinearColor Color;
    bool bUnderline=false;
};

class FObservationMarkDecorator final : public ITextDecorator
{
public:
    explicit FObservationMarkDecorator(UObservationRichTextBlock* InOwner) : Owner(InOwner) {}
    virtual bool Supports(const FTextRunParseResults& Result, const FString&) const override
    {
        return Result.Name == TEXT("mark") || Result.Name == TEXT("red");
    }
    virtual TSharedRef<ISlateRun> Create(const TSharedRef<FTextLayout>&,
        const FTextRunParseResults& Result, const FString& Original, const TSharedRef<FString>& Model,
        const ISlateStyle*) override
    {
        const int32 Begin = Model->Len();
        Model->Append(Original.Mid(Result.ContentRange.BeginIndex, Result.ContentRange.Len()));
        FTextBlockStyle Style = Owner.IsValid() ? Owner->GetCurrentDefaultTextStyle() : FTextBlockStyle();
        const bool bUnderline=Result.Name==TEXT("red");
        const FLinearColor Color=Owner.IsValid() ? (bUnderline ? Owner->RedUnderlineColor : Owner->MarkColor) : FLinearColor::Transparent;
        if(bUnderline)Style.SetColorAndOpacity(Color);
        return MakeShared<FObservationMarkRun>(FRunInfo(Result.Name), Model, Style,
            FTextRange(Begin, Model->Len()), Color,bUnderline);
    }
private:
    TWeakObjectPtr<UObservationRichTextBlock> Owner;
};
}

void UObservationRichTextBlock::CreateDecorators(TArray<TSharedRef<ITextDecorator>>& OutDecorators)
{
    Super::CreateDecorators(OutDecorators);
    OutDecorators.Add(MakeShared<FObservationMarkDecorator>(this));
}
