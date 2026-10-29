#pragma once

#include "Components/CanvasPanelSlot.h"
#include "Components/RichTextBlock.h"
#include "Components/TextBlock.h"
#include "Widgets/SWidget.h"

inline FText IndentNotebookParagraphs(const FText& Source)
{
    TArray<FString> Lines;
    Source.ToString().Replace(TEXT("\r\n"), TEXT("\n")).ParseIntoArrayLines(Lines, true);
    TArray<FString> Paragraphs;
    for (FString& Line : Lines)
    {
        Line.TrimStartAndEndInline();
        if (!Line.IsEmpty()) Paragraphs.Add(TEXT("\u3000\u3000") + Line);
    }
    return FText::FromString(FString::Join(Paragraphs, TEXT("\n")));
}

/** Fit copy to the designer's rectangle without reparenting or moving authored art. */
inline void FitNotebookPageText(UWidget* Widget, int32 Maximum = 20, bool bDescription = false, int32 MinimumFontSize = 0)
{
    if (!Widget) return;
    const auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
    if (!Slot || Slot->GetSize().X <= 0 || Slot->GetSize().Y <= 0) return;
    const FVector2D Bounds = Slot->GetSize();
    auto* Rich = Cast<URichTextBlock>(Widget);
    auto* Plain = Cast<UTextBlock>(Widget);
    if (!Rich && !Plain) return;
    if (bDescription) Widget->SetRenderTranslation(FVector2D::ZeroVector);

    FTextBlockStyle Style;
    FSlateFontInfo Font;
    if (Rich)
    {
        Style = Rich->GetCurrentDefaultTextStyle();
        Font = Style.Font;
        Rich->SetAutoWrapText(true);
        Rich->SetWrapTextAt(Bounds.X);
    }
    else
    {
        Font = Plain->GetFont();
        Plain->SetAutoWrapText(true);
        Plain->SetWrapTextAt(Bounds.X);
    }

    const int32 Minimum = MinimumFontSize>0 ? FMath::Clamp(MinimumFontSize,1,Maximum)
        : bDescription && Plain && !Plain->GetText().ToString().Contains(TEXT("\n\n")) ? 12 : 14;
    for (int32 Size = Maximum; Size >= Minimum; --Size)
    {
        Font.Size = Size;
        if (Rich) { Style.Font = Font; Rich->SetDefaultTextStyle(Style); }
        else Plain->SetFont(Font);
        const auto Slate = Widget->TakeWidget();
        Slate->SlatePrepass(1.f);
        if (Slate->GetDesiredSize().Y <= Bounds.Y)
        {
            // A small top gap when there is room, never vertical centering of the whole block.
            if (bDescription)
                Widget->SetRenderTranslation(FVector2D(0, FMath::Min(12.f, float((Bounds.Y - Slate->GetDesiredSize().Y) * .5))));
            return;
        }
    }
    // Keep every fact, but reclaim blank paragraph lines before making copy any smaller.
    if (Plain)
    {
        FString Compact = Plain->GetText().ToString().Replace(TEXT("\r\n"), TEXT("\n"));
        if (Compact.Contains(TEXT("\n\n")))
        {
            while (Compact.Contains(TEXT("\n\n"))) Compact.ReplaceInline(TEXT("\n\n"), TEXT("\n"));
            Plain->SetText(FText::FromString(Compact));
            FitNotebookPageText(Plain, Maximum, bDescription, MinimumFontSize);
        }
    }
}
