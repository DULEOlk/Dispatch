#include "CommissionDeskPanCommandlet.h"
#include "Widget/PreparationSelectionWidgetBase.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Engine/Texture2D.h"
#include "Factories/TextureFactory.h"
#include "EditorReimportHandler.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

namespace
{
constexpr TCHAR DossierPath[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch");
constexpr TCHAR SheetPath[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection");
constexpr TCHAR TexturePath[] = TEXT("/Game/UI/Commission/Background/T_DispatchDesk_Pan");
constexpr TCHAR DarkDecorDeskPath[] = TEXT("/Game/UI/Commission/Background/T_DispatchDesk_DarkDecor");
constexpr TCHAR SelectionBoardPath[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_Board");
constexpr TCHAR SelectionFolioV2Path[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioV2");
constexpr TCHAR SelectionFolioV3Path[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioV3_IntegratedTab");
constexpr TCHAR RingDossierPath[] = TEXT("/Game/UI/Commission/Background/T_DispatchDossier_RingClip");
constexpr TCHAR SelectionFolioHDPath[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD");
FString AssetFile(const FString& Path) { return FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()); }
bool Save(UObject* Asset)
{
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Asset->GetOutermost(), Asset, *AssetFile(Asset->GetOutermost()->GetName()), Args);
}
UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size, int32 Z = 0)
{
    auto* Slot = Canvas->AddChildToCanvas(Widget);
    Slot->SetPosition(Position); Slot->SetSize(Size); Slot->SetZOrder(Z);
    return Slot;
}
template<class T> T* Make(UWidgetBlueprint* BP, const TCHAR* Name)
{
    auto* Widget = BP->WidgetTree->ConstructWidget<T>(T::StaticClass(), Name);
    BP->OnVariableAdded(Widget->GetFName());
    return Widget;
}
bool Compile(UWidgetBlueprint* BP)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error;
}
}

bool UCommissionDeskPanCommandlet::ValidateOriginalLayout(UCanvasPanel* Root)
{
    if (!Root) return false;
    UCanvasPanel* Preparation = nullptr;
    for (auto* Child : Root->GetAllChildren())
        if (Child->GetFName() == TEXT("Canvas_PreparationPlaceholders")) Preparation = Cast<UCanvasPanel>(Child);
    if (!Preparation) return false;
    auto* ParentSlot = Cast<UCanvasPanelSlot>(Preparation->Slot);
    if (!ParentSlot || ParentSlot->GetAnchors().Minimum != FVector2D::ZeroVector
        || ParentSlot->GetAnchors().Maximum != FVector2D(1,1)
        || ParentSlot->GetOffsets() != FMargin(0) || ParentSlot->GetAlignment() != FVector2D::ZeroVector) return false;
    UHorizontalBox* Row = nullptr;
    for (auto* Child : Preparation->GetAllChildren())
        if (Child->GetFName() == TEXT("Box_PreparationSlots")) Row = Cast<UHorizontalBox>(Child);
    if (!Row || Row->GetChildrenCount() != 3) return false;
    auto* RowSlot = Cast<UCanvasPanelSlot>(Row->Slot);
    if (!RowSlot || RowSlot->GetAutoSize() || RowSlot->GetAnchors().Minimum != FVector2D::ZeroVector
        || RowSlot->GetAnchors().Maximum != FVector2D::ZeroVector
        || RowSlot->GetAlignment() != FVector2D::ZeroVector) return false;
    const FVector2D Position = RowSlot->GetPosition(), Size = RowSlot->GetSize();
    if (Position.ContainsNaN() || Size.ContainsNaN() || Size.X <= 0 || Size.Y <= 0
        || Position.X < 850 || Position.Y < 0 || Position.X + Size.X > 1920 || Position.Y + Size.Y > 1080) return false;
    for (auto* Child : Row->GetAllChildren())
        if (!Cast<UPreparationSlotWidgetBase>(Child)) return false;
    return true;
}

int32 UCommissionDeskPanCommandlet::Main(const FString& Params)
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(FString(DossierPath) + TEXT(".WBP_CommissionDispatch")));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Root = Cast<UCanvasPanel>(BP->WidgetTree->RootWidget);
    auto* OldDesk = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_BackgroundDesk")));
    auto* FontSource = Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("Text_SpecialRequirements")));
    FString Manifest;
    BP->WidgetTree->ForEachWidget([&](UWidget* W)
    {
        FString Line = W->GetName() + TEXT(" parent=") + GetNameSafe(W->GetParent());
        if (auto* Slot = Cast<UCanvasPanelSlot>(W->Slot))
            Line += FString::Printf(TEXT(" pos=%s size=%s anchors=%s/%s align=%s z=%d"),
                *Slot->GetPosition().ToString(), *Slot->GetSize().ToString(), *Slot->GetAnchors().Minimum.ToString(),
                *Slot->GetAnchors().Maximum.ToString(), *Slot->GetAlignment().ToString(), Slot->GetZOrder());
        Manifest += Line + TEXT("\n");
        UE_LOG(LogTemp, Display, TEXT("DeskPan probe %s"), *Line);
    });
    if (FParse::Param(*Params, TEXT("ReimportDarkDecorDesk")))
    {
        auto* Texture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Background/T_DispatchDesk_DarkDecor.T_DispatchDesk_DarkDecor"));
        auto* DeskImage = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_PanDesk")));
        if (!Texture || !DeskImage || DeskImage->GetBrush().GetResourceObject() != Texture) return 1;
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/Background/T_DispatchDesk_DarkDecor.png");
        if (!IFileManager::Get().FileExists(*Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("DarkDecorDeskReimport_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("T_DispatchDesk_DarkDecor.uasset")),
            *AssetFile(DarkDecorDeskPath), false) != COPY_OK) return 1;
        FReimportManager::Instance()->UpdateReimportPaths(Texture, {Source});
        if (!FReimportManager::Instance()->Reimport(Texture, false, false, Source, nullptr, INDEX_NONE, false, true)
            || Texture->GetImportedSize() != FIntPoint(2172, 724) || !Save(Texture))
        {
            UE_LOG(LogTemp, Error, TEXT("DarkDecorDesk reimport failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("DarkDecorDesk REIMPORTED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyDarkDecorDesk")))
    {
        auto* DeskImage = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_PanDesk")));
        const UObject* Previous = DeskImage ? DeskImage->GetBrush().GetResourceObject() : nullptr;
        if (!DeskImage || !Previous || Previous->GetPathName() !=
            TEXT("/Game/UI/Commission/Background/T_DispatchDesk_Pan.T_DispatchDesk_Pan")
            || FPackageName::DoesPackageExist(DarkDecorDeskPath))
        {
            UE_LOG(LogTemp, Error, TEXT("DarkDecorDesk: unexpected desk brush or existing destination; refusing write"));
            return 1;
        }
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/Background/T_DispatchDesk_DarkDecor.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("DarkDecorDesk_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Previous->GetPathName() + TEXT("\n") + Manifest,
                *(BackupDir / TEXT("layout-before.txt")))) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
            CreatePackage(DarkDecorDeskPath), TEXT("T_DispatchDesk_DarkDecor"), RF_Public | RF_Standalone,
            nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Texture) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();
        DeskImage->SetBrushFromTexture(Texture);
        if (!Compile(BP) || !Save(Texture) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("DarkDecorDesk: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("DarkDecorDesk SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyDossierFolioVisualPair")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* DossierArt = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_BackgroundDossier")));
        auto* FolioArt = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        const UObject* PreviousDossier = DossierArt ? DossierArt->GetBrush().GetResourceObject() : nullptr;
        const UObject* PreviousFolio = FolioArt ? FolioArt->GetBrush().GetResourceObject() : nullptr;
        if (!Sheet || !DossierArt || !FolioArt || !PreviousDossier || !PreviousFolio
            || !PreviousDossier->GetPathName().Contains(TEXT("委托UI_去黑边透明版_v5_补全右上角"))
            || !PreviousFolio->GetPathName().Contains(TEXT("T_PreparationSelection_FolioV3_IntegratedTab"))
            || FPackageName::DoesPackageExist(RingDossierPath)
            || FPackageName::DoesPackageExist(SelectionFolioHDPath))
        {
            UE_LOG(LogTemp, Error, TEXT("DossierFolioVisualPair: unexpected widget/brush state; refusing write"));
            return 1;
        }
        const FString DossierSource = FPaths::ProjectContentDir() / TEXT("UI/Commission/Background/T_DispatchDossier_RingClip.png");
        const FString FolioSource = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD.png");
        TArray<uint8> DossierBytes, FolioBytes;
        if (!FFileHelper::LoadFileToArray(DossierBytes, *DossierSource)
            || !FFileHelper::LoadFileToArray(FolioBytes, *FolioSource)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("DossierFolioVisualPair_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        const FString Before = FString::Printf(TEXT("Dossier=%s\nFolio=%s\n"),
            *PreviousDossier->GetPathName(), *PreviousFolio->GetPathName()) + Manifest;
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Before, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        auto ImportTexture = [](const TCHAR* PackagePath, const TCHAR* Name, TArray<uint8>& Bytes) -> UTexture2D*
        {
            auto* Factory = NewObject<UTextureFactory>();
            Factory->AddToRoot();
            const uint8* Begin = Bytes.GetData();
            auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
                CreatePackage(PackagePath), Name, RF_Public | RF_Standalone, nullptr,
                TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
            Factory->RemoveFromRoot();
            if (Texture)
            {
                Texture->LODGroup = TEXTUREGROUP_UI;
                Texture->CompressionSettings = TC_EditorIcon;
                Texture->MipGenSettings = TMGS_NoMipmaps;
                Texture->SRGB = true;
                Texture->PostEditChange();
            }
            return Texture;
        };
        auto* DossierTexture = ImportTexture(RingDossierPath, TEXT("T_DispatchDossier_RingClip"), DossierBytes);
        auto* FolioTexture = ImportTexture(SelectionFolioHDPath, TEXT("T_PreparationSelection_FolioHD"), FolioBytes);
        if (!DossierTexture || !FolioTexture) return 1;
        DossierArt->SetBrushFromTexture(DossierTexture);
        FolioArt->SetBrushFromTexture(FolioTexture);
        if (!Compile(Sheet) || !Compile(BP) || !Save(DossierTexture) || !Save(FolioTexture)
            || !Save(BP) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("DossierFolioVisualPair: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("DossierFolioVisualPair SAVED: ring dossier and user HD folio; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("PolishSelectionFolioV3Title")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = Sheet ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* Title = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
        auto* SlotText = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectedPreparationSlot"))) : nullptr;
        auto* TitleSlot = Title ? Cast<UCanvasPanelSlot>(Title->Slot) : nullptr;
        auto* SlotTextSlot = SlotText ? Cast<UCanvasPanelSlot>(SlotText->Slot) : nullptr;
        if (!Board || !TitleSlot || !SlotTextSlot || !Board->GetBrush().GetResourceObject()
            || !Board->GetBrush().GetResourceObject()->GetPathName().Contains(TEXT("T_PreparationSelection_FolioV3_IntegratedTab"))
            || !FMath::IsNearlyEqual(TitleSlot->GetPosition().Y, 75.f)
            || !FMath::IsNearlyEqual(SlotTextSlot->GetPosition().Y, 128.f)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("SelectionFolioV3Title_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK) return 1;
        TitleSlot->SetPosition(FVector2D(105, 90));
        SlotTextSlot->SetPosition(FVector2D(105, 155));
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("SelectionFolioV3 title spacing SAVED. Backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplySelectionFolioV3")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto Find = [&](const TCHAR* Name) -> UWidget* { return Sheet ? Sheet->WidgetTree->FindWidget(Name) : nullptr; };
        auto* Board = Cast<UImage>(Find(TEXT("Image_SelectionBoard")));
        auto* TabBackground = Cast<UBorder>(Find(TEXT("Border_SelectionTab")));
        auto* Tab = Cast<UTextBlock>(Find(TEXT("Text_SelectionTab")));
        auto* Title = Cast<UTextBlock>(Find(TEXT("Text_Title")));
        auto* SlotText = Cast<UTextBlock>(Find(TEXT("Text_SelectedPreparationSlot")));
        auto* ListHeading = Cast<UTextBlock>(Find(TEXT("Text_ListHeading")));
        auto* ListBackground = Cast<UBorder>(Find(TEXT("Border_List")));
        auto* List = Cast<UScrollBox>(Find(TEXT("Scroll_Preparations")));
        auto* Empty = Cast<UTextBlock>(Find(TEXT("Text_EmptyState")));
        auto* DetailBackground = Cast<UBorder>(Find(TEXT("Border_DetailPanel")));
        auto* DetailHeading = Cast<UTextBlock>(Find(TEXT("Text_DetailHeading")));
        auto* DetailEmpty = Cast<UTextBlock>(Find(TEXT("Text_DetailEmpty")));
        auto* ReturnSurface = Cast<UBorder>(Find(TEXT("Border_ReturnSurface")));
        auto* Return = Cast<UButton>(Find(TEXT("Button_ReturnToDossier")));
        auto* ConfirmSurface = Cast<UBorder>(Find(TEXT("Border_ConfirmSurface")));
        auto* Confirm = Cast<UButton>(Find(TEXT("Button_ConfirmPreparation")));
        if (!Canvas || !Board || !TabBackground || !Tab || !Title || !SlotText || !ListHeading
            || !ListBackground || !List || !Empty || !DetailBackground || !DetailHeading || !DetailEmpty
            || !ReturnSurface || !Return || !ConfirmSurface || !Confirm || List->GetChildrenCount() != 0
            || Confirm->GetIsEnabled() || FPackageName::DoesPackageExist(SelectionFolioV3Path)
            || !Board->GetBrush().GetResourceObject()
            || !Board->GetBrush().GetResourceObject()->GetPathName().Contains(TEXT("T_PreparationSelection_FolioV2")))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionFolioV3: unexpected authored sheet; refusing write"));
            return 1;
        }
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSelection/T_PreparationSelection_FolioV3_IntegratedTab.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("SelectionFolioV3_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(SelectionFolioV3Path),
            TEXT("T_PreparationSelection_FolioV3_IntegratedTab"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Texture) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();
        Board->SetBrushFromTexture(Texture);
        const FName TabBackgroundName = TabBackground->GetFName();
        if (!Sheet->WidgetTree->RemoveWidget(TabBackground)) return 1;
        TabBackground->Rename(nullptr, GetTransientPackage());
        Sheet->OnVariableRemoved(TabBackgroundName);
        auto Move = [](UWidget* W, FVector2D Position, FVector2D Size)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(W->Slot);
            Slot->SetPosition(Position); Slot->SetSize(Size);
        };
        Move(Board, FVector2D(0, 0), FVector2D(680, 850));
        Move(Tab, FVector2D(10, 153), FVector2D(42, 132));
        Move(Title, FVector2D(105, 75), FVector2D(465, 58));
        Move(SlotText, FVector2D(105, 128), FVector2D(465, 42));
        Move(ListHeading, FVector2D(105, 194), FVector2D(300, 38));
        Move(ListBackground, FVector2D(96, 235), FVector2D(480, 300));
        Move(List, FVector2D(100, 239), FVector2D(472, 292));
        Move(Empty, FVector2D(110, 350), FVector2D(450, 58));
        Move(DetailBackground, FVector2D(96, 540), FVector2D(480, 170));
        Move(DetailHeading, FVector2D(108, 550), FVector2D(250, 36));
        Move(DetailEmpty, FVector2D(110, 611), FVector2D(450, 48));
        Move(ReturnSurface, FVector2D(105, 746), FVector2D(220, 56));
        Move(Return, FVector2D(105, 746), FVector2D(220, 56));
        Move(ConfirmSurface, FVector2D(348, 746), FVector2D(220, 56));
        Move(Confirm, FVector2D(348, 746), FVector2D(220, 56));
        if (!Compile(Sheet) || !Save(Texture) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionFolioV3: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionFolioV3 SAVED: integrated tab, right binding, narrow empty folio. Backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("PolishSelectionFolioV2")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* Board = Sheet ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* Title = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
        auto* SlotText = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectedPreparationSlot"))) : nullptr;
        auto* ListHeading = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_ListHeading"))) : nullptr;
        auto* ListBackground = Sheet ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_List"))) : nullptr;
        auto* List = Sheet ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        auto* Empty = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_EmptyState"))) : nullptr;
        auto* Return = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        auto* ReturnLabel = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Return"))) : nullptr;
        auto* Confirm = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ConfirmPreparation"))) : nullptr;
        if (!Canvas || !Board || !Title || !SlotText || !ListHeading || !ListBackground || !List || !Empty
            || !Return || !ReturnLabel || !Confirm || Sheet->WidgetTree->FindWidget(TEXT("Border_ReturnSurface"))
            || !Board->GetBrush().GetResourceObject()
            || !Board->GetBrush().GetResourceObject()->GetPathName().Contains(TEXT("T_PreparationSelection_FolioV2")))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionFolioV2 polish: unexpected sheet; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("SelectionFolioV2Polish_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK)
            return 1;
        auto Move = [](UWidget* W, FVector2D Position, FVector2D Size)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(W->Slot);
            Slot->SetPosition(Position); Slot->SetSize(Size);
        };
        Move(Title, FVector2D(90, 92), FVector2D(680, 58));
        Move(SlotText, FVector2D(90, 148), FVector2D(680, 42));
        Move(ListHeading, FVector2D(95, 199), FVector2D(320, 38));
        Move(ListBackground, FVector2D(82, 235), FVector2D(696, 300));
        Move(List, FVector2D(86, 239), FVector2D(688, 292));
        Move(Empty, FVector2D(110, 350), FVector2D(620, 58));
        auto* ReturnSurface = Make<UBorder>(Sheet, TEXT("Border_ReturnSurface"));
        ReturnSurface->SetBrushColor(FLinearColor(.105f, .058f, .027f, 1.f));
        ReturnSurface->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, ReturnSurface, FVector2D(115, 743), FVector2D(275, 60), 2);
        auto* ConfirmSurface = Make<UBorder>(Sheet, TEXT("Border_ConfirmSurface"));
        ConfirmSurface->SetBrushColor(FLinearColor(.16f, .10f, .05f, .82f));
        ConfirmSurface->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, ConfirmSurface, FVector2D(450, 743), FVector2D(275, 60), 2);
        auto NoSurface = [](const FLinearColor& Color)
        {
            FSlateBrush Brush;
            Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
            Brush.TintColor = FSlateColor(Color);
            return Brush;
        };
        FButtonStyle ReturnStyle = Return->GetStyle();
        ReturnStyle.SetNormal(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        ReturnStyle.SetHovered(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        ReturnStyle.SetPressed(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        Return->SetStyle(ReturnStyle);
        ReturnLabel->SetColorAndOpacity(FSlateColor(FLinearColor(.91f, .72f, .46f, 1.f)));
        FButtonStyle ConfirmStyle = Confirm->GetStyle();
        ConfirmStyle.SetNormal(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        ConfirmStyle.SetHovered(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        ConfirmStyle.SetPressed(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        ConfirmStyle.SetDisabled(NoSurface(FLinearColor(.1f, .06f, .03f, 1.f)));
        Confirm->SetStyle(ConfirmStyle);
        if (!Compile(Sheet) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionFolioV2 polish: save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionFolioV2 POLISHED: header and action surfaces. Backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplySelectionFolioV2")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* Board = Sheet ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* OldTab = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_PaperTab"))) : nullptr;
        auto* Title = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
        auto* SlotText = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectedPreparationSlot"))) : nullptr;
        auto* ListBackground = Sheet ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_List"))) : nullptr;
        auto* List = Sheet ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        auto* Empty = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_EmptyState"))) : nullptr;
        auto* Return = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        auto* ReturnLabel = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Return"))) : nullptr;
        if (!Canvas || !Board || !OldTab || !Title || !SlotText || !ListBackground || !List || !Empty || !Return || !ReturnLabel
            || Sheet->WidgetTree->FindWidget(TEXT("Text_SelectionTab")) || FPackageName::DoesPackageExist(SelectionFolioV2Path)
            || !Cast<UCanvasPanelSlot>(Board->Slot) || !Cast<UCanvasPanelSlot>(List->Slot)
            || !Cast<UCanvasPanelSlot>(ListBackground->Slot) || !Cast<UCanvasPanelSlot>(Return->Slot)
            || !Cast<UButtonSlot>(ReturnLabel->Slot) || List->GetChildrenCount() != 0
            || !Board->GetBrush().GetResourceObject()
            || !Board->GetBrush().GetResourceObject()->GetPathName().Contains(TEXT("T_PreparationSelection_Board")))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionFolioV2: unexpected authored sheet; refusing write"));
            return 1;
        }
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSelection/T_PreparationSelection_FolioV2.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("SelectionFolioV2_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;

        auto* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(SelectionFolioV2Path),
            TEXT("T_PreparationSelection_FolioV2"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Texture) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();
        Board->SetBrushFromTexture(Texture);

        const FName OldTabName = OldTab->GetFName();
        if (!Sheet->WidgetTree->RemoveWidget(OldTab)) return 1;
        OldTab->Rename(nullptr, GetTransientPackage());
        Sheet->OnVariableRemoved(OldTabName);
        auto Move = [](UWidget* W, FVector2D Position, FVector2D Size)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(W->Slot);
            Slot->SetPosition(Position); Slot->SetSize(Size);
        };
        const FSlateColor Ink(FLinearColor(.018f, .009f, .004f, 1.f));
        auto MakeText = [&](const TCHAR* Name, const TCHAR* Value, int32 FontSize, FVector2D Position, FVector2D Size, int32 Z)
        {
            auto* Label = Make<UTextBlock>(Sheet, Name);
            Label->SetText(FText::FromString(Value));
            auto Font = Title->GetFont(); Font.Size = FontSize; Label->SetFont(Font);
            Label->SetColorAndOpacity(Ink);
            Label->SetVisibility(ESlateVisibility::HitTestInvisible);
            Place(Canvas, Label, Position, Size, Z);
            return Label;
        };

        auto* TabBackground = Make<UBorder>(Sheet, TEXT("Border_SelectionTab"));
        TabBackground->SetBrushColor(FLinearColor(.55f, .36f, .16f, .98f));
        TabBackground->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, TabBackground, FVector2D(0, 105), FVector2D(62, 150), 3);
        auto* Tab = MakeText(TEXT("Text_SelectionTab"), TEXT("交\n付\n清\n单"), 20,
            FVector2D(12, 113), FVector2D(38, 140), 4);
        Tab->SetJustification(ETextJustify::Center);

        Move(Title, FVector2D(90, 55), FVector2D(680, 62));
        Move(SlotText, FVector2D(90, 113), FVector2D(680, 44));
        MakeText(TEXT("Text_ListHeading"), TEXT("◆ 可交付物"), 24,
            FVector2D(95, 171), FVector2D(320, 40), 3);
        Move(ListBackground, FVector2D(82, 215), FVector2D(696, 300));
        ListBackground->SetBrushColor(FLinearColor(.10f, .055f, .02f, .13f));
        Move(List, FVector2D(86, 219), FVector2D(688, 292));
        Move(Empty, FVector2D(110, 330), FVector2D(620, 58));

        auto* DetailBackground = Make<UBorder>(Sheet, TEXT("Border_DetailPanel"));
        DetailBackground->SetBrushColor(FLinearColor(.30f, .18f, .065f, .24f));
        DetailBackground->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, DetailBackground, FVector2D(82, 536), FVector2D(696, 172), 1);
        MakeText(TEXT("Text_DetailHeading"), TEXT("物品详情"), 23,
            FVector2D(104, 546), FVector2D(260, 36), 3);
        auto* DetailEmpty = MakeText(TEXT("Text_DetailEmpty"), TEXT("选择交付物后在此查看详情"), 20,
            FVector2D(112, 608), FVector2D(630, 48), 3);
        DetailEmpty->SetJustification(ETextJustify::Center);

        Move(Return, FVector2D(115, 743), FVector2D(275, 60));
        ReturnLabel->SetText(FText::FromString(TEXT("← 返回卷宗")));
        auto* Confirm = Make<UButton>(Sheet, TEXT("Button_ConfirmPreparation"));
        FButtonStyle ConfirmStyle = Return->GetStyle();
        FSlateBrush Disabled = ConfirmStyle.Normal;
        Disabled.TintColor = FSlateColor(FLinearColor(.11f, .06f, .03f, .55f));
        ConfirmStyle.SetDisabled(Disabled);
        Confirm->SetStyle(ConfirmStyle);
        Place(Canvas, Confirm, FVector2D(450, 743), FVector2D(275, 60), 3);
        auto* ConfirmText = Make<UTextBlock>(Sheet, TEXT("Text_ConfirmPreparation"));
        ConfirmText->SetText(FText::FromString(TEXT("放入当前槽位")));
        auto ConfirmFont = ReturnLabel->GetFont(); ConfirmFont.Size = 22; ConfirmText->SetFont(ConfirmFont);
        ConfirmText->SetColorAndOpacity(FSlateColor(FLinearColor(.62f, .49f, .32f, 1.f)));
        Confirm->AddChild(ConfirmText);
        auto* ConfirmSlot = CastChecked<UButtonSlot>(ConfirmText->Slot);
        ConfirmSlot->SetHorizontalAlignment(HAlign_Center);
        ConfirmSlot->SetVerticalAlignment(VAlign_Center);
        Confirm->SetIsEnabled(false);

        if (!Compile(Sheet) || !Save(Texture) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionFolioV2: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionFolioV2 SAVED: texture and empty-state sheet. Backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("PolishSelectionBoard")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Title = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
        auto* SlotText = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectedPreparationSlot"))) : nullptr;
        auto* Empty = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_EmptyState"))) : nullptr;
        auto* Tab = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_PaperTab"))) : nullptr;
        auto* Return = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        auto* ReturnLabel = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Return"))) : nullptr;
        auto* EscLabel = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Esc"))) : nullptr;
        if (!Sheet || !Title || !SlotText || !Empty || !Tab || !Return || !ReturnLabel || !EscLabel
            || !Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))
            || !Cast<UCanvasPanelSlot>(Return->Slot) || !Cast<UButtonSlot>(ReturnLabel->Slot))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionBoard polish: unexpected authored hierarchy; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationBoardPolish_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK) return 1;
        const FSlateColor Ink(FLinearColor(.018f, .009f, .004f, 1.f));
        for (auto* Label : {Title, SlotText, Empty, Tab}) Label->SetColorAndOpacity(Ink);
        ReturnLabel->SetColorAndOpacity(FSlateColor(FLinearColor(.72f, .52f, .28f, 1.f)));
        auto* LabelSlot = CastChecked<UButtonSlot>(ReturnLabel->Slot);
        LabelSlot->SetHorizontalAlignment(HAlign_Center);
        LabelSlot->SetVerticalAlignment(VAlign_Center);
        FButtonStyle Style = Return->GetStyle();
        auto Brush = [](const FLinearColor& Color)
        {
            FSlateBrush Result;
            Result.DrawAs = ESlateBrushDrawType::Box;
            Result.TintColor = FSlateColor(Color);
            Result.Margin = FMargin(.08f);
            return Result;
        };
        Style.SetNormal(Brush(FLinearColor(.12f, .07f, .035f, 1.f)));
        Style.SetHovered(Brush(FLinearColor(.18f, .1f, .045f, 1.f)));
        Style.SetPressed(Brush(FLinearColor(.07f, .035f, .016f, 1.f)));
        Return->SetStyle(Style);
        auto* ReturnSlot = CastChecked<UCanvasPanelSlot>(Return->Slot);
        ReturnSlot->SetPosition(FVector2D(300, 738));
        ReturnSlot->SetSize(FVector2D(240, 55));
        const FName EscName = EscLabel->GetFName();
        if (!Sheet->WidgetTree->RemoveWidget(EscLabel)) return 1;
        EscLabel->Rename(nullptr, GetTransientPackage());
        Sheet->OnVariableRemoved(EscName);
        if (!Compile(Sheet) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionBoard polish: save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionBoard POLISHED: readable ink and dark return button. Backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("RefreshSelectionBoard")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* OldPaper = Sheet ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_Paper"))) : nullptr;
        auto* ListBackground = Sheet ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_List"))) : nullptr;
        auto* List = Sheet ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        auto* Empty = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_EmptyState"))) : nullptr;
        auto* Detail = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailPlaceholder"))) : nullptr;
        auto* Title = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
        auto* SlotText = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectedPreparationSlot"))) : nullptr;
        auto* Return = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        if (!Canvas || !OldPaper || !ListBackground || !List || !Empty || !Detail || !Title || !SlotText || !Return
            || Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard")) || FPackageName::DoesPackageExist(SelectionBoardPath)
            || !Cast<UCanvasPanelSlot>(List->Slot) || !Cast<UCanvasPanelSlot>(ListBackground->Slot)
            || !Cast<UCanvasPanelSlot>(Empty->Slot) || !Cast<UCanvasPanelSlot>(Title->Slot)
            || !Cast<UCanvasPanelSlot>(SlotText->Slot) || !Cast<UCanvasPanelSlot>(Return->Slot))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionBoard: unexpected authored hierarchy or existing destination; refusing write"));
            return 1;
        }
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSelection/T_PreparationSelection_Board.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationBoard_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        const FString SheetFile = AssetFile(SheetPath);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *SheetFile, false) != COPY_OK) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(SelectionBoardPath),
            TEXT("T_PreparationSelection_Board"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Texture) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();

        const FName PaperName = OldPaper->GetFName();
        const FName DetailName = Detail->GetFName();
        if (!Sheet->WidgetTree->RemoveWidget(OldPaper) || !Sheet->WidgetTree->RemoveWidget(Detail)) return 1;
        OldPaper->Rename(nullptr, GetTransientPackage());
        Detail->Rename(nullptr, GetTransientPackage());
        Sheet->OnVariableRemoved(PaperName);
        Sheet->OnVariableRemoved(DetailName);
        auto* Board = Make<UImage>(Sheet, TEXT("Image_SelectionBoard"));
        Board->SetBrushFromTexture(Texture);
        Board->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, Board, FVector2D::ZeroVector, FVector2D(840, 850), 0);
        auto SetLayout = [](UWidget* W, FVector2D Position, FVector2D Size)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(W->Slot);
            Slot->SetPosition(Position);
            Slot->SetSize(Size);
        };
        SetLayout(Title, FVector2D(70, 112), FVector2D(700, 58));
        SetLayout(SlotText, FVector2D(70, 172), FVector2D(700, 42));
        SetLayout(ListBackground, FVector2D(70, 220), FVector2D(700, 510));
        ListBackground->SetBrushColor(FLinearColor(.1f, .065f, .03f, .045f));
        SetLayout(List, FVector2D(72, 225), FVector2D(696, 500));
        SetLayout(Empty, FVector2D(100, 430), FVector2D(640, 56));
        SetLayout(Return, FVector2D(300, 754), FVector2D(240, 62));
        if (!Compile(Sheet) || !Save(Texture) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("SelectionBoard: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionBoard SAVED: texture + resident sheet. Backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("DesignerCleanup")))
    {
        auto* ViewSize = Cast<USizeBox>(BP->WidgetTree->FindWidget(TEXT("Size_DeskViewport")));
        if (!OldDesk || !ViewSize || !BP->WidgetTree->FindWidget(TEXT("Image_PanDesk"))
            || !BP->WidgetTree->FindWidget(TEXT("Canvas_DeskContent"))) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("DeskDesigner_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        const FString Filename = AssetFile(DossierPath);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *Filename, false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        const FName OldName = OldDesk->GetFName();
        if (!BP->WidgetTree->RemoveWidget(OldDesk)) return 1;
        OldDesk->Rename(nullptr, GetTransientPackage());
        BP->OnVariableRemoved(OldName);
        ViewSize->SetWidthOverride(3240.f);
        ViewSize->SetClipping(EWidgetClipping::Inherit);
        if (!Compile(BP) || !Save(BP)) return 1;
        UE_LOG(LogTemp, Display, TEXT("DeskDesigner SAVED; old widget removed, texture kept; backup=%s"), *BackupDir);
        return 0;
    }
    if (!FParse::Param(*Params, TEXT("Apply"))) return 0;
    if (!Root || Root->GetFName() != TEXT("Canvas_Root") || !OldDesk || !FontSource || !ValidateOriginalLayout(Root)
        || BP->WidgetTree->FindWidget(TEXT("Canvas_DeskContent"))
        || FPackageName::DoesPackageExist(SheetPath) || FPackageName::DoesPackageExist(TexturePath))
    {
        UE_LOG(LogTemp, Error, TEXT("DeskPan: unexpected hierarchy or existing destination; refusing overwrite/reapply"));
        return 1;
    }
    const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/Background/T_DispatchDesk_Pan.png");
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
    const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("CommissionDeskPan_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*BackupDir, true);
    const FString Filename = AssetFile(DossierPath);
    TArray<uint8> OriginalBytes;
    if (!FFileHelper::LoadFileToArray(OriginalBytes, *Filename)) return 1;
    FSHAHash OriginalHash;
    FSHA1::HashBuffer(OriginalBytes.GetData(), OriginalBytes.Num(), OriginalHash.Hash);
    Manifest = TEXT("SHA1=") + OriginalHash.ToString() + TEXT("\n") + Manifest;
    if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *Filename, false) != COPY_OK
        || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;

    auto* Factory = NewObject<UTextureFactory>();
    Factory->AddToRoot();
    const uint8* Begin = Bytes.GetData();
    auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(TexturePath),
        TEXT("T_DispatchDesk_Pan"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!Texture) return 1;
    Texture->LODGroup = TEXTUREGROUP_UI;
    Texture->CompressionSettings = TC_EditorIcon;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->SRGB = true;
    Texture->PostEditChange();

    auto* Sheet = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(UPreparationSelectionWidgetBase::StaticClass(),
        CreatePackage(SheetPath), TEXT("WBP_PreparationSelection"), BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!Sheet) return 1;
    auto* PaperCanvas = Make<UCanvasPanel>(Sheet, TEXT("Canvas_Paper"));
    Sheet->WidgetTree->RootWidget = PaperCanvas;
    auto* Paper = Make<UBorder>(Sheet, TEXT("Border_Paper"));
    Paper->SetBrushColor(FLinearColor(.66f, .55f, .36f, 1.f));
    Paper->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(PaperCanvas, Paper, FVector2D::ZeroVector, FVector2D(840, 850));
    const FSlateFontInfo BaseFont = FontSource->GetFont();
    auto Text = [&](const TCHAR* Name, const TCHAR* Value, int32 Size, FVector2D Pos, FVector2D Area)
    {
        auto* T = Make<UTextBlock>(Sheet, Name);
        T->SetText(FText::FromString(Value));
        auto Font = BaseFont; Font.Size = Size; T->SetFont(Font);
        T->SetColorAndOpacity(FSlateColor(FLinearColor(.12f, .075f, .035f, 1.f)));
        T->SetVisibility(ESlateVisibility::HitTestInvisible);
        T->SetJustification(ETextJustify::Center);
        Place(PaperCanvas, T, Pos, Area, 2);
        return T;
    };
    Text(TEXT("Text_PaperTab"), TEXT("交\n付\n清\n单"), 22, FVector2D(10, 65), FVector2D(42, 180));
    Text(TEXT("Text_Title"), TEXT("选择交付物"), 34, FVector2D(80, 42), FVector2D(696, 65));
    Text(TEXT("Text_SelectedPreparationSlot"), TEXT("正在为第 1 格选择交付物"), 24, FVector2D(80, 112), FVector2D(696, 48));
    auto* ListBackground = Make<UBorder>(Sheet, TEXT("Border_List"));
    ListBackground->SetBrushColor(FLinearColor(.1f, .07f, .035f, .12f));
    ListBackground->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(PaperCanvas, ListBackground, FVector2D(80, 200), FVector2D(696, 350), 1);
    auto* List = Make<UScrollBox>(Sheet, TEXT("Scroll_Preparations"));
    Place(PaperCanvas, List, FVector2D(80, 200), FVector2D(696, 350), 2);
    Text(TEXT("Text_EmptyState"), TEXT("暂无交付物数据"), 26, FVector2D(90, 350), FVector2D(676, 60));
    Text(TEXT("Text_DetailPlaceholder"), TEXT("物品详情预留区"), 22, FVector2D(80, 590), FVector2D(696, 60));
    auto* Return = Make<UButton>(Sheet, TEXT("Button_ReturnToDossier"));
    Place(PaperCanvas, Return, FVector2D(80, 735), FVector2D(240, 65), 3);
    auto* ReturnLabel = Make<UTextBlock>(Sheet, TEXT("Text_Return"));
    auto ReturnFont = BaseFont; ReturnFont.Size = 24;
    ReturnLabel->SetFont(ReturnFont); ReturnLabel->SetText(FText::FromString(TEXT("返回卷宗")));
    ReturnLabel->SetColorAndOpacity(FSlateColor(FLinearColor(.12f, .075f, .035f, 1.f)));
    Return->AddChild(ReturnLabel);
    Text(TEXT("Text_Esc"), TEXT("Esc 返回"), 22, FVector2D(430, 745), FVector2D(330, 50));
    if (!Compile(Sheet)) return 1;

    // Wrap the original root without moving or rewriting any of its existing children.
    auto* Backdrop = Make<UBorder>(BP, TEXT("Border_DeskBackdrop"));
    Backdrop->SetBrushColor(FLinearColor(.025f, .015f, .009f, 1.f));
    Backdrop->SetPadding(FMargin(0.f));
    auto* Scale = Make<UScaleBox>(BP, TEXT("Scale_DeskViewport"));
    Scale->SetStretch(EStretch::ScaleToFit);
    Backdrop->AddChild(Scale);
    auto* Size = Make<USizeBox>(BP, TEXT("Size_DeskViewport"));
    Size->SetWidthOverride(1920.f); Size->SetHeightOverride(1080.f);
    Size->SetClipping(EWidgetClipping::ClipToBoundsAlways);
    Scale->AddChild(Size);
    CastChecked<UScaleBoxSlot>(Size->Slot)->SetHorizontalAlignment(HAlign_Center);
    CastChecked<UScaleBoxSlot>(Size->Slot)->SetVerticalAlignment(VAlign_Center);
    auto* Viewport = Make<UCanvasPanel>(BP, TEXT("Canvas_DeskViewport"));
    Size->AddChild(Viewport);
    auto* Content = Make<UCanvasPanel>(BP, TEXT("Canvas_DeskContent"));
    Place(Viewport, Content, FVector2D::ZeroVector, FVector2D(2770, 1080));
    auto* DeskImage = Make<UImage>(BP, TEXT("Image_PanDesk"));
    DeskImage->SetBrushFromTexture(Texture); DeskImage->SetVisibility(ESlateVisibility::HitTestInvisible);
    // 3:1 source retains its aspect ratio; vertical excess is cropped by the fixed viewport.
    Place(Content, DeskImage, FVector2D(0, 0), FVector2D(3240, 1080), 0);
    OldDesk->SetVisibility(ESlateVisibility::Collapsed);
    Place(Content, Root, FVector2D::ZeroVector, FVector2D(1920, 1080), 1);
    auto* Instance = BP->WidgetTree->ConstructWidget<UUserWidget>(Sheet->GeneratedClass.Get(), TEXT("PreparationSelection"));
    BP->OnVariableAdded(Instance->GetFName());
    Place(Content, Instance, FVector2D(1850, 115), FVector2D(840, 850), 2);
    BP->WidgetTree->RootWidget = Backdrop;
    if (!Compile(BP)) return 1;
    if (!Save(Texture) || !Save(Sheet) || !Save(BP))
    {
        UE_LOG(LogTemp, Error, TEXT("DeskPan partial save; inspect destinations, backup=%s"), *BackupDir);
        return 1;
    }
    UE_LOG(LogTemp, Display, TEXT("DeskPan SAVED: texture, sheet, dossier. Backup=%s"), *BackupDir);
    return 0;
}
