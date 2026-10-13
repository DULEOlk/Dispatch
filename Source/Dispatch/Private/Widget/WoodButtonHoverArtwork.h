#pragma once

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

namespace Dispatch::WoodButton
{
// Fade the user's separate hover artwork over the first-row normal button.
inline void UpdateHoverArtwork(UUserWidget* Owner, UButton* Button, float Alpha)
{
    if (!Owner || !Owner->WidgetTree || !Button) return;
    auto* Canvas = Cast<UCanvasPanel>(Button->GetParent());
    auto* ButtonSlot = Cast<UCanvasPanelSlot>(Button->Slot);
    if (!Canvas || !ButtonSlot) return;
    const FName Name(*(Button->GetName() + TEXT("_HoverArtwork")));
    auto* Art = Cast<UImage>(Owner->WidgetTree->FindWidget(Name));
    if (!Art)
    {
        const bool bDossier = Button->GetFName() == FName(TEXT("Button_ViewDossier"));
        const TCHAR* TexturePath = bDossier
            ? TEXT("/Game/UI/Commission/Selection/T_WoodButton_Dossier_Hover_v2.T_WoodButton_Dossier_Hover_v2")
            : TEXT("/Game/UI/Commission/Selection/T_WoodButton_Return_Hover_v2.T_WoodButton_Return_Hover_v2");
        auto* HoverTexture = LoadObject<UTexture2D>(nullptr, TexturePath);
        if (!HoverTexture) return;
        Art = Owner->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Art->SetVisibility(ESlateVisibility::HitTestInvisible);
        const FSlateBrush& Brush = Button->GetStyle().Normal;
        FSlateBrush HoverBrush = Brush;
        HoverBrush.SetResourceObject(HoverTexture);
        const FVector2f ImageSize(2172.f, 724.f);
        const FVector2f PixelMin = bDossier ? FVector2f(0.f, 142.f) : FVector2f(0.f, 44.f);
        const FVector2f PixelMax = bDossier ? FVector2f(2172.f, 574.f) : FVector2f(2110.f, 652.f);
        HoverBrush.SetUVRegion(FBox2f(PixelMin / ImageSize, PixelMax / ImageSize));
        Art->SetBrush(HoverBrush);
        Canvas->AddChildToCanvas(Art);
    }
    auto* ArtSlot = CastChecked<UCanvasPanelSlot>(Art->Slot);
    if (ArtSlot->GetLayout() != ButtonSlot->GetLayout()) ArtSlot->SetLayout(ButtonSlot->GetLayout());
    if (ArtSlot->GetAutoSize() != ButtonSlot->GetAutoSize()) ArtSlot->SetAutoSize(ButtonSlot->GetAutoSize());
    if (ArtSlot->GetZOrder() != ButtonSlot->GetZOrder() + 1) ArtSlot->SetZOrder(ButtonSlot->GetZOrder() + 1);
    Art->SetRenderTransformPivot(Button->GetRenderTransformPivot());
    Art->SetRenderTransform(Button->GetRenderTransform());
    Art->SetColorAndOpacity(Button->GetBackgroundColor());
    Art->SetRenderOpacity(Button->GetIsEnabled() ? Alpha : 0.f);
}
}
