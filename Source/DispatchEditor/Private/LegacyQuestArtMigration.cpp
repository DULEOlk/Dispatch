#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Commission/CommissionDefinition.h"
#include "Quest/ReadableContentTypes.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

// Explicit maintenance command; never runs as part of normal gameplay or preview.
int32 MigrateLegacyQuestArt(bool bApply)
{
    const FString Legacy(TEXT("/Game/UI/Quest_Notice/Quest/"));
    auto Texture = [](const TCHAR* Path) { return LoadObject<UTexture2D>(nullptr, Path); };
    UTexture2D* Card = Texture(TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_04_VanishedCaravan"));
    UTexture2D* Main = Texture(TEXT("/Game/UI/Notebook/CommissionMain/T_CommissionMain_04_VanishedCaravan"));
    UTexture2D* Inset = Texture(TEXT("/Game/UI/Notebook/CommissionInsets/T_CommissionInsets_04_VanishedCaravan"));
    UTexture2D* DeerCard = Texture(TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_03_HeartlessDeer"));
    UTexture2D* DeerMain = Texture(TEXT("/Game/UI/Notebook/CommissionMain/T_CommissionMain_03_HeartlessDeer"));
    UTexture2D* MessengerCard = Texture(TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_01_MissingMessenger"));
    UTexture2D* MessengerMain = Texture(TEXT("/Game/UI/Notebook/CommissionMain/T_CommissionMain_01_MissingMessenger"));
    UTexture2D* MessengerInset = Texture(TEXT("/Game/UI/Notebook/CommissionInsets/T_CommissionInsets_01_MissingMessenger"));
    if (!Card || !Main || !Inset || !DeerCard || !DeerMain || !MessengerCard || !MessengerMain || !MessengerInset) return 1;
    TArray<UObject*> Changed;
    for (const TCHAR* Path : {TEXT("/Game/BluePrints/Widget/WBP_NoticeBoardUI"),
        TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard"),
        TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook")})
    {
        auto* BP = LoadObject<UWidgetBlueprint>(nullptr, Path);
        if (!BP || !BP->WidgetTree) return 1;
        bool bChanged = false;
        BP->WidgetTree->ForEachWidget([&](UWidget* Widget)
        {
            auto* Image = Cast<UImage>(Widget);
            UObject* Old = Image ? Image->GetBrush().GetResourceObject() : nullptr;
            if (!Old || !Old->GetPathName().StartsWith(Legacy)) return;
            UTexture2D* New = Main;
            if (Image->GetName().Contains(TEXT("List")) || FString(Path).Contains(TEXT("QuestListItem"))) New = Card;
            if (Image->GetName().Contains(TEXT("Map"))) New = Inset;
            if (Old->GetName() == TEXT("T_QuestInk_Tonal_Transparent_v01"))
                New = Image->GetName().Contains(TEXT("List")) ? DeerCard : DeerMain;
            UE_LOG(LogTemp, Display, TEXT("LegacyQuestArt %s.%s Brush.ResourceObject: %s -> %s"),
                Path, *Image->GetName(), *Old->GetPathName(), *New->GetPathName());
            if (bApply)
            {
                Image->Modify();
                FSlateBrush Brush = Image->GetBrush();
                Brush.SetResourceObject(New); // Preserve authored dimensions, tint, layout and all other brush properties.
                Image->SetBrush(Brush);
            }
            bChanged = true;
        });
        if (bChanged && bApply)
        {
            FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
            FKismetEditorUtilities::CompileBlueprint(BP);
            if (BP->Status == BS_Error) return 1;
            Changed.Add(BP);
        }
    }
    auto* Definition = LoadObject<UCommissionDefinition>(nullptr,
        TEXT("/Game/BluePrints/DataTable/Text/Quest/DA_TestCommission_01"));
    auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/BluePrints/DataTable/Quest/DT_Quests"));
    if (!Definition || !Table || Table->GetRowStruct() != FQuestContentRow::StaticStruct()) return 1;
    auto Replace = [&](TSoftObjectPtr<UTexture2D>& Field, UTexture2D* New, const FString& Label)
    {
        if (!Field.ToSoftObjectPath().ToString().StartsWith(Legacy)) return false;
        UE_LOG(LogTemp, Display, TEXT("LegacyQuestArt %s: %s -> %s"), *Label,
            *Field.ToSoftObjectPath().ToString(), *New->GetPathName());
        if (bApply) Field = New;
        return true;
    };
    bool bDefinitionChanged = Replace(Definition->Presentation.ListIcon, DeerCard, TEXT("DA_TestCommission_01.Presentation.ListIcon"));
    bDefinitionChanged |= Replace(Definition->Presentation.DetailImage, DeerMain, TEXT("DA_TestCommission_01.Presentation.DetailImage"));
    if (bDefinitionChanged && bApply) Changed.Add(Definition);
    bool bTableChanged = false;
    for (auto& Pair : Table->GetRowMap())
    {
        auto* Row = reinterpret_cast<FQuestContentRow*>(Pair.Value);
        const FString Label = TEXT("DT_Quests.") + Pair.Key.ToString();
        bTableChanged |= Replace(Row->QuestListIcon, MessengerCard, Label+TEXT(".QuestListIcon"));
        bTableChanged |= Replace(Row->QuestDetailImage, MessengerMain, Label+TEXT(".QuestDetailImage"));
        bTableChanged |= Replace(Row->QuestMapImage, MessengerInset, Label+TEXT(".QuestMapImage"));
    }
    if (bTableChanged && bApply) Changed.Add(Table);
    for (UObject* Asset : Changed)
    {
        Asset->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString File = FPackageName::LongPackageNameToFilename(Asset->GetOutermost()->GetName(), TEXT(".uasset"));
        if (!UPackage::SavePackage(Asset->GetOutermost(), Asset, *File, Args)) return 1;
        UE_LOG(LogTemp, Display, TEXT("LegacyQuestArt SAVED %s"), *Asset->GetPathName());
    }
    UE_LOG(LogTemp, Display, TEXT("LegacyQuestArt %s complete: saved=%d"), bApply ? TEXT("migration") : TEXT("audit"), Changed.Num());
    return 0;
}
