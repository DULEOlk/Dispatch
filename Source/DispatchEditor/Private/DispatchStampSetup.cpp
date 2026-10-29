#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Factories/TextureFactory.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetCompilingManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

namespace {
bool SaveStampObject(UObject* Object)
{
    const FString File=FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(),TEXT(".uasset"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    return UPackage::SavePackage(Object->GetOutermost(),Object,*File,Args);
}
UTexture2D* ImportStamp(const TCHAR* Name,FSlateBrush& Brush,const TCHAR* Folder=TEXT("UI/Commission/Dispatch/Stamps"))
{
    const FString Path=FString(TEXT("/Game/"))+Folder+TEXT("/")+Name;
    auto* Texture=LoadObject<UTexture2D>(nullptr,*Path);
    if (!Texture)
    {
        const FString File=FPaths::ProjectContentDir()/Folder/TEXT("SourcePNG")/(FString(Name)+TEXT(".png"));
        TArray<uint8> Bytes; if (!FFileHelper::LoadFileToArray(Bytes,*File)) return nullptr;
        const uint8* Begin=Bytes.GetData(); auto* Factory=NewObject<UTextureFactory>();
        Texture=Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),CreatePackage(*Path),FName(Name),RF_Public|RF_Standalone,nullptr,TEXT("png"),Begin,Begin+Bytes.Num(),GWarn));
        if (!Texture) return nullptr; FAssetRegistryModule::AssetCreated(Texture);
    }
    Texture->LODGroup=TEXTUREGROUP_UI; Texture->CompressionSettings=TC_EditorIcon;
    Texture->PowerOfTwoMode=ETexturePowerOfTwoSetting::StretchToPowerOfTwo;
    Texture->MipGenSettings=TMGS_SimpleAverage; Texture->Filter=TF_Trilinear;
    Texture->AddressX=TA_Clamp; Texture->AddressY=TA_Clamp; Texture->SRGB=true; Texture->NeverStream=true; Texture->PostEditChange();
    TArray64<uint8> Pixels; if (Texture->Source.GetFormat()!=TSF_BGRA8 || !Texture->Source.GetMipData(Pixels,0)) return nullptr;
    const int32 W=Texture->Source.GetSizeX(),H=Texture->Source.GetSizeY(); int32 L=W,T=H,R=-1,B=-1;
    for(int32 Y=0;Y<H;++Y) for(int32 X=0;X<W;++X)
        if(Pixels[(int64(Y)*W+X)*4+3]>8) {L=FMath::Min(L,X); T=FMath::Min(T,Y); R=FMath::Max(R,X); B=FMath::Max(B,Y);}
    if(R<L || B<T) return nullptr;
    L=FMath::Max(0,L-2);T=FMath::Max(0,T-2);R=FMath::Min(W-1,R+2);B=FMath::Min(H-1,B+2);
    Brush=FSlateBrush(); Brush.SetResourceObject(Texture); Brush.DrawAs=ESlateBrushDrawType::Image;
    Brush.TintColor=FLinearColor::White; Brush.ImageSize=FVector2D(R-L+1,B-T+1);
    Brush.SetUVRegion(FBox2f(FVector2f(float(L)/W,float(T)/H),FVector2f(float(R+1)/W,float(B+1)/H)));
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!SaveStampObject(Texture)) return nullptr;
    UE_LOG(LogTemp,Display,TEXT("DispatchStamps: %s alpha=%d,%d..%d,%d mips=%d"),Name,L,T,R,B,Texture->GetNumMips());
    return Texture;
}
}

int32 ReplaceDispatchStamps()
{
    const TCHAR* Names[]={TEXT("T_Dispatch_StampReturned"),TEXT("T_Dispatch_StampInProgress"),TEXT("T_Dispatch_StampItemUsed"),TEXT("T_Dispatch_StampItemLost"),TEXT("T_Dispatch_StampItemReturned")};
    FSlateBrush Brushes[5];
    for(int32 I=0;I<5;++I) if(!ImportStamp(Names[I],Brushes[I])) return 1;
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("DispatchStamps_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    for(int32 PageIndex=0;PageIndex<2;++PageIndex)
    {
        const FString Name=PageIndex==0 ? TEXT("WBP_DispatchPage_Completed") : TEXT("WBP_DispatchPage_InProgress");
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,*(FString(TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/"))+Name));
        auto* Tree=BP ? BP->WidgetTree.Get() : nullptr; if(!Tree) return 1;
        const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
        if(IFileManager::Get().Copy(*(Backup/(Name+TEXT(".uasset"))),*File,false)!=COPY_OK) return 1;
        BP->Modify();Tree->Modify();
        const FName FrameName=PageIndex==0 ? TEXT("Border_ReturnedStamp") : TEXT("Border_InProgressStamp");
        auto* Frame=Cast<UBorder>(Tree->FindWidget(FrameName));
        UCanvasPanel* StampCanvas=nullptr;
        if (!Frame)
        {
            auto* Parent=Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_NPCInfo"))); if(!Parent) return 1;
            Frame=Tree->ConstructWidget<UBorder>(UBorder::StaticClass(),FrameName); Parent->AddChildToCanvas(Frame)->SetPosition(FVector2D(522.f,168.f));
            StampCanvas=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("Canvas_InProgressStamp")); Frame->SetContent(StampCanvas);
        }
        else StampCanvas=Cast<UCanvasPanel>(Frame->GetContent());
        if(!StampCanvas) return 1;
        Frame->SetBrush(Brushes[PageIndex]); Frame->SetBrushColor(FLinearColor::White); Frame->SetPadding(FMargin(0));
        Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
        const float Height=160.f*Brushes[PageIndex].ImageSize.Y/Brushes[PageIndex].ImageSize.X;
        CastChecked<UCanvasPanelSlot>(Frame->Slot)->SetSize(FVector2D(160.f,Height));
        if(auto* OldText=Tree->FindWidget(TEXT("Text_ReturnedStamp"))) OldText->SetVisibility(ESlateVisibility::Collapsed);
        const FName DayName=PageIndex==0 ? TEXT("Text_ReturnedDay") : TEXT("Text_InProgressDay");
        auto* Day=Cast<UTextBlock>(Tree->FindWidget(DayName));
        if(!Day) {Day=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),DayName);StampCanvas->AddChildToCanvas(Day);}
        auto* FontSource=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_NPCName"))); if(!FontSource) return 1;
        auto Font=FontSource->GetFont(); Font.Size=16;Day->SetFont(Font);
        Day->SetColorAndOpacity(PageIndex==0 ? FLinearColor(.035f,.085f,.035f) : FLinearColor(.25f,.025f,.01f));Day->SetJustification(ETextJustify::Center);Day->bIsVariable=true;
        auto* DaySlot=CastChecked<UCanvasPanelSlot>(Day->Slot);DaySlot->SetPosition(FVector2D(4.f,Height*.62f));DaySlot->SetSize(FVector2D(152.f,Height*.31f));
        if(PageIndex==0)
            for(int32 I=1;I<=3;++I)
            {
                auto* Result=Cast<UBorder>(Tree->FindWidget(FName(*FString::Printf(TEXT("Border_CarriedItemResult_%d"),I))));
                auto* Label=Tree->FindWidget(FName(*FString::Printf(TEXT("Text_CarriedItemResult_%d"),I)));
                if(!Result || !Label) return 1;
                Result->SetBrush(Brushes[I+1]); Result->SetBrushColor(FLinearColor::White); Result->SetPadding(FMargin(0));
                Label->SetVisibility(ESlateVisibility::Collapsed);
                const float ResultHeight=128.f*Brushes[I+1].ImageSize.Y/Brushes[I+1].ImageSize.X;
                CastChecked<UCanvasPanelSlot>(Result->Slot)->SetSize(FVector2D(128.f,ResultHeight));
            }
        Tree->ForEachWidget([BP](UWidget* W){if(!BP->WidgetVariableNameToGuidMap.Contains(W->GetFName())) BP->OnVariableAdded(W->GetFName());});
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);
        if(BP->Status==BS_Error || !SaveStampObject(BP)) return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("DispatchStamps: saved two pages and five textures; backup=%s"),*Backup);
    return 0;
}

int32 AddProgressStampEstimate()
{
    FSlateBrush Brush;
    if (!ImportStamp(TEXT("T_Dispatch_StampInProgressDoubleLine"),Brush)) return 1;
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Frame=Tree ? Cast<UBorder>(Tree->FindWidget(TEXT("Border_InProgressStamp"))) : nullptr;
    auto* Day=Tree ? Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_InProgressDay"))) : nullptr;
    auto* Canvas=Frame ? Cast<UCanvasPanel>(Frame->GetContent()) : nullptr;
    if (!Canvas || !Day) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("ProgressEstimate_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    Frame->SetBrush(Brush);
    const float Height=160.f*Brush.ImageSize.Y/Brush.ImageSize.X;
    CastChecked<UCanvasPanelSlot>(Frame->Slot)->SetSize(FVector2D(160.f,Height));
    auto DayFont=Day->GetFont(); DayFont.Size=14; Day->SetFont(DayFont);
    auto* DaySlot=CastChecked<UCanvasPanelSlot>(Day->Slot);
    DaySlot->SetPosition(FVector2D(4.f,Height*.47f)); DaySlot->SetSize(FVector2D(152.f,Height*.23f));
    auto* Estimate=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_InProgressEstimate")));
    if (!Estimate)
    { Estimate=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Text_InProgressEstimate")); Canvas->AddChildToCanvas(Estimate); }
    DayFont.Size=12; Estimate->SetFont(DayFont); Estimate->SetColorAndOpacity(Day->GetColorAndOpacity()); Estimate->SetJustification(ETextJustify::Center);
    Estimate->bIsVariable=true; Estimate->SetVisibility(ESlateVisibility::HitTestInvisible);
    Estimate->SetText(FText::FromString(TEXT("预计 2–3 日")));
    auto* EstimateSlot=CastChecked<UCanvasPanelSlot>(Estimate->Slot);
    EstimateSlot->SetPosition(FVector2D(4.f,Height*.72f)); EstimateSlot->SetSize(FVector2D(152.f,Height*.22f));
    if (!BP->WidgetVariableNameToGuidMap.Contains(Estimate->GetFName())) BP->OnVariableAdded(Estimate->GetFName());
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error || !SaveStampObject(BP)) return 1;
    UE_LOG(LogTemp,Display,TEXT("ProgressEstimate: saved 160x%.2f double-line stamp; day/estimate separate text; backup=%s"),Height,*Backup);
    return 0;
}

int32 AddObservationEmptyDecoration()
{
    FSlateBrush Brush;
    auto* Texture=ImportStamp(TEXT("T_Dispatch_NoObservations"),Brush,TEXT("UI/Commission/Dispatch/Decorations"));
    if (!Texture) return 1;
    // Keep the supplied soft transparency and full source artwork, including its caption.
    Brush.SetUVRegion(FBox2f(FVector2f(0.f,0.f),FVector2f(1.f,1.f)));
    Brush.ImageSize=FVector2D(Texture->Source.GetSizeX(),Texture->Source.GetSizeY());
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Scroll=Tree ? Tree->FindWidget(TEXT("Scroll_RelatedObservations")) : nullptr;
    auto* ScrollSlot=Scroll ? Cast<UCanvasPanelSlot>(Scroll->Slot) : nullptr;
    auto* Parent=Scroll ? Cast<UCanvasPanel>(Scroll->GetParent()) : nullptr;
    if (!Parent || !ScrollSlot) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("ObservationEmpty_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify();Tree->Modify();
    auto* Empty=Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_ObservationEmptyState")));
    if(!Empty) {Empty=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("Canvas_ObservationEmptyState"));Parent->AddChildToCanvas(Empty);}
    Empty->bIsVariable=true;Empty->SetVisibility(ESlateVisibility::SelfHitTestInvisible); Empty->SetClipping(EWidgetClipping::ClipToBoundsAlways);
    auto* EmptySlot=CastChecked<UCanvasPanelSlot>(Empty->Slot);EmptySlot->SetLayout(ScrollSlot->GetLayout());EmptySlot->SetZOrder(ScrollSlot->GetZOrder()+1);
    auto* Image=Cast<UImage>(Tree->FindWidget(TEXT("Image_NoObservations")));
    if(!Image) {Image=Tree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_NoObservations"));Empty->AddChildToCanvas(Image);}
    Image->SetBrush(Brush);Image->SetColorAndOpacity(FLinearColor(.55f,.5f,.42f,.8f));Image->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* ImageSlot=CastChecked<UCanvasPanelSlot>(Image->Slot);ImageSlot->SetAnchors(FAnchors(.5f,.5f));ImageSlot->SetAlignment(FVector2D(.5f,.5f));ImageSlot->SetPosition(FVector2D::ZeroVector);
    ImageSlot->SetSize(FVector2D(600.f,600.f*Brush.ImageSize.Y/Brush.ImageSize.X));
    Tree->ForEachWidget([BP](UWidget* W){if(!BP->WidgetVariableNameToGuidMap.Contains(W->GetFName())) BP->OnVariableAdded(W->GetFName());});
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);
    if(BP->Status==BS_Error || !SaveStampObject(BP)) return 1;
    UE_LOG(LogTemp,Display,TEXT("ObservationEmpty: saved centered decoration; viewport=%s backup=%s"),*EmptySlot->GetSize().ToString(),*Backup);
    return 0;
}
