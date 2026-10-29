#include "Widget/RelatedObservationRowBase.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/ScaleBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/CanvasPanelSlot.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetCompilingManager.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Widgets/Layout/SBorder.h"
#include "Styling/CoreStyle.h"
#include "Input/HittestGrid.h"
#include "Framework/Application/SlateApplication.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "UObject/SavePackage.h"

namespace
{
constexpr TCHAR RowAsset[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_RelatedObservationRow");

bool RenderObservationWidget(UUserWidget* Widget, FVector2D Resolution, const FString& Name, TFunction<bool()> CheckGeometry={})
{
    auto Slate = Widget->TakeWidget();
    auto Window = SNew(SVirtualWindow).Size(Resolution);
    if (Resolution.X <= 660.f)
        Window->SetContent(SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(.76f,.66f,.48f,1.f))[Slate]);
    else Window->SetContent(Slate);
    FHittestGrid HitGrid;
    FWidgetRenderer Renderer(true);
    auto* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
    if (!Target) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    // Auto-wrap resolves from the allotted width after the first layout pass.
    for (int32 I=0; I<3; ++I)
    {
        // No UWorld in these snapshots: drive the page through its real Slate tick.
        if (auto* Desk=Cast<UCommissionDispatchUIBase>(Widget))
            if (auto* Page=Desk->GetPage(ECommissionDispatchPageMode::InProgress))
                if (auto PageSlate=Page->GetCachedWidget(); PageSlate.IsValid())
                    PageSlate->Tick(Page->GetCachedGeometry(),I*.016,.016f);
        Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, .016f);
    }
    FlushRenderingCommands();
    TArray<FColor> Pixels;
    const bool bRead = Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
    const FString Folder = FPaths::ProjectSavedDir()/TEXT("Automation/ObservationRow");
    IFileManager::Get().MakeDirectory(*Folder, true);
    const bool bSaved = bRead && FFileHelper::CreateBitmap(*(Folder/Name), Resolution.X, Resolution.Y, Pixels.GetData());
    const bool bGeometryValid = !CheckGeometry || CheckGeometry();
    FSlateApplication::Get().UnregisterVirtualWindow(Window);
    return bSaved && bGeometryValid;
}
}

/** Creates one editable visual asset. Existing artist edits are never overwritten. */
int32 AuthorRelatedObservationRow()
{
    if (FPackageName::DoesPackageExist(RowAsset))
    {
        UE_LOG(LogTemp, Display, TEXT("ObservationRow: asset already exists; preserving edits"));
        return LoadObject<UWidgetBlueprint>(nullptr, RowAsset) ? 0 : 1;
    }
    auto* Page = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Heading = Page && Page->WidgetTree ? Cast<UTextBlock>(Page->WidgetTree->FindWidget(TEXT("TextBlock_3"))) : nullptr;
    if (!Heading) return 1;
    const FSlateFontInfo PageFont = Heading->GetFont();
    const FLinearColor Ink(.025f,.012f,.005f,1.f);
    auto* DividerTexture = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/素分隔线_A_轻断墨_512"));
    if (!DividerTexture || DividerTexture->Source.GetFormat()!=TSF_BGRA8) return 1;
    TArray64<uint8> Bytes;
    if (!DividerTexture->Source.GetMipData(Bytes,0)) return 1;
    const int32 W=DividerTexture->Source.GetSizeX(), H=DividerTexture->Source.GetSizeY();
    int32 X0=W,Y0=H,X1=-1,Y1=-1;
    for (int32 Y=0;Y<H;++Y) for (int32 X=0;X<W;++X)
        if (Bytes[(int64(Y)*W+X)*4+3]>16)
        { X0=FMath::Min(X0,X);Y0=FMath::Min(Y0,Y);X1=FMath::Max(X1,X);Y1=FMath::Max(Y1,Y); }
    if (X1<X0 || Y1<Y0) return 1;
    auto* BP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
        URelatedObservationRowBase::StaticClass(), CreatePackage(RowAsset), TEXT("WBP_RelatedObservationRow"),
        BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Tree = BP->WidgetTree.Get();
    auto* Root = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("Box_Row"));
    Root->SetVisibility(ESlateVisibility::HitTestInvisible);
    Tree->RootWidget=Root;
    auto* Content = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("Box_Content"));
    Root->AddChildToVerticalBox(Content)->SetPadding(FMargin(2.f,6.f,4.f,10.f));
    auto* PictureFrame = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("Size_Illustration"));
    PictureFrame->SetWidthOverride(148.f); PictureFrame->SetHeightOverride(104.f);
    auto* PictureSlot=Content->AddChildToHorizontalBox(PictureFrame);
    PictureSlot->SetPadding(FMargin(0.f,0.f,18.f,0.f)); PictureSlot->SetVerticalAlignment(VAlign_Top);
    auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(),TEXT("Scale_Illustration"));
    Scale->SetStretch(EStretch::ScaleToFit); PictureFrame->AddChild(Scale);
    auto* Picture = Tree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_Illustration"));
    Picture->bIsVariable=true; Picture->SetColorAndOpacity(FLinearColor(1.f,1.f,1.f,.86f)); Scale->AddChild(Picture);
    auto* Texts = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("Box_Text"));
    Content->AddChildToHorizontalBox(Texts)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Source = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Text_Source"));
    Source->bIsVariable=true; auto SourceFont=PageFont; SourceFont.Size=20;
    Source->SetFont(SourceFont); Source->SetColorAndOpacity(FSlateColor(Ink)); Source->SetAutoWrapText(true);
    Texts->AddChildToVerticalBox(Source)->SetPadding(FMargin(0,0,0,5));
    auto* Body = Tree->ConstructWidget<UObservationRichTextBlock>(UObservationRichTextBlock::StaticClass(),TEXT("Text_Body"));
    Body->bIsVariable=true; auto BodyFont=PageFont; BodyFont.Size=22;
    FTextBlockStyle BodyStyle; BodyStyle.SetFont(BodyFont).SetColorAndOpacity(Ink);
    Body->SetDefaultTextStyle(BodyStyle); Body->SetAutoWrapText(true); Body->SetLineHeightPercentage(1.12f);
    Texts->AddChildToVerticalBox(Body);
    auto* DividerSize=Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("Size_Divider"));
    DividerSize->SetHeightOverride(8.f); Root->AddChildToVerticalBox(DividerSize)->SetPadding(FMargin(0,0,0,6));
    auto* Divider=Tree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_Divider"));
    FSlateBrush Brush; Brush.SetResourceObject(DividerTexture); Brush.DrawAs=ESlateBrushDrawType::Image;
    Brush.ImageSize=FVector2D(660.f,8.f);
    Brush.SetUVRegion(FBox2f(FVector2f(float(X0)/W,float(Y0)/H),FVector2f(float(X1+1)/W,float(Y1+1)/H)));
    Divider->SetBrush(Brush); Divider->SetRenderOpacity(.65f); DividerSize->AddChild(Divider);
    Tree->ForEachWidget([BP](UWidget* Widget){ BP->OnVariableAdded(Widget->GetFName()); });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    auto* Defaults=BP->GeneratedClass->GetDefaultObject<URelatedObservationRowBase>();
    Defaults->SetIsFocusable(false); Defaults->DesignSizeMode=EDesignPreviewSizeMode::Custom;
    Defaults->DesignTimeSize=FVector2D(660.f,140.f);
    Defaults->SourceLine=FText::FromString(TEXT("日期 · 信息来源"));
    Defaults->BodyText=FText::FromString(TEXT("这里显示相关见闻的正文，<mark>重点内容</>以淡黄色底纹标出。"));
    FAssetRegistryModule::AssetCreated(BP);
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    const FString File=FPackageName::LongPackageNameToFilename(RowAsset,TEXT(".uasset"));
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("ObservationRow: saved %s; visual only; source font=%s"),RowAsset,*GetPathNameSafe(PageFont.FontObject));
    return 0;
}

/** Targeted artist-requested tuning; preserves the existing tree and all other display properties. */
int32 TuneRelatedObservationRow()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,RowAsset);
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Source=Tree ? Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_Source"))) : nullptr;
    auto* Body=Tree ? Cast<UObservationRichTextBlock>(Tree->FindWidget(TEXT("Text_Body"))) : nullptr;
    auto* Divider=Tree ? Cast<UImage>(Tree->FindWidget(TEXT("Image_Divider"))) : nullptr;
    auto* DividerSize=Tree ? Cast<USizeBox>(Tree->FindWidget(TEXT("Size_Divider"))) : nullptr;
    auto* Width=Tree ? Cast<USizeBox>(Tree->FindWidget(TEXT("Size_RowWidth"))) : nullptr;
    auto* Texture=LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/ChatGPT_图像_2026年10月23日_20_56_26"));
    if (!Source || !Body || !Divider || !DividerSize || !Texture || Texture->Source.GetFormat()!=TSF_BGRA8) return 1;
    if (!Width && (!Tree->RootWidget || Tree->RootWidget->GetFName()!=TEXT("Box_Row"))) return 1;
    TArray64<uint8> Bytes; if (!Texture->Source.GetMipData(Bytes,0)) return 1;
    const int32 W=Texture->Source.GetSizeX(),H=Texture->Source.GetSizeY();
    int32 X0=W,Y0=H,X1=-1,Y1=-1;
    for (int32 Y=0;Y<H;++Y) for (int32 X=0;X<W;++X)
        if (Bytes[(int64(Y)*W+X)*4+3]>16)
        { X0=FMath::Min(X0,X);Y0=FMath::Min(Y0,Y);X1=FMath::Max(X1,X);Y1=FMath::Max(Y1,Y); }
    if (X1<X0 || Y1<Y0) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(RowAsset,TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("ObservationRowTune_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_RelatedObservationRow.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    if (!Width)
    {
        auto* Original=Tree->RootWidget.Get();
        auto* Wrapper=Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("Box_WidthClamp"));
        Wrapper->SetVisibility(ESlateVisibility::HitTestInvisible);
        Width=Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),TEXT("Size_RowWidth"));
        Wrapper->AddChildToVerticalBox(Width)->SetHorizontalAlignment(HAlign_Center);
        Width->AddChild(Original); Tree->RootWidget=Wrapper;
    }
    Width->SetWidthOverride(600.f);
    auto Font=Source->GetFont(); Font.Size=18; Source->SetFont(Font);
    auto Style=Body->GetCurrentDefaultTextStyle(); Style.Font.Size=19; Body->SetDefaultTextStyle(Style);
    const float Height=FMath::Max(6.f,600.f*float(Y1-Y0+1)/float(X1-X0+1));
    FSlateBrush Brush=Divider->GetBrush(); Brush.SetResourceObject(Texture);
    Brush.DrawAs=ESlateBrushDrawType::Image; Brush.ImageSize=FVector2D(600.f,Height);
    Brush.SetUVRegion(FBox2f(FVector2f(float(X0)/W,float(Y0)/H),FVector2f(float(X1+1)/W,float(Y1+1)/H)));
    Divider->SetBrush(Brush); Divider->SetRenderOpacity(1.f); DividerSize->SetHeightOverride(Height);
    Tree->ForEachWidget([BP](UWidget* Widget)
    {
        if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName())) BP->OnVariableAdded(Widget->GetFName());
    });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    BP->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignTimeSize=FVector2D(600.f,140.f);
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("ObservationRowTune: saved width600 fonts18/19 divider=%s height=%.2f UV=%d,%d-%d,%d backup=%s"),
        *Texture->GetPathName(),Height,X0,Y0,X1,Y1,*Backup);
    return 0;
}

/** Targeted row proportions, without writing the artist's containing page. */
static int32 LayoutObservationRow(bool bReferenceProportions)
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,RowAsset);
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Source=Tree ? Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_Source"))) : nullptr;
    auto* Body=Tree ? Cast<UObservationRichTextBlock>(Tree->FindWidget(TEXT("Text_Body"))) : nullptr;
    auto* Width=Tree ? Cast<USizeBox>(Tree->FindWidget(TEXT("Size_RowWidth"))) : nullptr;
    auto* Picture=Tree ? Cast<USizeBox>(Tree->FindWidget(TEXT("Size_Illustration"))) : nullptr;
    auto* Content=Tree ? Cast<UHorizontalBox>(Tree->FindWidget(TEXT("Box_Content"))) : nullptr;
    auto* Divider=Tree ? Cast<UImage>(Tree->FindWidget(TEXT("Image_Divider"))) : nullptr;
    auto* DividerSize=Tree ? Cast<USizeBox>(Tree->FindWidget(TEXT("Size_Divider"))) : nullptr;
    auto* SourceSlot=Source ? Cast<UVerticalBoxSlot>(Source->Slot) : nullptr;
    auto* PictureSlot=Picture ? Cast<UHorizontalBoxSlot>(Picture->Slot) : nullptr;
    auto* ContentSlot=Content ? Cast<UVerticalBoxSlot>(Content->Slot) : nullptr;
    auto* DividerSlot=DividerSize ? Cast<UVerticalBoxSlot>(DividerSize->Slot) : nullptr;
    auto* Texts=Tree ? Tree->FindWidget(TEXT("Box_Text")) : nullptr;
    auto* TextSlot=Texts ? Cast<UHorizontalBoxSlot>(Texts->Slot) : nullptr;
    if (!SourceSlot || !PictureSlot || !ContentSlot || !DividerSlot || !TextSlot || !Body || !Width || !Divider) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(RowAsset,TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        ((bReferenceProportions ? TEXT("ObservationReference_") : TEXT("ObservationCompact_"))+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_RelatedObservationRow.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    const float RowWidth=bReferenceProportions ? 660.f : 560.f;
    Width->SetWidthOverride(RowWidth);
    Picture->SetWidthOverride(bReferenceProportions ? 148.f : 104.f);
    Picture->SetHeightOverride(bReferenceProportions ? 82.f : 52.f);
    TextSlot->SetVerticalAlignment(bReferenceProportions ? VAlign_Center : VAlign_Fill);
    PictureSlot->SetPadding(FMargin(0.f,0.f,bReferenceProportions ? 14.f : 12.f,0.f));
    ContentSlot->SetPadding(bReferenceProportions ? FMargin(2.f,4.f,2.f,4.f) : FMargin(2.f,1.f,4.f,1.f));
    SourceSlot->SetPadding(FMargin(0.f,0.f,0.f,1.f));
    auto Font=Source->GetFont(); Font.Size=bReferenceProportions ? 15 : 13; Source->SetFont(Font);
    auto Style=Body->GetCurrentDefaultTextStyle(); Style.Font.Size=bReferenceProportions ? 17 : 14; Body->SetDefaultTextStyle(Style);
    Body->SetLineHeightPercentage(1.f);
    auto Brush=Divider->GetBrush();
    const float Height=Brush.ImageSize.X>0.f ? Brush.ImageSize.Y*RowWidth/Brush.ImageSize.X : 10.f;
    Brush.ImageSize=FVector2D(RowWidth,Height); Divider->SetBrush(Brush); DividerSize->SetHeightOverride(Height);
    DividerSlot->SetPadding(FMargin(0.f,0.f,0.f,bReferenceProportions ? 0.f : 1.f));
    DividerSize->bIsVariable=true;
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    BP->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignTimeSize=FVector2D(RowWidth,bReferenceProportions ? 100.f : 80.f);
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("ObservationLayout: saved width%.0f reference=%d; backup=%s"),RowWidth,bReferenceProportions,*Backup);
    return 0;
}

int32 CompactRelatedObservationRow() { return LayoutObservationRow(false); }
int32 ArrangeReferenceObservationRows() { return LayoutObservationRow(true); }

/** Shorten only the line artwork, preserving the artist's row spacing and text. */
int32 ShortenObservationDividers()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,RowAsset);
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Frame=Tree ? Cast<USizeBox>(Tree->FindWidget(TEXT("Size_Divider"))) : nullptr;
    auto* Image=Tree ? Cast<UImage>(Tree->FindWidget(TEXT("Image_Divider"))) : nullptr;
    auto* FrameSlot=Frame ? Cast<UVerticalBoxSlot>(Frame->Slot) : nullptr;
    auto* ImageSlot=Image ? Cast<USizeBoxSlot>(Image->Slot) : nullptr;
    if (!FrameSlot || !ImageSlot) return 1;
    auto* RowWidth=Cast<USizeBox>(Tree->FindWidget(TEXT("Size_RowWidth")));
    auto* Picture=Cast<USizeBox>(Tree->FindWidget(TEXT("Size_Illustration")));
    auto* Content=Tree->FindWidget(TEXT("Box_Content"));
    auto* ContentSlot=Content ? Cast<UVerticalBoxSlot>(Content->Slot) : nullptr;
    auto* Desk=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch"));
    auto* CommissionImage=Desk && Desk->WidgetTree ? Cast<UImage>(Desk->WidgetTree->FindWidget(TEXT("Image_Commission"))) : nullptr;
    auto* Texture=CommissionImage ? Cast<UTexture2D>(CommissionImage->GetBrush().GetResourceObject()) : nullptr;
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!RowWidth || !Picture || !ContentSlot || !Texture || Texture->GetSizeY()<=0) return 1;
    const float PictureWidth=FMath::Min(Picture->GetWidthOverride(),
        Picture->GetHeightOverride()*float(Texture->GetSizeX())/Texture->GetSizeY());
    const auto ContentPadding=ContentSlot->GetPadding();
    const float Left=ContentPadding.Left+(Picture->GetWidthOverride()-PictureWidth)*.5f;
    const float LineWidth=RowWidth->GetWidthOverride()-Left-ContentPadding.Right;
    auto Brush=Image->GetBrush();
    if (Brush.ImageSize.X<=0.f) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(RowAsset,TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("ObservationShortLines_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_RelatedObservationRow.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    const float Height=Brush.ImageSize.Y*LineWidth/Brush.ImageSize.X;
    Frame->SetWidthOverride(LineWidth);
    FrameSlot->SetHorizontalAlignment(HAlign_Left);
    auto Padding=FrameSlot->GetPadding(); Padding.Left=Left; Padding.Right=ContentPadding.Right;
    FrameSlot->SetPadding(Padding);
    ImageSlot->SetVerticalAlignment(VAlign_Center);
    Brush.ImageSize=FVector2D(LineWidth,Height); Image->SetBrush(Brush);
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("ObservationShortLines: width%.2f left%.2f imageHeight%.2f frameHeight%.2f; backup=%s"),
        LineWidth,Left,Height,Frame->GetHeightOverride(),*Backup);
    return 0;
}

/** Preview data is transient; never modifies/saves page assets or narrative DataAssets. */
static int32 RenderRelatedObservationPreview(bool bRequireThreeRows)
{
    if (!FSlateApplication::IsInitialized())
    {
        UE_LOG(LogTemp, Error, TEXT("ObservationRow: preview requires editor Slate; use -ExecCmds=Dispatch.PreviewObservationRow,Quit instead of -run"));
        return 1;
    }
    auto* RowClass=LoadClass<URelatedObservationRowBase>(nullptr,*(FString(RowAsset)+TEXT(".WBP_RelatedObservationRow_C")));
    auto* DeskClass=LoadClass<UCommissionDispatchUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if (!RowClass || !DeskClass) return 1;
    auto* Desk=NewObject<UCommissionDispatchUIBase>(GetTransientPackage(),DeskClass); Desk->Initialize();
    Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);
    auto* Page=Desk->GetPage(ECommissionDispatchPageMode::InProgress);
    auto* Entries=Page ? Cast<UVerticalBox>(Page->FindPageWidget(TEXT("Box_RelatedObservationEntries"))) : nullptr;
    auto* Scroll=Page ? Cast<UScrollBox>(Page->FindPageWidget(TEXT("Scroll_RelatedObservations"))) : nullptr;
    if (!Entries || !Scroll) return 1;
    UTexture2D* Illustration=nullptr;
    Desk->WidgetTree->ForEachWidget([&](UWidget* Widget)
    {
        if (auto* Image=Cast<UImage>(Widget); Image && Image->GetFName()==TEXT("Image_Commission"))
            Illustration=Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
    });
    if (!Illustration) Illustration=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/Inventory_UI/Quest/007"));
    TArray<URelatedObservationRowBase*> Rows;
    for (int32 I=0;I<3;++I)
    {
        auto* Row=NewObject<URelatedObservationRowBase>(GetTransientPackage(),RowClass); Row->Initialize();
        Row->SourceLine=FText::FromString(FString::Printf(TEXT("第 %d 日 · 见闻排版示例"),3-I));
        Row->BodyText=FText::FromString(I==0 ? TEXT("这里展示与委托有关的描述，<mark>重点信息</>使用淡黄底纹强调。") :
            I==1 ? TEXT("<mark>较长的重点文字也会跟随正文自然换行</>，这里只验证显示效果。") :
            TEXT("这里是普通正文示例。插图、来源与正文都可以在独立控件里继续调整。"));
        Row->Illustration=Illustration;
        Row->bShowDivider=I<2;
        Entries->AddChildToVerticalBox(Row)->SetHorizontalAlignment(HAlign_Fill);
        Rows.Add(Row);
    }
    auto CheckThreeRows=[&]()
    {
        const auto View=Scroll->GetCachedGeometry();
        const auto First=Rows[0]->GetCachedGeometry(),Last=Rows.Last()->GetCachedGeometry();
        const float Top=View.AbsoluteToLocal(First.LocalToAbsolute(FVector2D::ZeroVector)).Y;
        const float Bottom=View.AbsoluteToLocal(Last.LocalToAbsolute(Last.GetLocalSize())).Y;
        const auto PictureGeometry=Rows[0]->WidgetTree->FindWidget(TEXT("Image_Illustration"))->GetCachedGeometry();
        const auto TextGeometry=Rows[0]->WidgetTree->FindWidget(TEXT("Text_Body"))->GetCachedGeometry();
        const auto DividerGeometry=Rows[0]->WidgetTree->FindWidget(TEXT("Image_Divider"))->GetCachedGeometry();
        const float PictureLeft=First.AbsoluteToLocal(PictureGeometry.LocalToAbsolute(FVector2D::ZeroVector)).X;
        const float TextRight=First.AbsoluteToLocal(TextGeometry.LocalToAbsolute(TextGeometry.GetLocalSize())).X;
        const float DividerLeft=First.AbsoluteToLocal(DividerGeometry.LocalToAbsolute(FVector2D::ZeroVector)).X;
        const float DividerRight=First.AbsoluteToLocal(DividerGeometry.LocalToAbsolute(DividerGeometry.GetLocalSize())).X;
        const bool bEdgesAligned=FMath::Abs(DividerLeft-PictureLeft)<.75f && FMath::Abs(DividerRight-TextRight)<.75f;
        UE_LOG(LogTemp,Display,TEXT("ObservationLineEdges: pictureLeft=%.2f textRight=%.2f line=%.2f..%.2f aligned=%d"),
            PictureLeft,TextRight,DividerLeft,DividerRight,bEdgesAligned);
        for (int32 I=1;I<=3;++I)
            if (auto* Empty=Page->FindPageWidget(FName(*FString::Printf(TEXT("Image_CarriedEmpty_%d"),I))))
            {
                auto* Layers=Page->FindPageWidget(FName(*FString::Printf(TEXT("Overlay_CarriedSlot_%d"),I)));
                const auto EmptyGeometry=Empty->GetCachedGeometry();
                const auto PageGeometry=Page->GetCachedGeometry();
                const auto A=PageGeometry.AbsoluteToLocal(EmptyGeometry.LocalToAbsolute(FVector2D::ZeroVector));
                const auto B=PageGeometry.AbsoluteToLocal(EmptyGeometry.LocalToAbsolute(EmptyGeometry.GetLocalSize()));
                UE_LOG(LogTemp,Display,TEXT("CarriedEmptyPreview: slot%d frame=%s image=%.2fx%.2f visible=%d"),
                    I,*Layers->GetCachedGeometry().GetLocalSize().ToString(),B.X-A.X,B.Y-A.Y,Empty->IsVisible());
            }
        int32 VisibleDividers=0;
        for (auto* Row : Rows)
            if (auto* Divider=Row->WidgetTree->FindWidget(TEXT("Size_Divider")); Divider && Divider->GetVisibility()!=ESlateVisibility::Collapsed)
                ++VisibleDividers;
        const bool bFits=View.GetLocalSize().Y>0.f && First.GetLocalSize().Y>0.f && Last.GetLocalSize().Y>0.f
            && VisibleDividers==2
            && Top>=-.5f && Bottom<=View.GetLocalSize().Y+.5f;
        UE_LOG(LogTemp,Display,TEXT("ObservationCompactPreview: viewport=%.2f firstTop=%.2f thirdBottom=%.2f heights=%.2f/%.2f/%.2f fullThree=%d dividers=%d rowWidth=%.2f"),
            View.GetLocalSize().Y,Top,Bottom,Rows[0]->GetCachedGeometry().GetLocalSize().Y,
            Rows[1]->GetCachedGeometry().GetLocalSize().Y,Rows[2]->GetCachedGeometry().GetLocalSize().Y,bFits,VisibleDividers,
            Rows[0]->WidgetTree->FindWidget(TEXT("Size_RowWidth"))->GetCachedGeometry().GetLocalSize().X);
        if (bRequireThreeRows && !bFits) UE_LOG(LogTemp,Error,TEXT("ObservationCompactPreview: third row does not fit entirely"));
        if (bRequireThreeRows && !bEdgesAligned) UE_LOG(LogTemp,Error,TEXT("ObservationLineEdges: divider endpoints do not match illustration/text edges"));
        return !bRequireThreeRows || (bFits && bEdgesAligned);
    };
    if (!RenderObservationWidget(Desk,FVector2D(1920,1080),TEXT("Book.bmp"),CheckThreeRows)) return 1;
    if (bRequireThreeRows && !RenderObservationWidget(Desk,FVector2D(1280,960),TEXT("Book_Three_1280.bmp"),CheckThreeRows)) return 1;
    Scroll->SetScrollOffset(140.f);
    if (!RenderObservationWidget(Desk,FVector2D(1920,1080),TEXT("Book_Scrolled.bmp"))) return 1;
    auto* Standalone=NewObject<URelatedObservationRowBase>(GetTransientPackage(),RowClass); Standalone->Initialize();
    Standalone->Illustration=Illustration;
    if (!RenderObservationWidget(Standalone,FVector2D(660,150),TEXT("Row.bmp"))) return 1;
    Standalone->Illustration=nullptr;
    Standalone->BodyText=FText::FromString(TEXT("普通正文。<mark>这一段较长的重点文字需要在窄宽度里连续换行，底色也应该沿着每一行文字绘制</>，后面继续普通正文，查看整条内容能否完整展示。"));
    Standalone->SynchronizeProperties();
    if (!RenderObservationWidget(Standalone,FVector2D(440,360),TEXT("Wrap_NoImage.bmp"))) return 1;
    UE_LOG(LogTemp,Display,TEXT("ObservationRow: four transient previews saved; authored pages unchanged"));
    return 0;
}

int32 PreviewRelatedObservationRow() { return RenderRelatedObservationPreview(false); }

static FAutoConsoleCommand ObservationRowPreviewCommand(
    TEXT("Dispatch.PreviewObservationRow"), TEXT("Render transient observation-row visual previews without saving page assets."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        if (PreviewRelatedObservationRow()!=0) UE_LOG(LogTemp,Error,TEXT("ObservationRow: preview failed"));
    }));

static FAutoConsoleCommand ObservationThreeRowsPreviewCommand(
    TEXT("Dispatch.PreviewObservationThreeRows"),TEXT("Render three rows and require their full geometry to fit the current saved viewport."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        if (RenderRelatedObservationPreview(true)!=0) UE_LOG(LogTemp,Error,TEXT("ObservationCompactPreview: preview failed"));
    }));
