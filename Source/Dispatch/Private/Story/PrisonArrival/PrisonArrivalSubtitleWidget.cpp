#include "Story/PrisonArrival/PrisonArrivalSubtitleWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
TSharedRef<SWidget> UPrisonArrivalSubtitleWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		SubtitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		SubtitleText->SetJustification(ETextJustify::Center);
		SubtitleText->SetAutoWrapText(true);
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(SubtitleText);
		CanvasSlot->SetAnchors(FAnchors(0.2f, 0.78f, 0.8f, 0.93f));
		CanvasSlot->SetOffsets(FMargin(0.0f));
		WidgetTree->RootWidget = Canvas;
	}
	SetVisibility(ESlateVisibility::Collapsed);
	return Super::RebuildWidget();
}
void UPrisonArrivalSubtitleWidget::ShowSubtitle(const FText& SpeakerName, const FText& Line)
{
	if (IsValid(SubtitleText)) SubtitleText->SetText(FText::Format(NSLOCTEXT("PrisonArrival", "SubtitleFormat", "{0}: {1}"), SpeakerName, Line));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}
void UPrisonArrivalSubtitleWidget::HideSubtitle() { SetVisibility(ESlateVisibility::Collapsed); }
