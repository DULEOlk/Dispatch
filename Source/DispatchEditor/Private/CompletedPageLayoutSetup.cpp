#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"
#include "HAL/IConsoleManager.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "AssetCompilingManager.h"
#include "Misc/FileHelper.h"
#include "RenderingThread.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace {
constexpr TCHAR CompletedAsset[]=TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed");

// Build independent widgets/slots; UObject subtree duplication retains external panel-slot references.
UWidget* CopyVisualWidget(UWidgetTree* Tree,UWidget* Source)
{
    auto* W=Tree->ConstructWidget<UWidget>(Source->GetClass(),Source->GetFName());
    W->bIsVariable=Source->bIsVariable; W->SetVisibility(Source->GetVisibility());
    W->SetRenderTransform(Source->GetRenderTransform()); W->SetRenderTransformPivot(Source->GetRenderTransformPivot()); W->SetRenderOpacity(Source->GetRenderOpacity());
    W->SetClipping(Source->GetClipping());
    if (auto* S=Cast<UImage>(Source))
    { auto* D=CastChecked<UImage>(W); D->SetBrush(S->GetBrush()); D->SetColorAndOpacity(S->GetColorAndOpacity()); }
    if (auto* S=Cast<UTextBlock>(Source))
    { auto* D=CastChecked<UTextBlock>(W); D->SetFont(S->GetFont()); D->SetText(S->GetText()); D->SetColorAndOpacity(S->GetColorAndOpacity()); D->SetJustification(ETextJustify::Center); D->SetTextOverflowPolicy(S->GetTextOverflowPolicy()); }
    if (auto* S=Cast<UScaleBox>(Source))
    { auto* D=CastChecked<UScaleBox>(W); D->SetStretch(S->GetStretch()); D->SetStretchDirection(S->GetStretchDirection()); D->SetIgnoreInheritedScale(S->IsIgnoreInheritedScale()); }
    if (auto* S=Cast<UUniformGridPanel>(Source))
    { auto* D=CastChecked<UUniformGridPanel>(W); D->SetSlotPadding(S->GetSlotPadding()); D->SetMinDesiredSlotWidth(S->GetMinDesiredSlotWidth()); D->SetMinDesiredSlotHeight(S->GetMinDesiredSlotHeight()); }
    if (auto* Panel=Cast<UPanelWidget>(Source))
        for (auto* Child:Panel->GetAllChildren())
        {
            auto* NewChild=CopyVisualWidget(Tree,Child); auto* NewSlot=CastChecked<UPanelWidget>(W)->AddChild(NewChild);
            if (auto* S=Cast<UUniformGridSlot>(Child->Slot))
            { auto* D=CastChecked<UUniformGridSlot>(NewSlot); D->SetRow(S->GetRow()); D->SetColumn(S->GetColumn()); D->SetHorizontalAlignment(S->GetHorizontalAlignment()); D->SetVerticalAlignment(S->GetVerticalAlignment()); }
            if (auto* S=Cast<UOverlaySlot>(Child->Slot))
            { auto* D=CastChecked<UOverlaySlot>(NewSlot); D->SetPadding(S->GetPadding()); D->SetHorizontalAlignment(S->GetHorizontalAlignment()); D->SetVerticalAlignment(S->GetVerticalAlignment()); }
            if (auto* S=Cast<UScaleBoxSlot>(Child->Slot))
            { auto* D=CastChecked<UScaleBoxSlot>(NewSlot); D->SetHorizontalAlignment(S->GetHorizontalAlignment()); D->SetVerticalAlignment(S->GetVerticalAlignment()); }
            if (auto* S=Cast<UCanvasPanelSlot>(Child->Slot))
            { auto* D=CastChecked<UCanvasPanelSlot>(NewSlot); D->SetLayout(S->GetLayout()); D->SetAutoSize(S->GetAutoSize()); D->SetZOrder(S->GetZOrder()); }
        }
    return W;
}
}

int32 ArrangeCompletedPage()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,CompletedAsset);
    auto* Source=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Actions=Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_Actions"))) : nullptr;
    auto* Content=Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_Content"))) : nullptr;
    auto* SourceGrid=Source && Source->WidgetTree ? Source->WidgetTree->FindWidget(TEXT("Grid_CarriedItemSlots")) : nullptr;
    if (!Actions || !Content || !SourceGrid) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("CompletedLayout_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_Completed.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    // Only rename these artist-authored controls; leave their slots/styles intact.
    const TPair<FName,FName> Names[]={
        {TEXT("Image_0"),TEXT("Image_ExecutorEmblem")},{TEXT("TextBlock_0"),TEXT("Text_ExecutorHeading")},
        {TEXT("Image_1"),TEXT("Image_ExecutorHeaderRule")},{TEXT("Image"),TEXT("Image_CarriedItemsHeaderRule")},
        {TEXT("Image_7"),TEXT("Image_ReportHeaderRule")},{TEXT("Image_2"),TEXT("Image_NPCPortrait")},
        {TEXT("TextBlock_1"),TEXT("Text_NPCName")},{TEXT("TextBlock_2"),TEXT("Text_NPCStatus")},
        {TEXT("Image_3"),TEXT("Image_NPCStatusIcons")},{TEXT("Image_4"),TEXT("Image_CarriedItemsEmblem")},
        {TEXT("Image_5"),TEXT("Image_ReportEmblem")},{TEXT("TextBlock_3"),TEXT("Text_CarriedItemsHeading")},
        {TEXT("TextBlock_4"),TEXT("Text_ReportHeading")},{TEXT("Image_11"),TEXT("Image_ReportPaper")}};
    for (const auto& Pair:Names)
        if (auto* W=Tree->FindWidget(Pair.Key))
        { BP->OnVariableRenamed(Pair.Key,Pair.Value); W->Rename(*Pair.Value.ToString()); W->SetDisplayLabel(Pair.Value.ToString()); W->bIsVariable=true; }
    // Remove the two replaced single-slot visual widgets only. No evidence section is created.
    for (const FName Name:{FName(TEXT("Image_6")),FName(TEXT("Image_10"))})
        if (auto* W=Tree->FindWidget(Name))
        { BP->OnVariableRemoved(Name); Tree->RemoveWidget(W); W->Rename(nullptr,GetTransientPackage(),REN_DontCreateRedirectors); }
    auto* Grid=Tree->FindWidget(TEXT("Grid_CarriedItemSlots"));
    if (!Grid)
    {
        Grid=CopyVisualWidget(Tree,SourceGrid);
        auto* GridSlot=Content->AddChildToCanvas(Grid);
        GridSlot->SetPosition(FVector2D(66.724f,330.f)); GridSlot->SetSize(FVector2D(576.f,160.f));
    }
    auto* Template=CastChecked<UTextBlock>(Tree->FindWidget(TEXT("Text_NPCName")));
    auto Font=Template->GetFont(); const auto Ink=Template->GetColorAndOpacity();
    for (int32 I=1;I<=3;++I)
    {
        const FName StatusName(*FString::Printf(TEXT("Text_CarriedItemResult_%d"),I));
        if (Tree->FindWidget(StatusName)) continue;
        auto* ItemCanvas=Cast<UCanvasPanel>(Tree->FindWidget(FName(*FString::Printf(TEXT("Canvas_CarriedItemData_%d"),I))));
        if (!ItemCanvas) return 1;
        auto* IconScale=Tree->FindWidget(FName(*FString::Printf(TEXT("Scale_CarriedItem_%d"),I)));
        auto* IconSlot=CastChecked<UCanvasPanelSlot>(IconScale->Slot); IconSlot->SetPosition(FVector2D(0.f,-31.f)); IconSlot->SetSize(FVector2D(72.f,72.f));
        auto* ItemName=Tree->FindWidget(FName(*FString::Printf(TEXT("Text_CarriedItemName_%d"),I)));
        CastChecked<UCanvasPanelSlot>(ItemName->Slot)->SetPosition(FVector2D(8.f,86.f));
        auto* Label=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),StatusName);
        Font.Size=17; Label->SetFont(Font); Label->SetColorAndOpacity(Ink); Label->SetJustification(ETextJustify::Center);
        Label->bIsVariable=true; Label->SetVisibility(ESlateVisibility::Hidden);
        auto* LabelSlot=ItemCanvas->AddChildToCanvas(Label); LabelSlot->SetPosition(FVector2D(14.f,119.f)); LabelSlot->SetSize(FVector2D(132.f,30.f));
    }
    if (!Tree->FindWidget(TEXT("Text_ExecutionReport")))
    {
        auto* Report=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Text_ExecutionReport"));
        Font.Size=14; Report->SetFont(Font); Report->SetColorAndOpacity(Ink); Report->SetAutoWrapText(true);
        Report->SetText(FText::FromString(TEXT("执行报告将在这里显示。"))); Report->SetVisibility(ESlateVisibility::HitTestInvisible); Report->bIsVariable=true;
        auto* ReportSlot=Actions->AddChildToCanvas(Report); ReportSlot->SetPosition(FVector2D(56.f,603.f)); ReportSlot->SetSize(FVector2D(620.f,190.f)); ReportSlot->SetZOrder(1);
    }
    auto* Report=CastChecked<UTextBlock>(Tree->FindWidget(TEXT("Text_ExecutionReport")));
    auto ReportFont=Report->GetFont(); ReportFont.Size=14; Report->SetFont(ReportFont); Report->SetLineHeightPercentage(1.2f);
    for(int32 I=1;I<=3;++I)
    {
        const FName FrameName(*FString::Printf(TEXT("Border_CarriedItemResult_%d"),I));
        if (Tree->FindWidget(FrameName)) continue;
        auto* Label=CastChecked<UTextBlock>(Tree->FindWidget(FName(*FString::Printf(TEXT("Text_CarriedItemResult_%d"),I))));
        auto* ItemCanvas=CastChecked<UCanvasPanel>(Label->GetParent()); Label->RemoveFromParent();
        auto* Frame=Tree->ConstructWidget<UBorder>(UBorder::StaticClass(),FrameName);
        Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent,2.f,FLinearColor(.25f,.045f,.02f),1.f));
        Frame->SetPadding(FMargin(0)); Frame->SetHorizontalAlignment(HAlign_Center); Frame->SetVerticalAlignment(VAlign_Center);
        Frame->SetContent(Label); Frame->SetVisibility(ESlateVisibility::Hidden); Frame->bIsVariable=true;
        auto* FrameSlot=ItemCanvas->AddChildToCanvas(Frame); FrameSlot->SetPosition(FVector2D(16.f,118.f)); FrameSlot->SetSize(FVector2D(128.f,31.f));
    }
    if (!Tree->FindWidget(TEXT("Border_ReturnedStamp")))
    {
        const FLinearColor Green(.055f,.105f,.035f);
        auto* Frame=Tree->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("Border_ReturnedStamp"));
        Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent,3.f,Green,1.5f)); Frame->SetPadding(FMargin(6));
        auto* StampCanvas=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("Canvas_ReturnedStamp")); Frame->SetContent(StampCanvas);
        auto* FrameSlot=Actions->AddChildToCanvas(Frame); FrameSlot->SetPosition(FVector2D(522.f,168.f)); FrameSlot->SetSize(FVector2D(160.f,96.f));
        auto* Stamp=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Text_ReturnedStamp"));
        Font.Size=27; Stamp->SetFont(Font); Stamp->SetColorAndOpacity(Green); Stamp->SetJustification(ETextJustify::Center); Stamp->SetText(FText::FromString(TEXT("已返回")));
        auto* StampSlot=StampCanvas->AddChildToCanvas(Stamp); StampSlot->SetPosition(FVector2D(0.f,3.f)); StampSlot->SetSize(FVector2D(148.f,44.f));
        auto* Day=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Text_ReturnedDay")); Day->bIsVariable=true;
        Font.Size=17; Day->SetFont(Font); Day->SetColorAndOpacity(Green); Day->SetJustification(ETextJustify::Center);
        auto* DaySlot=StampCanvas->AddChildToCanvas(Day); DaySlot->SetPosition(FVector2D(0.f,51.f)); DaySlot->SetSize(FVector2D(148.f,28.f));
        Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    Tree->ForEachWidget([BP](UWidget* W){if (!BP->WidgetVariableNameToGuidMap.Contains(W->GetFName())) BP->OnVariableAdded(W->GetFName());});
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("CompletedLayout: saved; three 160px slots, original report paper preserved; backup=%s"),*Backup);
    return 0;
}

/** Correct the artist container's inherited -20px offset without moving the aligned item grid. */
int32 AlignCompletedPage()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,CompletedAsset);
    auto* Source=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Actions=Tree ? Tree->FindWidget(TEXT("Canvas_Actions")) : nullptr;
    auto* Reference=Source && Source->WidgetTree ? Source->WidgetTree->FindWidget(TEXT("Canvas_Actions")) : nullptr;
    auto* TargetSlot=Actions ? Cast<UCanvasPanelSlot>(Actions->Slot) : nullptr;
    auto* ReferenceSlot=Reference ? Cast<UCanvasPanelSlot>(Reference->Slot) : nullptr;
    auto* Paper=Tree ? Tree->FindWidget(TEXT("Image_ReportPaper")) : nullptr;
    auto* PaperSlot=Paper ? Cast<UCanvasPanelSlot>(Paper->Slot) : nullptr;
    if (!TargetSlot || !ReferenceSlot || !PaperSlot) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("CompletedAlign_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_Completed.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    UE_LOG(LogTemp,Display,TEXT("CompletedAlign: container %s -> reference %s"),*TargetSlot->GetPosition().ToString(),*ReferenceSlot->GetPosition().ToString());
    TargetSlot->SetLayout(ReferenceSlot->GetLayout());
    // Retain the paper's aspect ratio and bring its visible right edge inside the heading rule.
    const FVector2D OldSize=PaperSlot->GetSize();
    if (OldSize.X>708.f) PaperSlot->SetSize(OldSize*(708.f/OldSize.X));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("CompletedAlign: saved; paper=%s; grid unchanged; backup=%s"),*PaperSlot->GetSize().ToString(),*Backup);
    return 0;
}

static void PreviewCompletedPage()
{
    IConsoleManager::Get().ProcessUserConsoleInput(TEXT("Dispatch.PreviewExistingData"),*GLog,nullptr);
}
static FAutoConsoleCommand CompletedPreviewCommand(TEXT("Dispatch.PreviewCompletedLayout"),TEXT("Render completed-page layout with transient visual samples."),FConsoleCommandDelegate::CreateStatic(&PreviewCompletedPage));



