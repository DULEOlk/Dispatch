#include "WidgetBlueprint.h"
#include "Widget/QuestListItemWidget.h"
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

int32 AddAwaitingReportStamp()
{
    const FString Name=TEXT("T_NotebookQuest_StampAwaitingReport");
    const FString Package=TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/")+Name;
    auto* Texture=FPackageName::DoesPackageExist(Package)?LoadObject<UTexture2D>(nullptr,*Package):nullptr;
    if(!Texture)
    {
        TArray<uint8> Bytes;const auto File=FPaths::ProjectContentDir()/TEXT("UI/Inventory_UI/QuestPage/QuestList/SourcePNG")/(Name+TEXT(".png"));
        if(!FFileHelper::LoadFileToArray(Bytes,*File))return 1;const uint8* Begin=Bytes.GetData();
        auto* Factory=NewObject<UTextureFactory>();Texture=Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),CreatePackage(*Package),FName(*Name),RF_Public|RF_Standalone,nullptr,TEXT("png"),Begin,Begin+Bytes.Num(),GWarn));
        if(!Texture)return 1;FAssetRegistryModule::AssetCreated(Texture);
    }
    Texture->LODGroup=TEXTUREGROUP_UI;Texture->CompressionSettings=TC_EditorIcon;Texture->SRGB=true;Texture->NeverStream=true;
    Texture->PowerOfTwoMode=ETexturePowerOfTwoSetting::PadToPowerOfTwo;Texture->PaddingColor=FColor::Transparent;
    Texture->MipGenSettings=TMGS_SimpleAverage;Texture->Filter=TF_Trilinear;Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;
    Texture->PostEditChange();FAssetCompilingManager::Get().FinishAllCompilation();
    auto Save=[](UObject* Object){FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;return UPackage::SavePackage(Object->GetOutermost(),Object,*FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(),TEXT(".uasset")),Args);};
    if(!Save(Texture))return 1;
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem"));
    if(!BP)return 1;
    const auto File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const auto Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("AwaitingReport_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_QuestListItem.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);if(IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK)return 1;
    BP->Modify();FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error || !BP->GeneratedClass)return 1;
    auto* Row=BP->GeneratedClass->GetDefaultObject<UQuestListItemWidget>();if(!Row)return 1;Row->Modify();
    auto& Brush=Row->AwaitingReportStampBrush;Brush.SetResourceObject(Texture);Brush.DrawAs=ESlateBrushDrawType::Image;
    Brush.ImageSize=FVector2D(Texture->Source.GetSizeX(),Texture->Source.GetSizeY());
    const FVector2D UV(float(Texture->Source.GetSizeX())/Texture->GetSizeX(),float(Texture->Source.GetSizeY())/Texture->GetSizeY());
    Brush.SetUVRegion(FBox2D(FVector2D::ZeroVector,UV));
    Brush.TintColor=FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("B18A42")));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);if(!Save(BP))return 1;
    UE_LOG(LogTemp,Display,TEXT("AwaitingReportStamp: source=%dx%d padded=%dx%d UV=%s; gold tint, backup=%s"),Texture->Source.GetSizeX(),Texture->Source.GetSizeY(),Texture->GetSizeX(),Texture->GetSizeY(),*UV.ToString(),*Backup);return 0;
}
