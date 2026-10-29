#include "Widget/CommissionDispatchPageBase.h"
#include "Components/WidgetSwitcher.h"
#include "NotebookPageTextLayout.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/CanvasPanelSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Widget/RelatedObservationRowBase.h"
#include "Components/VerticalBox.h"
#include "UObject/ConstructorHelpers.h"

UCommissionDispatchPageBase::UCommissionDispatchPageBase(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    static ConstructorHelpers::FClassFinder<URelatedObservationRowBase> RowClass(
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_RelatedObservationRow"));
    if (RowClass.Succeeded()) RelatedObservationRowClass=RowClass.Class;
}

void UCommissionDispatchPageBase::NativeConstruct()
{
    Super::NativeConstruct();
    AlignObservationArrows();
    UpdateObservationScrollbar();
    if (Button_ObservationScrollUp) Button_ObservationScrollUp->OnClicked.AddUniqueDynamic(this,&ThisClass::HandleObservationScrollUp);
    if (Button_ObservationScrollDown) Button_ObservationScrollDown->OnClicked.AddUniqueDynamic(this,&ThisClass::HandleObservationScrollDown);
    if (bHasPageData) ApplyPresentation(PageData);
    RefreshObservationEmptyState();
    RefreshConditionColors();
}

void UCommissionDispatchPageBase::NativeDestruct()
{
    if (Button_ObservationScrollUp) Button_ObservationScrollUp->OnClicked.RemoveDynamic(this,&ThisClass::HandleObservationScrollUp);
    if (Button_ObservationScrollDown) Button_ObservationScrollDown->OnClicked.RemoveDynamic(this,&ThisClass::HandleObservationScrollDown);
    Super::NativeDestruct();
}

void UCommissionDispatchPageBase::ScrollObservations(float Delta)
{
    if (Scroll_RelatedObservations)
        Scroll_RelatedObservations->SetScrollOffset(FMath::Clamp(Scroll_RelatedObservations->GetScrollOffset()+Delta,
            0.f,Scroll_RelatedObservations->GetScrollOffsetOfEnd()));
}
void UCommissionDispatchPageBase::HandleObservationScrollUp() { ScrollObservations(-132.f); }
void UCommissionDispatchPageBase::HandleObservationScrollDown() { ScrollObservations(132.f); }

void UCommissionDispatchPageBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry,InDeltaTime);
    UpdateObservationScrollbar();
    RefreshObservationEmptyState();
}

void UCommissionDispatchPageBase::UpdateObservationScrollbar()
{
    if (!Scroll_RelatedObservations) return;
    // Ignore subpixel layout rounding, and reevaluate after content/region changes.
    const bool bCanScroll=Scroll_RelatedObservations->GetScrollOffsetOfEnd()>.5f;
    const auto ArrowVisibility=bCanScroll ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
    Scroll_RelatedObservations->SetScrollBarVisibility(ArrowVisibility);
    if (Button_ObservationScrollUp) Button_ObservationScrollUp->SetVisibility(ArrowVisibility);
    if (Button_ObservationScrollDown) Button_ObservationScrollDown->SetVisibility(ArrowVisibility);
}

void UCommissionDispatchPageBase::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    RefreshConditionColors();
    for(const TCHAR* Name:{TEXT("Text_InProgressDay"),TEXT("Text_ReturnedDay")})
        if(auto* Date=Cast<UTextBlock>(FindPageWidget(Name));Date && Date->GetText().IsEmpty())Date->SetText(FText::FromString(TEXT("第—日")));
    if (Scroll_RelatedObservations)
    {
        Scroll_RelatedObservations->SetAlwaysShowScrollbar(false);
        Scroll_RelatedObservations->SetAlwaysShowScrollbarTrack(false);
    }
    AlignObservationArrows();
}

void UCommissionDispatchPageBase::AlignObservationArrows()
{
    if (!bAutoAlignObservationArrows || !Scroll_RelatedObservations) return;
    const auto* ScrollSlot=Cast<UCanvasPanelSlot>(Scroll_RelatedObservations->Slot);
    if (!ScrollSlot || ScrollSlot->GetAnchors().Minimum!=ScrollSlot->GetAnchors().Maximum) return;
    const auto Position=ScrollSlot->GetPosition(), Size=ScrollSlot->GetSize();
    const float CenterX=Position.X+Size.X-Scroll_RelatedObservations->GetScrollbarPadding().Right
        -Scroll_RelatedObservations->GetScrollbarThickness().X*.5f;
    for (auto* Button:{Button_ObservationScrollUp.Get(),Button_ObservationScrollDown.Get()})
        if (Button && Button->GetParent()==Scroll_RelatedObservations->GetParent())
            if (auto* ArrowSlot=Cast<UCanvasPanelSlot>(Button->Slot))
                ArrowSlot->SetPosition(FVector2D(CenterX-ArrowSlot->GetSize().X*.5f,
                    Position.Y+(Button==Button_ObservationScrollDown ? Size.Y-ArrowSlot->GetSize().Y : 0.f)));
}

UWidget* UCommissionDispatchPageBase::FindPageWidget(FName Name) const
{
    return WidgetTree ? WidgetTree->FindWidget(Name) : nullptr;
}

void UCommissionDispatchPageBase::ApplyNPCPresentation(const FCommissionDispatchPresentation& Data)
{
    if (Text_NPCName) Text_NPCName->SetText(Data.NPCName);
    if (Image_NPCPortrait)
    {
        Image_NPCPortrait->SetBrushFromTexture(Data.NPCPortrait, false);
        Image_NPCPortrait->SetVisibility(Data.NPCPortrait ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
    if (Text_NPCDescription)
    {
        if(AuthoredNPCDescriptionFontSize<=0)AuthoredNPCDescriptionFontSize=Text_NPCDescription->GetFont().Size;
        Text_NPCDescription->SetText(Data.NPCDescription);
        FitNotebookPageText(Text_NPCDescription,AuthoredNPCDescriptionFontSize,false,10);
    }
    if (Text_NPCStatus) Text_NPCStatus->SetText(Data.NPCStatus); // old authored pages remain compatible
    FText Values[]={Data.NPCHealth,Data.NPCBody,Data.NPCState,Data.NPCTrust};
    const TCHAR* Keys[]={TEXT("健康"),TEXT("身体"),TEXT("状态"),TEXT("信任")};
    const TCHAR* Names[]={TEXT("Text_NPCHealth"),TEXT("Text_NPCBody"),TEXT("Text_NPCState"),TEXT("Text_NPCTrust")};
    // Keep explicit structured values authoritative, then fill any missing row
    // from the authored four-line status text. This preserves the confirmed
    // body description when newer data supplies only health/mood/trust enums.
    TArray<FString> Lines;Data.NPCStatus.ToString().ParseIntoArrayLines(Lines);
    for(auto Line:Lines)
    {
        Line.ReplaceInline(TEXT(":"),TEXT("："));FString Label,Value;
        if(Line.Split(TEXT("："),&Label,&Value))for(int32 I=0;I<4;++I)
            if(Values[I].IsEmpty() && Label.TrimStartAndEnd()==Keys[I])Values[I]=FText::FromString(Value.TrimStartAndEnd());
    }
    for(int32 I=0;I<4;++I)if(auto* Text=Cast<UTextBlock>(FindPageWidget(Names[I])))
    {
        Text->SetText(Values[I].IsEmpty() ? FText::FromString(TEXT("—")) : Values[I]);
        Text->SetToolTipText(Values[I]);
    }
    if (Text_NPCReaction)
    {
        if(AuthoredNPCReactionFontSize<=0)AuthoredNPCReactionFontSize=Text_NPCReaction->GetFont().Size;
        Text_NPCReaction->SetText(Data.NPCReaction);
        FitNotebookPageText(Text_NPCReaction,AuthoredNPCReactionFontSize,false,10);
    }
    RefreshConditionColors();
}

void UCommissionDispatchPageBase::RefreshConditionColors()
{
    for(const TCHAR* Name:{TEXT("Text_NPCHealth"),TEXT("Text_NPCBody")})
        if(auto* Text=Cast<UTextBlock>(FindPageWidget(Name)))
        {
            const FString Value=Text->GetText().ToString().TrimStartAndEnd();
            const bool bNormal=Value==TEXT("健康") || Value==TEXT("正常") || Value==TEXT("良好") || Value==TEXT("普通") || Value==TEXT("无外伤") || Value==TEXT("无明显外伤") || Value==TEXT("未受伤") || Value==TEXT("无异常");
            bool bAbnormal=false;
            for(const TCHAR* Word:{TEXT("伤"),TEXT("裂"),TEXT("疲劳"),TEXT("虚弱"),TEXT("病"),TEXT("中毒"),TEXT("异常"),TEXT("骨折")})bAbnormal|=Value.Contains(Word);
            Text->SetColorAndOpacity(bNormal ? FLinearColor(.025f,.17f,.04f) : bAbnormal ? FLinearColor(.35f,.025f,.01f) : FLinearColor::Black);
        }
}

void UCommissionDispatchPageBase::ApplyPresentation(const FCommissionDispatchPresentation& Data)
{
    PageData=Data;
    bHasPageData=true;
    ApplyNPCPresentation(PageData);
    RefreshObservationRows();
    RefreshCarriedItems();
    for(const auto& Pair:{TPair<const TCHAR*,int32>(TEXT("Text_InProgressDay"),Data.CurrentDay),TPair<const TCHAR*,int32>(TEXT("Text_ReturnedDay"),Data.ReturnedDay)})
        if(auto* Date=Cast<UTextBlock>(FindPageWidget(Pair.Key)))
            Date->SetText(Pair.Value>0 ? FText::Format(FText::FromString(TEXT("第{0}日")),FText::AsNumber(Pair.Value)) : FText::FromString(TEXT("第—日")));
    if(auto* Estimate=Cast<UTextBlock>(FindPageWidget(TEXT("Text_InProgressEstimate"))))
        Estimate->SetText(Data.ExpectedDurationDays>0 ? FText::Format(FText::FromString(TEXT("预计 {0} 日")),FText::AsNumber(Data.ExpectedDurationDays)) : FText::GetEmpty());
    if(auto* ReportWidget=FindPageWidget(TEXT("Text_ExecutionReport")))
    {
        if(AuthoredReportFontSize<=0)
        {
            if(auto* Rich=Cast<URichTextBlock>(ReportWidget))AuthoredReportFontSize=Rich->GetCurrentDefaultTextStyle().Font.Size;
            else if(auto* Plain=Cast<UTextBlock>(ReportWidget))AuthoredReportFontSize=Plain->GetFont().Size;
        }
        FString Body=Data.ReportText.ToString();Body.ReplaceInline(TEXT("\r"),TEXT(""));
        TArray<FString> Lines;Body.ParseIntoArrayLines(Lines,false);TArray<FString> Paragraphs;
        FString Paragraph;
        for(auto Line:Lines)
        {
            Line.TrimStartAndEndInline();
            if(Line.IsEmpty())
            {
                if(!Paragraph.IsEmpty()){Paragraphs.Add(TEXT("　　")+Paragraph);Paragraph.Reset();}
            }
            else Paragraph+=Line;
        }
        if(!Paragraph.IsEmpty())Paragraphs.Add(TEXT("　　")+Paragraph);
        const FText Formatted=Paragraphs.IsEmpty() ? FText::FromString(TEXT("　　暂无执行报告。")) : FText::FromString(FString::Join(Paragraphs,TEXT("\n")));
        if(auto* Report=Cast<UTextBlock>(ReportWidget))Report->SetText(Formatted);
        if(auto* Report=Cast<UObservationRichTextBlock>(ReportWidget))Report->SetText(Formatted);
        FitNotebookPageText(ReportWidget,AuthoredReportFontSize,false,10);
    }
}

void UCommissionDispatchPageBase::RefreshObservationRows()
{
    if (!Box_RelatedObservationEntries) return;
    Box_RelatedObservationEntries->ClearChildren();
    RefreshObservationEmptyState();
    if (Scroll_RelatedObservations) Scroll_RelatedObservations->SetScrollOffset(0.f);
    if (!RelatedObservationRowClass) return;
    for (int32 I=0;I<PageData.RelatedObservations.Num();++I)
    {
        const auto& Data=PageData.RelatedObservations[I];
        auto* Row=NewObject<URelatedObservationRowBase>(this,RelatedObservationRowClass); Row->Initialize();
        Row->SourceLine=Data.SourceLine; Row->BodyText=Data.BodyText; Row->Illustration=Data.Illustration;
        Row->bShowDivider=PageData.RelatedObservations.Num()==1 || I+1<PageData.RelatedObservations.Num();
        Box_RelatedObservationEntries->AddChildToVerticalBox(Row);
    }
    RefreshObservationEmptyState();
}

void UCommissionDispatchPageBase::RefreshObservationEmptyState()
{
    if (auto* Empty=FindPageWidget(TEXT("Canvas_ObservationEmptyState")))
        Empty->SetVisibility(Box_RelatedObservationEntries && Box_RelatedObservationEntries->GetChildrenCount()==0
            ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UCommissionDispatchPageBase::RefreshCarriedItems()
{
    for (int32 I=0;I<3;++I)
    {
        auto* Empty=FindPageWidget(FName(*FString::Printf(TEXT("Image_CarriedEmpty_%d"),I+1)));
        auto* Icon=Cast<UImage>(FindPageWidget(FName(*FString::Printf(TEXT("Image_CarriedItem_%d"),I+1))));
        auto* Name=Cast<UTextBlock>(FindPageWidget(FName(*FString::Printf(TEXT("Text_CarriedItemName_%d"),I+1))));
        const auto* Data=PageData.CarriedItems.IsValidIndex(I) ? &PageData.CarriedItems[I] : nullptr;
        const bool bOccupied=Data && (!Data->Preparation.ContentID.IsNone() || !Data->DisplayName.IsEmpty() || Data->Icon);
        if(auto* Switcher=Cast<UWidgetSwitcher>(FindPageWidget(FName(*FString::Printf(TEXT("Switcher_CarriedItemResult_%d"),I+1)))))
        {
            const auto Result=PageData.CarriedItemResults.IsValidIndex(I) ? PageData.CarriedItemResults[I] : ECommissionCarriedItemResult::None;
            const int32 ResultIndex=int32(Result)-1;
            const bool bShow=bOccupied && ResultIndex>=0 && ResultIndex<3;
            if(bShow)Switcher->SetActiveWidgetIndex(ResultIndex);
            Switcher->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
        if (Empty) Empty->SetVisibility(bOccupied ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
        if (Icon)
        {
            Icon->SetBrushFromTexture(bOccupied ? Data->Icon.Get() : nullptr,true);
            Icon->SetVisibility(bOccupied && Data->Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
        if(auto* Art=FindPageWidget(FName(*FString::Printf(TEXT("Scale_CarriedItem_%d"),I+1))))
            Art->SetRenderScale(bOccupied && Data->Icon ? FVector2D(1.5f,1.5f) : FVector2D(1.f,1.f));
        if (Name)
        {
            Name->SetRenderTranslation(FVector2D(0.f,6.f));
            Name->SetText(bOccupied ? Data->DisplayName : FText::GetEmpty());
            Name->SetToolTipText(bOccupied ? Data->DisplayName : FText::GetEmpty());
            Name->SetVisibility(bOccupied ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}

