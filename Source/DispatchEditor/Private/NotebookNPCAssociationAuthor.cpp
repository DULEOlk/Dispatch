#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "StoryWorkspace/StoryNotebookPreviewData.h"
#include "NPC/NPCDefinition.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Factories/TextureFactory.h"
#include "Engine/Texture2D.h"

namespace
{
UTexture2D* ImportPortrait(const TCHAR* TextureName, const TCHAR* SourceFilename)
{
    const FString PackageName=FString(TEXT("/Game/UI/Notebook/NPCPortraits/"))+TextureName;
    auto* Texture=LoadObject<UTexture2D>(nullptr,*PackageName);
    if(!Texture)
    {
        TArray<uint8> Bytes;
        const FString Source=FPaths::ProjectContentDir()/TEXT("UI/Notebook/NPCPortraits/SourcePNG/")+SourceFilename;
        if(!FFileHelper::LoadFileToArray(Bytes,*Source))return nullptr;
        auto* Factory=NewObject<UTextureFactory>();
        const uint8* Begin=Bytes.GetData();
        Texture=Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),CreatePackage(*PackageName),FName(TextureName),RF_Public|RF_Standalone,nullptr,TEXT("png"),Begin,Begin+Bytes.Num(),GWarn));
        if(!Texture)return nullptr;
        FAssetRegistryModule::AssetCreated(Texture);
    }
    Texture->LODGroup=TEXTUREGROUP_UI;Texture->CompressionSettings=TC_EditorIcon;Texture->MipGenSettings=TMGS_NoMipmaps;Texture->NeverStream=true;Texture->SRGB=true;Texture->PostEditChange();
    return Texture;
}

UNPCDefinition* MakeNPC(const TCHAR* AssetName, const TCHAR* ID, const TCHAR* Name, const TCHAR* Profession,
    const TCHAR* Description, ENPCBodyState Body, ENPCCurrentState State, ENPCMoodState Mood, ENPCTrustLevel Trust,
    UTexture2D* Portrait)
{
    const FString PackageName=FString(TEXT("/Game/Developers/NotebookPreview/NPC/"))+AssetName;
    auto* Existing=LoadObject<UNPCDefinition>(nullptr,*PackageName);
    auto* NPC=Existing;
    if(!NPC)
    {
        auto* Package=CreatePackage(*PackageName);
        NPC=NewObject<UNPCDefinition>(Package,FName(AssetName),RF_Public|RF_Standalone);
        FAssetRegistryModule::AssetCreated(NPC);
    }
    NPC->NPCID=FName(ID);NPC->DisplayName=FText::FromString(Name);NPC->Profession=FText::FromString(Profession);
    NPC->Description=FText::FromString(Description);NPC->InitialBodyState=Body;NPC->InitialCurrentState=State;NPC->InitialMoodState=Mood;NPC->InitialTrustLevel=Trust;NPC->Portrait=Portrait;
    NPC->Modify();NPC->MarkPackageDirty();
    return NPC;
}
}

int32 AuthorNotebookNPCAssociations()
{
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("NotebookNPCMoodPortraits_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    const FString NPCFolder=FPaths::ProjectContentDir()/TEXT("Developers/NotebookPreview/NPC/");
    for(const TCHAR* AssetName:{TEXT("DA_NPC_001_VeraKane"),TEXT("DA_NPC_002_SeverinMoore"),TEXT("DA_NPC_003_RolandGraeve")})
    {
        const FString Source=NPCFolder+AssetName+TEXT(".uasset");
        if(FPaths::FileExists(Source))IFileManager::Get().Copy(*(Backup/TEXT("NPC_")+FString(AssetName)+TEXT(".uasset")),*Source,false);
    }
    const FString SettingsPath=FPaths::ProjectSavedDir()/TEXT("Config/WindowsEditor/EditorPerProjectUserSettings.ini");
    if(FPaths::FileExists(SettingsPath))IFileManager::Get().Copy(*(Backup/TEXT("EditorPerProjectUserSettings.ini")),*SettingsPath,false);
    auto* VeraPortrait=ImportPortrait(TEXT("T_NPC_001_VeraKane_SoftPrint"),TEXT("NPC_001_VeraKane_SoftPrint.png"));
    auto* SeverinPortrait=ImportPortrait(TEXT("T_NPC_002_SeverinMoore_SoftPrint"),TEXT("NPC_002_SeverinMoore_SoftPrint.png"));
    auto* RolandPortrait=ImportPortrait(TEXT("T_NPC_003_RolandGraeve_SoftPrint"),TEXT("NPC_003_RolandGraeve_SoftPrint.png"));
    if(!VeraPortrait||!SeverinPortrait||!RolandPortrait)return 1;
    auto* Vera=MakeNPC(TEXT("DA_NPC_001_VeraKane"),TEXT("NPC_001"),TEXT("维拉·凯恩"),TEXT("赏金猎人"),
        TEXT("常年奔走于王国边境的持牌赏金猎人，擅长追踪、潜入和寻找失踪者。只接受报酬明确的委托，对贵族和教会都保持距离。曾与罗兰共同执行过一次任务，两人至今仍有分歧。"),
        ENPCBodyState::Healthy,ENPCCurrentState::Idle,ENPCMoodState::Alert,ENPCTrustLevel::Stranger,VeraPortrait);
    auto* Severin=MakeNPC(TEXT("DA_NPC_002_SeverinMoore"),TEXT("NPC_002"),TEXT("塞维林·莫尔"),TEXT("教会巡察修士"),
        TEXT("受教会派遣调查北境异常事件的修士，熟悉宗教典籍、古老仪式和地方历史。言谈温和，却很少透露调查目的。对赏金猎人的行事方式颇有微词，也认识罗兰过去所在的军团。"),
        ENPCBodyState::Fatigued,ENPCCurrentState::Working,ENPCMoodState::Calm,ENPCTrustLevel::Neutral,SeverinPortrait);
    auto* Roland=MakeNPC(TEXT("DA_NPC_003_RolandGraeve"),TEXT("NPC_003"),TEXT("罗兰·格雷夫"),TEXT("退役边境军官"),
        TEXT("曾在王国边境军服役多年，熟悉军令、地形和商路护卫。一次失败的军事行动让他失去职务，左腿留下旧伤。如今靠接受委托维持生活，对王都传来的命令始终抱有戒心。"),
        ENPCBodyState::Injured,ENPCCurrentState::Resting,ENPCMoodState::Alert,ENPCTrustLevel::Stranger,RolandPortrait);
    if(!Vera||!Severin||!Roland)return 1;
    TArray<UNPCDefinition*> NPCs={Vera,Severin,Roland};
    for(auto* NPC:NPCs)
    {
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;
        const FString File=FPackageName::LongPackageNameToFilename(NPC->GetOutermost()->GetName(),TEXT(".uasset"));
        if(!UPackage::SavePackage(NPC->GetOutermost(),NPC,*File,Args))return 1;
        UE_LOG(LogTemp,Display,TEXT("NotebookNPC SAVED %s"),*NPC->GetPathName());
    }
    for(auto* Portrait:{VeraPortrait,SeverinPortrait,RolandPortrait})
    {
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;
        const FString File=FPackageName::LongPackageNameToFilename(Portrait->GetOutermost()->GetName(),TEXT(".uasset"));
        if(!UPackage::SavePackage(Portrait->GetOutermost(),Portrait,*File,Args))return 1;
    }
    auto* Settings=GetMutableDefault<UStoryWorkspaceEditorSettings>();
    if(Settings->NotebookPreviewQuests.Num()!=6)return 1;
    Settings->NotebookPreviewQuests[0].Executor.Reset();Settings->NotebookPreviewQuests[1].Executor.Reset();Settings->NotebookPreviewQuests[2].Executor.Reset();
    Settings->NotebookPreviewQuests[3].Executor=Vera;Settings->NotebookPreviewQuests[4].Executor=Severin;Settings->NotebookPreviewQuests[5].Executor=Roland;
    Settings->SaveConfig();
    UE_LOG(LogTemp,Display,TEXT("NotebookNPC SAVED: moods #1=Alert #2=Calm #3=Alert; portraits #1-#3=768x768 SoftPrint; associations preserved #4=NPC_001 #5=NPC_002 #6=NPC_003; backup=%s"),*Backup);
    return 0;
}
