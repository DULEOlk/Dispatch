#pragma once
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"

inline void AlignNotebookHeading(UWidgetTree* Tree, UTextBlock* Title)
{
    auto* Heading=Tree?Cast<UTextBlock>(Tree->FindWidget(TEXT("TextBlock_131"))):nullptr;
    auto* Slot=Title?Cast<UCanvasPanelSlot>(Title->Slot):nullptr;
    auto* Parent=Title?Title->GetParent():nullptr;
    if(!Heading || !Slot || !Parent || Parent->GetCachedGeometry().GetLocalSize().X<=0)return;
    const auto& HG=Heading->GetCachedGeometry();
    const FVector2D Center=Parent->GetCachedGeometry().AbsoluteToLocal(
        HG.LocalToAbsolute(FVector2D(Heading->GetDesiredSize().X*.5,0)));
    auto* Left=Tree->FindWidget(TEXT("Image_24"));
    auto* Right=Tree->FindWidget(TEXT("Image_21"));
    const auto* L=Left?Cast<UCanvasPanelSlot>(Left->Slot):nullptr;
    const auto* R=Right?Cast<UCanvasPanelSlot>(Right->Slot):nullptr;
    if(!L || !R || !FSlateApplication::IsInitialized())return;
    // Preserve authored ornaments; fit the ink symmetrically around the upper heading axis.
    const float HalfWidth=FMath::Min(Center.X-L->GetPosition().X-L->GetSize().X,R->GetPosition().X-Center.X)-6.f;
    if(HalfWidth<=0)return;
    const float Width=HalfWidth*2.f;
    auto Font=Title->GetFont();
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    FVector2D InkSize;
    for(int32 Size=24;Size>=8;--Size)
    {
        Font.Size=Size;InkSize=Measure->Measure(Title->GetText(),Font);
        if(InkSize.X<=Width)break;
    }
    if(Title->GetFont().Size!=Font.Size)Title->SetFont(Font);
    Title->SetAutoWrapText(false);Title->SetWrapTextAt(0);
    auto Anchors=Slot->GetAnchors();Anchors.Minimum.X=Anchors.Maximum.X=0;
    Slot->SetAnchors(Anchors);Slot->SetAlignment(FVector2D(.5f,Slot->GetAlignment().Y));
    const FVector2D Position(Center.X,Slot->GetPosition().Y);
    const FVector2D Size(Width,Slot->GetSize().Y);
    if(!Slot->GetPosition().Equals(Position,.1f))Slot->SetPosition(Position);
    if(!Slot->GetSize().Equals(Size,.1f))Slot->SetSize(Size);
    // Keep smaller text vertically within the existing title row as well.
    const float OrnamentY=(L->GetPosition().Y+L->GetSize().Y*.5f+R->GetPosition().Y+R->GetSize().Y*.5f)*.5f;
    Title->SetRenderTranslation(FVector2D(0,OrnamentY-Position.Y-InkSize.Y*.5f));
}
