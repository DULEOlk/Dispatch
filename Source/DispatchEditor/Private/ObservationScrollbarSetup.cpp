#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Engine/Texture2D.h"
#include "AssetCompilingManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

/** Reuses the delivery sheet artwork with native ScrollBox drag/wheel handling. */
int32 InstallObservationScrollbar()
{
    auto* Page=LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Sheet=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection"));
    auto* Scroll=Page && Page->WidgetTree ? Cast<UScrollBox>(Page->WidgetTree->FindWidget(TEXT("Scroll_RelatedObservations"))) : nullptr;
    auto* ScrollSlot=Scroll ? Cast<UCanvasPanelSlot>(Scroll->Slot) : nullptr;
    auto* Canvas=Scroll ? Cast<UCanvasPanel>(Scroll->GetParent()) : nullptr;
    auto Find=[&](const TCHAR* Name)->UWidget* { return Sheet && Sheet->WidgetTree ? Sheet->WidgetTree->FindWidget(Name) : nullptr; };
    auto* Track=Cast<UImage>(Find(TEXT("Image_PreparationScrollTrack")));
    auto* Thumb=Cast<UImage>(Find(TEXT("Image_PreparationScrollThumb")));
    auto* Up=Cast<UButton>(Find(TEXT("Button_PreparationScrollUp")));
    auto* Down=Cast<UButton>(Find(TEXT("Button_PreparationScrollDown")));
    auto* UpImage=Cast<UImage>(Find(TEXT("Image_PreparationScrollUp")));
    auto* DownImage=Cast<UImage>(Find(TEXT("Image_PreparationScrollDown")));
    if (!ScrollSlot || !Canvas || !Track || !Thumb || !Up || !Down || !UpImage || !DownImage
        || ScrollSlot->GetAnchors().Minimum!=ScrollSlot->GetAnchors().Maximum || ScrollSlot->GetSize().Y<80.f) return 1;
    TArray<UTexture2D*> Textures;
    for (auto* Image : {Track,Thumb,UpImage,DownImage})
    {
        auto* Texture=Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
        if (!Texture) return 1;
        Textures.AddUnique(Texture);
    }
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("ObservationScrollbar_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    TArray<UObject*> Assets; Assets.Add(Page); for (auto* Texture:Textures) Assets.Add(Texture);
    for (auto* Asset:Assets)
    {
        const FString File=FPackageName::LongPackageNameToFilename(Asset->GetOutermost()->GetName(),TEXT(".uasset"));
        if (IFileManager::Get().Copy(*(Backup/(Asset->GetName()+TEXT(".uasset"))),*File,false)!=COPY_OK) return 1;
    }
    for (auto* Texture:Textures)
    {
        UE_LOG(LogTemp,Display,TEXT("ObservationScrollbar BEFORE %s source=%dx%d mips=%d filter=%d"),
            *Texture->GetName(),Texture->Source.GetSizeX(),Texture->Source.GetSizeY(),Texture->GetNumMips(),int32(Texture->Filter));
        Texture->Modify();
        // Build-only resize preserves normalized sprite UVs, unlike transparent padding.
        Texture->PowerOfTwoMode=ETexturePowerOfTwoSetting::StretchToPowerOfTwo;
        Texture->MipGenSettings=TMGS_SimpleAverage; Texture->Filter=TF_Trilinear;
        Texture->NeverStream=true; Texture->AddressX=TA_Clamp; Texture->AddressY=TA_Clamp;
        Texture->PostEditChange();
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (auto* Texture:Textures)
    {
        UE_LOG(LogTemp,Display,TEXT("ObservationScrollbar AFTER %s mips=%d filter=%d"),*Texture->GetName(),Texture->GetNumMips(),int32(Texture->Filter));
        if (Texture->GetNumMips()<2) return 1;
    }
    Page->Modify(); Page->WidgetTree->Modify();
    const auto Position=ScrollSlot->GetPosition(), Size=ScrollSlot->GetSize();
    auto Style=Scroll->GetWidgetBarStyle();
    FSlateBrush Empty; Empty.DrawAs=ESlateBrushDrawType::NoDrawType; Empty.ImageSize=FVector2D::ZeroVector;
    Style.SetVerticalBackgroundImage(Track->GetBrush()).SetVerticalTopSlotImage(Empty).SetVerticalBottomSlotImage(Empty)
        .SetNormalThumbImage(Thumb->GetBrush()).SetHoveredThumbImage(Thumb->GetBrush()).SetDraggedThumbImage(Thumb->GetBrush());
    Scroll->SetWidgetBarStyle(Style); Scroll->SetScrollbarThickness(FVector2D(12.f,12.f));
    Scroll->SetScrollbarPadding(FMargin(0.f,26.f,0.f,26.f));
    Scroll->SetAlwaysShowScrollbar(false); Scroll->SetAlwaysShowScrollbarTrack(false);
    Scroll->SetScrollBarVisibility(ESlateVisibility::Visible);
    auto AddArrow=[&](FName Name,FName ImageName,UButton* SourceButton,UImage* SourceImage,float Y)
    {
        auto* Button=Cast<UButton>(Page->WidgetTree->FindWidget(Name));
        if (!Button)
        {
            Button=Page->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name);
            Button->bIsVariable=true; Button->SetStyle(SourceButton->GetStyle());
            auto* Image=Page->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),ImageName);
            Image->SetBrush(SourceImage->GetBrush()); Image->SetColorAndOpacity(SourceImage->GetColorAndOpacity());
            Image->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* ImageSlot=CastChecked<UButtonSlot>(Button->AddChild(Image));
            ImageSlot->SetPadding(FMargin(0)); ImageSlot->SetHorizontalAlignment(HAlign_Fill); ImageSlot->SetVerticalAlignment(VAlign_Fill);
            auto* Slot=Canvas->AddChildToCanvas(Button);
            Slot->SetPosition(FVector2D(Position.X+Size.X-18.f,Y)); Slot->SetSize(FVector2D(24.f,24.f));
            Slot->SetZOrder(ScrollSlot->GetZOrder()+1);
        }
    };
    AddArrow(TEXT("Button_ObservationScrollUp"),TEXT("Image_ObservationScrollUp"),Up,UpImage,Position.Y);
    AddArrow(TEXT("Button_ObservationScrollDown"),TEXT("Image_ObservationScrollDown"),Down,DownImage,Position.Y+Size.Y-24.f);
    // These heading ornaments include large transparent margins above the interactive layer.
    // Only decorative images pass pointer events through; their artwork/layout stay intact.
    for (const FName Name:{FName(TEXT("Image")),FName(TEXT("Image_6"))})
    {
        auto* Image=Cast<UImage>(Page->WidgetTree->FindWidget(Name));
        auto* Texture=Image ? Cast<UTexture2D>(Image->GetBrush().GetResourceObject()) : nullptr;
        if (Texture && Texture->GetName()==TEXT("ChatGPT_图像_2026年10月23日_18_25_10"))
        {
            UE_LOG(LogTemp,Display,TEXT("ObservationScrollbar: heading %s visibility %d -> HitTestInvisible"),*Image->GetName(),int32(Image->GetVisibility()));
            Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
    }
    Page->WidgetTree->ForEachWidget([Page](UWidget* Widget)
    {
        if (!Page->WidgetVariableNameToGuidMap.Contains(Widget->GetFName())) Page->OnVariableAdded(Widget->GetFName());
    });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Page); FKismetEditorUtilities::CompileBlueprint(Page);
    if (Page->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    for (auto* Asset:Assets)
    {
        const FString File=FPackageName::LongPackageNameToFilename(Asset->GetOutermost()->GetName(),TEXT(".uasset"));
        if (!UPackage::SavePackage(Asset->GetOutermost(),Asset,*File,Args)) return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("ObservationScrollbar: installed native drag/wheel bar and shared arrows; original sheet layout unchanged; backup=%s"),*Backup);
    return 0;
}
