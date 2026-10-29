#pragma once
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

/** Contain transparent artwork in the authored rectangle without changing the designer's layout. */
inline void FitCommissionIllustration(UImage* Image)
{
    if(!Image)return;
    const auto* Texture=Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
    const auto* Slot=Cast<UCanvasPanelSlot>(Image->Slot);
    if(!Texture || !Slot)return;
    const FVector2D Bounds=Slot->GetSize();
    FVector2D Source(Texture->GetSizeX(),Texture->GetSizeY());
#if WITH_EDITORONLY_DATA
    // Async texture compilation can expose a square placeholder on first editor load.
    // Source dimensions are already stable; cooked builds use the platform dimensions above.
    if(Texture->Source.GetSizeX()>0 && Texture->Source.GetSizeY()>0)
        Source=FVector2D(Texture->Source.GetSizeX(),Texture->Source.GetSizeY());
#endif
    if(Bounds.X<=0 || Bounds.Y<=0 || Source.X<=0 || Source.Y<=0)return;
    const double Scale=FMath::Min(Bounds.X/Source.X,Bounds.Y/Source.Y);
    Image->SetRenderTransformPivot(FVector2D(.5f));
    Image->SetRenderScale(FVector2D(Source.X*Scale/Bounds.X,Source.Y*Scale/Bounds.Y));
}
