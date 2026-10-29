#include "Widget/RelatedObservationRowBase.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"

void URelatedObservationRowBase::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    if (Text_Source) Text_Source->SetText(SourceLine);
    if (Text_Body) Text_Body->SetText(BodyText);
    if (Size_Divider) Size_Divider->SetVisibility(bShowDivider ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (Image_Illustration)
    {
        Image_Illustration->SetBrushFromTexture(Illustration, true);
        Image_Illustration->SetVisibility(Illustration ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
}
