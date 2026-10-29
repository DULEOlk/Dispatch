#pragma once
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"

/** Preserve the authored text rectangle, but contain long real content inside it. */
inline UScrollBox* EnsureScrollableDescription(UWidgetTree* Tree,UWidget* Text,FName ScrollName)
{
    if(!Tree || !Text)return nullptr;
    if(auto* Block=Cast<UTextBlock>(Text))Block->SetAutoWrapText(true);
    if(auto* Existing=Cast<UScrollBox>(Text->GetParent())){Existing->ScrollToStart();return Existing;}
    auto* Canvas=Cast<UCanvasPanel>(Text->GetParent());auto* Old=Cast<UCanvasPanelSlot>(Text->Slot);
    if(!Canvas || !Old)return nullptr;
    const auto Layout=Old->GetLayout();const int32 Z=Old->GetZOrder();
    Text->RemoveFromParent();auto* Scroll=Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),ScrollName);
    auto* Slot=Canvas->AddChildToCanvas(Scroll);Slot->SetLayout(Layout);Slot->SetZOrder(Z);Slot->SetAutoSize(false);
    Scroll->SetClipping(EWidgetClipping::ClipToBounds);Scroll->SetAllowOverscroll(false);
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);Scroll->SetAlwaysShowScrollbar(false);
    Scroll->SetScrollbarThickness(FVector2D(5,5));Scroll->SetScrollbarPadding(FMargin(3,0,0,0));
    if(auto* Source=Cast<UScrollBox>(Tree->FindWidget(TEXT("ScrollBox_QuestList"))))Scroll->SetWidgetBarStyle(Source->GetWidgetBarStyle());
    auto Bar=Scroll->GetWidgetBarStyle();
    Bar.NormalThumbImage.TintColor=FSlateColor(FLinearColor(.22f,.14f,.07f,.65f));
    Bar.HoveredThumbImage.TintColor=FSlateColor(FLinearColor(.3f,.2f,.1f,.85f));
    Bar.DraggedThumbImage.TintColor=Bar.HoveredThumbImage.TintColor;Scroll->SetWidgetBarStyle(Bar);
    auto* Content=CastChecked<UScrollBoxSlot>(Scroll->AddChild(Text));Content->SetHorizontalAlignment(HAlign_Fill);Content->SetPadding(FMargin(0));
    Text->SetClipping(EWidgetClipping::Inherit);return Scroll;
}
