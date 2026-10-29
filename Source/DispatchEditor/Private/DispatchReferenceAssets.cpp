#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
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

int32 ImportDispatchReferenceAssets()
{
    auto Save=[](UObject* Object)
    {FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;const FString File=FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(),TEXT(".uasset"));IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);return UPackage::SavePackage(Object->GetOutermost(),Object,*File,Args);};
    const TCHAR* Names[]={TEXT("T_Observation_ForestTracks"),TEXT("T_Observation_ForestSign"),TEXT("T_Observation_VillageNotice"),TEXT("T_Carried_OldMap"),TEXT("T_Carried_Rope"),TEXT("T_Carried_Medicine")};
    for(const TCHAR* Name:Names)
    {
        const FString Path=FString(TEXT("/Game/UI/Commission/Dispatch/ReferenceAssets/"))+Name;
        auto* Texture=FPackageName::DoesPackageExist(Path) ? LoadObject<UTexture2D>(nullptr,*Path) : nullptr;
        if(!Texture)
        {
            const FString File=FPaths::ProjectContentDir()/TEXT("UI/Commission/Dispatch/ReferenceAssets/SourcePNG")/(FString(Name)+TEXT(".png"));
            TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*File))return 1;const uint8* Begin=Bytes.GetData();
            auto* Factory=NewObject<UTextureFactory>();Texture=Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),CreatePackage(*Path),FName(Name),RF_Public|RF_Standalone,nullptr,TEXT("png"),Begin,Begin+Bytes.Num(),GWarn));
            if(!Texture)return 1;FAssetRegistryModule::AssetCreated(Texture);
        }
        Texture->LODGroup=TEXTUREGROUP_UI;Texture->CompressionSettings=TC_EditorIcon;Texture->SRGB=true;Texture->NeverStream=true;
        Texture->PowerOfTwoMode=ETexturePowerOfTwoSetting::None;
        const bool bPowerOfTwo=FMath::IsPowerOfTwo(Texture->Source.GetSizeX()) && FMath::IsPowerOfTwo(Texture->Source.GetSizeY());
        Texture->MipGenSettings=bPowerOfTwo ? TMGS_SimpleAverage : TMGS_NoMipmaps;Texture->Filter=bPowerOfTwo ? TF_Trilinear : TF_Bilinear;
        Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->PostEditChange();FAssetCompilingManager::Get().FinishAllCompilation();
        if(!Save(Texture))return 1;
        UE_LOG(LogTemp,Display,TEXT("ReferenceAssets: %s source=%dx%d built=%dx%d"),Name,Texture->Source.GetSizeX(),Texture->Source.GetSizeY(),Texture->GetSizeX(),Texture->GetSizeY());
    }
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;if(!Tree)return 1;
    if(Cast<UObservationRichTextBlock>(Tree->FindWidget(TEXT("Text_ExecutionReport"))))return 0;
    auto* Old=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_ExecutionReport")));auto* Layout=Old ? Cast<UCanvasPanelSlot>(Old->Slot) : nullptr;auto* Parent=Old ? Cast<UCanvasPanel>(Old->GetParent()) : nullptr;
    if(!Parent || !Layout)return 1;
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("ReportUnderline_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_Completed.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);if(IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK)return 1;
    const auto Position=Layout->GetLayout();const int32 Z=Layout->GetZOrder();FTextBlockStyle Style;Style.SetFont(Old->GetFont()).SetColorAndOpacity(Old->GetColorAndOpacity());const FText Text=Old->GetText();
    BP->Modify();Tree->Modify();BP->OnVariableRemoved(Old->GetFName());Tree->RemoveWidget(Old);Old->Rename(*MakeUniqueObjectName(GetTransientPackage(),Old->GetClass(),Old->GetFName()).ToString(),GetTransientPackage(),REN_DontCreateRedirectors);
    auto* Rich=Tree->ConstructWidget<UObservationRichTextBlock>(UObservationRichTextBlock::StaticClass(),TEXT("Text_ExecutionReport"));Rich->bIsVariable=true;Rich->SetDefaultTextStyle(Style);Rich->SetAutoWrapText(true);Rich->SetLineHeightPercentage(1.35f);Rich->SetText(Text);Rich->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* NewSlot=Parent->AddChildToCanvas(Rich);NewSlot->SetLayout(Position);NewSlot->SetZOrder(Z);BP->OnVariableAdded(Rich->GetFName());
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error || !Save(BP))return 1;
    UE_LOG(LogTemp,Display,TEXT("ReferenceAssets: report rich-text underline ready; backup=%s"),*Backup);return 0;
}
