#include "CommissionDeskPanCommandlet.h"
#include "Widget/PreparationEntryRowWidgetBase.h"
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
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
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
constexpr TCHAR CommissionSelectionPath[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection");
constexpr TCHAR CommissionNavigationArtPath[] = TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_NavArrows_v1");
constexpr TCHAR CommissionWoodButtonsPath[] = TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_WoodButtons_v1");
constexpr TCHAR SheetPath[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection");
constexpr TCHAR TexturePath[] = TEXT("/Game/UI/Commission/Background/T_DispatchDesk_Pan");
constexpr TCHAR DarkDecorDeskPath[] = TEXT("/Game/UI/Commission/Background/T_DispatchDesk_DarkDecor");
constexpr TCHAR SelectionBoardPath[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_Board");
constexpr TCHAR SelectionFolioV2Path[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioV2");
constexpr TCHAR SelectionFolioV3Path[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioV3_IntegratedTab");
constexpr TCHAR RingDossierPath[] = TEXT("/Game/UI/Commission/Background/T_DispatchDossier_RingClip");
constexpr TCHAR SelectionFolioHDPath[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD");
constexpr TCHAR ButtonSocketFolioPath[] = TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots");
constexpr TCHAR PreparationEntryRowPath[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow");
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
void AlignOverlay(UWidget* Widget, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical)
{
    auto* Slot = CastChecked<UOverlaySlot>(Widget->Slot);
    Slot->SetHorizontalAlignment(Horizontal);
    Slot->SetVerticalAlignment(Vertical);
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
    if (FParse::Param(*Params, TEXT("RepairCommissionSelectionWoodButtonCrops")))
    {
        auto* Selection = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection"));
        auto* Left = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ReturnFromSelection"))) : nullptr;
        auto* Right = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ViewDossier"))) : nullptr;
        auto* Atlas = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_WoodButtons_v1.T_CommissionSelection_WoodButtons_v1"));
        if (!Left || !Right || !Atlas || Atlas->GetImportedSize() != FIntPoint(2172, 724))
        {
            UE_LOG(LogTemp, Error, TEXT("Wood button crop repair: current master or buttons missing"));
            return 1;
        }
        for (UButton* Button : {Left, Right})
        {
            if (Button->GetStyle().Normal.GetResourceObject() != Atlas)
            {
                UE_LOG(LogTemp, Error, TEXT("Wood button crop repair: %s no longer uses the user master"), *Button->GetName());
                return 1;
            }
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("CommissionSelectionCropRepair_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionSelection.uasset")),
            *AssetFile(CommissionSelectionPath), false) != COPY_OK) return 1;
        auto Repair = [](UButton* Button, FVector2f Min, FVector2f Max)
        {
            FButtonStyle Style = Button->GetStyle();
            const FBox2f UV(Min / FVector2f(2172.f, 724.f), Max / FVector2f(2172.f, 724.f));
            for (FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled})
                Brush->SetUVRegion(UV);
            Button->SetStyle(Style);
        };
        Repair(Left, FVector2f(58.f, 30.f), FVector2f(780.f, 236.f));
        Repair(Right, FVector2f(820.f, 30.f), FVector2f(1880.f, 236.f));
        if (!Compile(Selection) || !Save(Selection))
        {
            UE_LOG(LogTemp, Error, TEXT("Wood button crop repair failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("WoodButtonCropRepair SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyCommissionSelectionWoodButtons")))
    {
        auto* Selection = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection"));
        auto* Canvas = Selection && Selection->WidgetTree
            ? Cast<UCanvasPanel>(Selection->WidgetTree->RootWidget) : nullptr;
        auto* Left = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ReturnFromSelection"))) : nullptr;
        auto* Right = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ViewDossier"))) : nullptr;
        auto* LeftArrow = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ReturnArrow"))) : nullptr;
        auto* RightArrow = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ViewArrow"))) : nullptr;
        auto* LeftRule = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_3"))) : nullptr;
        auto* RightRule = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_5"))) : nullptr;
        auto* LeftLabel = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("Text_ReturnFromSelection"))) : nullptr;
        auto* RightLabel = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("Text_ViewDossier"))) : nullptr;
        if (!Canvas || !Left || !Right || !LeftArrow || !RightArrow || !LeftRule || !RightRule
            || !LeftLabel || !RightLabel || LeftLabel->GetParent() != Left
            || RightLabel->GetParent() != Right
            || !Cast<UCanvasPanelSlot>(Left->Slot) || !Cast<UCanvasPanelSlot>(Right->Slot))
        {
            UE_LOG(LogTemp, Error, TEXT("Commission wood buttons: selection hierarchy changed; refusing write"));
            return 1;
        }
        const FString Source = FPaths::ProjectSavedDir() /
            TEXT("CodexSourceArt/CommissionSelection/User_WoodButtons_StateSheet_20261010.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source) || Bytes.IsEmpty()) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("CommissionSelectionWoodButtons_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionSelection.uasset")),
            *AssetFile(CommissionSelectionPath), false) != COPY_OK) return 1;

        auto* Atlas = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_WoodButtons_v1.T_CommissionSelection_WoodButtons_v1"));
        bool bNewAtlas = false;
        if (!Atlas)
        {
            if (FPackageName::DoesPackageExist(CommissionWoodButtonsPath)) return 1;
            auto* Factory = NewObject<UTextureFactory>();
            Factory->AddToRoot();
            const uint8* Begin = Bytes.GetData();
            Atlas = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
                CreatePackage(CommissionWoodButtonsPath), TEXT("T_CommissionSelection_WoodButtons_v1"),
                RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
            Factory->RemoveFromRoot();
            if (!Atlas) return 1;
            Atlas->LODGroup = TEXTUREGROUP_UI;
            Atlas->CompressionSettings = TC_EditorIcon;
            Atlas->MipGenSettings = TMGS_NoMipmaps;
            Atlas->SRGB = true;
            Atlas->PostEditChange();
            bNewAtlas = true;
        }
        if (Atlas->GetImportedSize() != FIntPoint(2172, 724)) return 1;

        auto SetButton = [Atlas](UButton* Button, FVector2D Position, FVector2D Size,
            FVector2f PixelMin, FVector2f PixelMax)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(Button->Slot);
            Slot->SetAnchors(FAnchors(0.f, 0.f));
            Slot->SetAlignment(FVector2D::ZeroVector);
            Slot->SetPosition(Position);
            Slot->SetSize(Size);
            Slot->SetZOrder(20);
            FSlateBrush Master;
            Master.SetResourceObject(Atlas);
            Master.DrawAs = ESlateBrushDrawType::Image;
            Master.ImageSize = FVector2f(Size);
            Master.SetUVRegion(FBox2f(PixelMin / FVector2f(2172.f, 724.f),
                PixelMax / FVector2f(2172.f, 724.f)));
            FButtonStyle Style = Button->GetStyle();
            Style.Normal = Master;
            Style.Hovered = Master;
            Style.Hovered.TintColor = FSlateColor(FLinearColor(1.18f, 1.12f, 1.05f, 1.f));
            Style.Pressed = Master;
            Style.Pressed.TintColor = FSlateColor(FLinearColor(.76f, .72f, .68f, 1.f));
            Style.Disabled = Master;
            Style.Disabled.TintColor = FSlateColor(FLinearColor(.53f, .51f, .49f, 1.f));
            Style.NormalPadding = FMargin(0.f);
            Style.PressedPadding = FMargin(0.f, 2.f, 0.f, 0.f);
            Button->SetStyle(Style);
        };
        SetButton(Left, FVector2D(58.f, 920.f), FVector2D(342.f, 96.f),
            FVector2f(58.f, 30.f), FVector2f(780.f, 236.f));
        SetButton(Right, FVector2D(1362.f, 920.f), FVector2D(500.f, 96.f),
            FVector2f(820.f, 30.f), FVector2f(1880.f, 236.f));
        LeftLabel->SetRenderOpacity(0.f);
        RightLabel->SetRenderOpacity(0.f);
        LeftRule->SetVisibility(ESlateVisibility::Collapsed);
        RightRule->SetVisibility(ESlateVisibility::Collapsed);
        LeftArrow->SetVisibility(ESlateVisibility::Collapsed);
        RightArrow->SetVisibility(ESlateVisibility::Collapsed);
        if (bNewAtlas && !Save(Atlas)) return 1;
        if (!Compile(Selection) || !Save(Selection))
        {
            UE_LOG(LogTemp, Error, TEXT("Commission wood buttons: compile/save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("CommissionWoodButtons SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("PolishCommissionSelectionNavigation")))
    {
        auto* Selection = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection"));
        auto* Canvas = Selection && Selection->WidgetTree
            ? Cast<UCanvasPanel>(Selection->WidgetTree->RootWidget) : nullptr;
        auto* LeftGroup = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ReturnFromSelection"))) : nullptr;
        auto* RightGroup = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ViewDossier"))) : nullptr;
        auto* LeftArrow = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ReturnArrow"))) : nullptr;
        auto* RightArrow = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ViewArrow"))) : nullptr;
        auto* LeftRule = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_3"))) : nullptr;
        auto* RightRule = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_5"))) : nullptr;
        auto* LeftText = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("Text_ReturnFromSelection"))) : nullptr;
        auto* RightText = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("Text_ViewDossier"))) : nullptr;
        if (!Canvas || !LeftGroup || !RightGroup || !LeftArrow || !RightArrow
            || !LeftRule || !RightRule || !LeftText || !RightText
            || (LeftText->GetParent() != Canvas && LeftText->GetParent() != LeftGroup)
            || (RightText->GetParent() != Canvas && RightText->GetParent() != RightGroup))
        {
            UE_LOG(LogTemp, Error, TEXT("Selection navigation hierarchy changed; refusing polish"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("CommissionSelectionNavPolish_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionSelection.uasset")),
            *AssetFile(CommissionSelectionPath), false) != COPY_OK) return 1;

        auto Layout = [](UWidget* Widget, FVector2D Position, FVector2D Size, int32 Z)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(Widget->Slot);
            Slot->SetAnchors(FAnchors(0.f, 0.f));
            Slot->SetAlignment(FVector2D::ZeroVector);
            Slot->SetPosition(Position);
            Slot->SetSize(Size);
            Slot->SetZOrder(Z);
        };
        Layout(LeftGroup, FVector2D(58.f, 942.f), FVector2D(410.f, 80.f), 20);
        Layout(RightGroup, FVector2D(1452.f, 942.f), FVector2D(410.f, 80.f), 20);
        Layout(LeftArrow, FVector2D(63.f, 948.f), FVector2D(145.f, 68.f), 21);
        Layout(RightArrow, FVector2D(1712.f, 948.f), FVector2D(145.f, 68.f), 21);
        Layout(LeftRule, FVector2D(211.f, 1018.f), FVector2D(280.f, 38.f), 12);
        Layout(RightRule, FVector2D(1429.f, 1013.f), FVector2D(280.f, 38.f), 12);
        LeftRule->SetVisibility(ESlateVisibility::HitTestInvisible);
        RightRule->SetVisibility(ESlateVisibility::HitTestInvisible);
        LeftArrow->SetVisibility(ESlateVisibility::HitTestInvisible);
        RightArrow->SetVisibility(ESlateVisibility::HitTestInvisible);
        for (UButton* Arrow : {LeftArrow, RightArrow})
        {
            FButtonStyle Style = Arrow->GetStyle();
            for (FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled})
                Brush->ImageSize = FVector2f(145.f, 68.f);
            Arrow->SetStyle(Style);
        }
        auto StyleGroup = [](UButton* Group)
        {
            FButtonStyle Style = Group->GetStyle();
            Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
            Style.Disabled.DrawAs = ESlateBrushDrawType::NoDrawType;
            Style.Hovered.DrawAs = ESlateBrushDrawType::RoundedBox;
            Style.Hovered.TintColor = FSlateColor(FLinearColor(.025f, .015f, .008f, .08f));
            Style.Hovered.OutlineSettings = FSlateBrushOutlineSettings(8.f,
                FSlateColor(FLinearColor(.49f, .31f, .14f, .84f)), 1.5f);
            Style.Pressed.DrawAs = ESlateBrushDrawType::RoundedBox;
            Style.Pressed.TintColor = FSlateColor(FLinearColor(.05f, .03f, .012f, .18f));
            Style.Pressed.OutlineSettings = FSlateBrushOutlineSettings(8.f,
                FSlateColor(FLinearColor(.68f, .45f, .22f, .94f)), 2.f);
            Style.NormalPadding = FMargin(0.f);
            Style.PressedPadding = FMargin(0.f, 2.f, 0.f, 0.f);
            Group->SetStyle(Style);
        };
        StyleGroup(LeftGroup);
        StyleGroup(RightGroup);

        if (LeftText->GetParent() == Canvas)
        {
            Canvas->RemoveChild(LeftText);
            LeftGroup->AddChild(LeftText);
        }
        if (RightText->GetParent() == Canvas)
        {
            Canvas->RemoveChild(RightText);
            RightGroup->AddChild(RightText);
        }
        auto* LeftTextSlot = CastChecked<UButtonSlot>(LeftText->Slot);
        LeftTextSlot->SetHorizontalAlignment(HAlign_Fill);
        LeftTextSlot->SetVerticalAlignment(VAlign_Center);
        LeftTextSlot->SetPadding(FMargin(114.f, 0.f, 0.f, 0.f));
        auto* RightTextSlot = CastChecked<UButtonSlot>(RightText->Slot);
        RightTextSlot->SetHorizontalAlignment(HAlign_Fill);
        RightTextSlot->SetVerticalAlignment(VAlign_Center);
        RightTextSlot->SetPadding(FMargin(0.f, 0.f, 114.f, 0.f));
        LeftText->SetJustification(ETextJustify::Center);
        RightText->SetJustification(ETextJustify::Center);
        LeftText->SetVisibility(ESlateVisibility::HitTestInvisible);
        RightText->SetVisibility(ESlateVisibility::HitTestInvisible);

        if (!Compile(Selection) || !Save(Selection))
        {
            UE_LOG(LogTemp, Error, TEXT("Selection navigation polish failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionNavigationPolish SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("RefineCommissionSelectionUserOrnaments")))
    {
        auto* Selection = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection"));
        auto* Canvas = Selection && Selection->WidgetTree
            ? Cast<UCanvasPanel>(Selection->WidgetTree->RootWidget) : nullptr;
        auto* Title = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("TextBlock_178"))) : nullptr;
        auto* TitleArt = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_1"))) : nullptr;
        auto* LeftRule = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_3"))) : nullptr;
        auto* RightRule = Selection && Selection->WidgetTree
            ? Cast<UImage>(Selection->WidgetTree->FindWidget(TEXT("Image_5"))) : nullptr;
        auto* LeftTextButton = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ReturnFromSelection"))) : nullptr;
        auto* RightTextButton = Selection && Selection->WidgetTree
            ? Cast<UButton>(Selection->WidgetTree->FindWidget(TEXT("Button_ViewDossier"))) : nullptr;
        if (!Canvas || !Title || !TitleArt || !LeftRule || !RightRule
            || !LeftTextButton || !RightTextButton
            || Selection->WidgetTree->FindWidget(TEXT("Button_ReturnArrow"))
            || Selection->WidgetTree->FindWidget(TEXT("Button_ViewArrow")))
        {
            UE_LOG(LogTemp, Error, TEXT("Selection user ornament hierarchy changed; refusing to overwrite"));
            return 1;
        }
        auto* TopTexture = Cast<UTexture2D>(TitleArt->GetBrush().GetResourceObject());
        auto* LeftTexture = Cast<UTexture2D>(LeftRule->GetBrush().GetResourceObject());
        auto* RightTexture = Cast<UTexture2D>(RightRule->GetBrush().GetResourceObject());
        if (!TopTexture || !LeftTexture || !RightTexture
            || TopTexture->Source.GetSizeX() != 2172 || TopTexture->Source.GetSizeY() != 724
            || LeftTexture->Source.GetSizeX() != 2048 || LeftTexture->Source.GetSizeY() != 682
            || RightTexture->Source.GetSizeX() != 2172 || RightTexture->Source.GetSizeY() != 724)
        {
            UE_LOG(LogTemp, Error, TEXT("Selection user ornament textures: top=%s %dx%d left=%s %dx%d right=%s %dx%d"),
                *GetNameSafe(TopTexture), TopTexture ? TopTexture->Source.GetSizeX() : 0, TopTexture ? TopTexture->Source.GetSizeY() : 0,
                *GetNameSafe(LeftTexture), LeftTexture ? LeftTexture->Source.GetSizeX() : 0, LeftTexture ? LeftTexture->Source.GetSizeY() : 0,
                *GetNameSafe(RightTexture), RightTexture ? RightTexture->Source.GetSizeX() : 0, RightTexture ? RightTexture->Source.GetSizeY() : 0);
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("CommissionSelectionUserOrnaments_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionSelection.uasset")),
            *AssetFile(CommissionSelectionPath), false) != COPY_OK) return 1;

        // Anchor the supplied full-width ornament and the live title to the same page center.
        auto* TopSlot = Cast<UCanvasPanelSlot>(TitleArt->Slot);
        auto* TitleSlot = Cast<UCanvasPanelSlot>(Title->Slot);
        if (!TopSlot || !TitleSlot) return 1;
        TopSlot->SetAnchors(FAnchors(.5f, 0.f));
        TopSlot->SetAlignment(FVector2D(.5f, 0.f));
        TopSlot->SetPosition(FVector2D(0.f, -8.f));
        TopSlot->SetZOrder(12);
        TitleArt->SetVisibility(ESlateVisibility::HitTestInvisible);
        TitleSlot->SetAlignment(FVector2D(.5f, 0.f));
        TitleSlot->SetPosition(FVector2D(0.f, TitleSlot->GetPosition().Y));
        TitleSlot->SetZOrder(13);

        auto CropRule = [](UImage* Rule, const FVector2D& OriginalPos,
            const FVector2D& OriginalSize, const FVector2f& MinPixels,
            const FVector2f& MaxPixels, const FVector2f& TextureSize)
        {
            FSlateBrush Brush = Rule->GetBrush();
            Brush.SetUVRegion(FBox2f(MinPixels / TextureSize, MaxPixels / TextureSize));
            Rule->SetBrush(Brush);
            Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* Slot = CastChecked<UCanvasPanelSlot>(Rule->Slot);
            Slot->SetPosition(OriginalPos + FVector2D(MinPixels.X / TextureSize.X * OriginalSize.X,
                MinPixels.Y / TextureSize.Y * OriginalSize.Y));
            Slot->SetSize(FVector2D((MaxPixels.X - MinPixels.X) / TextureSize.X * OriginalSize.X,
                (MaxPixels.Y - MinPixels.Y) / TextureSize.Y * OriginalSize.Y));
            Slot->SetZOrder(12);
        };
        CropRule(LeftRule, FVector2D(28.f, 916.f), FVector2D(506.006f, 184.945f),
            FVector2f(900.f, 360.f), FVector2f(2048.f, 510.f), FVector2f(2048.f, 682.f));
        CropRule(RightRule, FVector2D(1448.f, 934.828f), FVector2D(379.213f, 145.172f),
            FVector2f(0.f, 280.f), FVector2f(1220.f, 500.f), FVector2f(2172.f, 724.f));

        auto MakeInteractiveArrow = [&](const TCHAR* Name, UTexture2D* Texture,
            FVector2D Position, FVector2D Size, FVector2f MinUV, FVector2f MaxUV)
        {
            auto* Button = Make<UButton>(Selection, Name);
            Button->bIsVariable = true;
            FSlateBrush ArrowBrush;
            ArrowBrush.SetResourceObject(Texture);
            ArrowBrush.DrawAs = ESlateBrushDrawType::Image;
            ArrowBrush.ImageSize = FVector2f(Size);
            ArrowBrush.SetUVRegion(FBox2f(MinUV, MaxUV));
            FButtonStyle Style = Button->GetStyle();
            Style.Normal = ArrowBrush;
            Style.Hovered = ArrowBrush;
            Style.Hovered.TintColor = FSlateColor(FLinearColor(1.35f, 1.22f, .95f, 1.f));
            Style.Pressed = ArrowBrush;
            Style.Pressed.TintColor = FSlateColor(FLinearColor(.73f, .63f, .49f, 1.f));
            Style.Disabled = ArrowBrush;
            Style.Disabled.TintColor = FSlateColor(FLinearColor(.43f, .40f, .36f, .7f));
            Style.NormalPadding = FMargin(0.f);
            Style.PressedPadding = FMargin(0.f, 2.f, 0.f, 0.f);
            Button->SetStyle(Style);
            Place(Canvas, Button, Position, Size, 20);
        };
        MakeInteractiveArrow(TEXT("Button_ReturnArrow"), LeftTexture,
            FVector2D(40.35f, 955.33f), FVector2D(214.99f, 108.48f),
            FVector2f(50.f / 2048.f, 145.f / 682.f), FVector2f(920.f / 2048.f, 545.f / 682.f));
        MakeInteractiveArrow(TEXT("Button_ViewArrow"), RightTexture,
            FVector2D(1657.47f, 960.9f), FVector2D(143.17f, 80.22f),
            FVector2f(1200.f / 2172.f, 130.f / 724.f), FVector2f(2020.f / 2172.f, 530.f / 724.f));

        auto* LeftTextSlot = Cast<UCanvasPanelSlot>(LeftTextButton->Slot);
        auto* RightTextSlot = Cast<UCanvasPanelSlot>(RightTextButton->Slot);
        if (!LeftTextSlot || !RightTextSlot) return 1;
        LeftTextSlot->SetPosition(FVector2D(258.f, 952.f));
        LeftTextSlot->SetSize(FVector2D(146.f, 62.f));
        RightTextSlot->SetPosition(FVector2D(1385.f, 952.f));
        RightTextSlot->SetSize(FVector2D(245.f, 62.f));
        LeftTextSlot->SetZOrder(20);
        RightTextSlot->SetZOrder(20);

        if (!Compile(Selection) || !Save(Selection))
        {
            UE_LOG(LogTemp, Error, TEXT("Selection user ornament save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SelectionUserOrnaments SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyCommissionSelectionNavigation")))
    {
        auto* Selection = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection"));
        auto* Canvas = Selection && Selection->WidgetTree
            ? Cast<UCanvasPanel>(Selection->WidgetTree->RootWidget) : nullptr;
        auto* Title = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("TextBlock_178"))) : nullptr;
        auto* OldHint = Selection && Selection->WidgetTree
            ? Cast<UTextBlock>(Selection->WidgetTree->FindWidget(TEXT("TextBlock_121"))) : nullptr;
        if (!Canvas || !Title || !OldHint
            || Selection->WidgetTree->FindWidget(TEXT("Button_ViewDossier"))
            || Selection->WidgetTree->FindWidget(TEXT("Button_ReturnFromSelection")))
        {
            UE_LOG(LogTemp, Error, TEXT("CommissionSelectionNavigation: unexpected selection hierarchy or already applied"));
            return 1;
        }
        const FString Source = FPaths::ProjectSavedDir() /
            TEXT("CodexSourceArt/CommissionSelection/T_CommissionSelection_NavArrows_v1.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("CommissionSelectionNavigation_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionSelection.uasset")),
            *AssetFile(CommissionSelectionPath), false) != COPY_OK) return 1;

        auto* NavigationArt = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_NavArrows_v1.T_CommissionSelection_NavArrows_v1"));
        if (!NavigationArt)
        {
            if (FPackageName::DoesPackageExist(CommissionNavigationArtPath)) return 1;
            auto* Factory = NewObject<UTextureFactory>();
            Factory->AddToRoot();
            const uint8* Begin = Bytes.GetData();
            NavigationArt = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
                CreatePackage(CommissionNavigationArtPath), TEXT("T_CommissionSelection_NavArrows_v1"),
                RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
            Factory->RemoveFromRoot();
            if (!NavigationArt) return 1;
            NavigationArt->LODGroup = TEXTUREGROUP_UI;
            NavigationArt->CompressionSettings = TC_EditorIcon;
            NavigationArt->MipGenSettings = TMGS_NoMipmaps;
            NavigationArt->SRGB = true;
            NavigationArt->PostEditChange();
        }

        OldHint->SetVisibility(ESlateVisibility::Collapsed);
        auto* TitleSlot = Cast<UCanvasPanelSlot>(Title->Slot);
        if (!TitleSlot) return 1;
        TitleSlot->SetPosition(FVector2D(-236.961f, -498.f));
        Title->SetColorAndOpacity(FSlateColor(FLinearColor(.91f, .75f, .53f, 1.f)));

        auto* FooterArt = Make<UImage>(Selection, TEXT("Image_NavigationOrnaments"));
        FooterArt->SetBrushFromTexture(NavigationArt);
        FooterArt->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, FooterArt, FVector2D(0.f, 700.f), FVector2D(1920.f, 630.f), 12);

        auto* LeftRule = Make<UBorder>(Selection, TEXT("Border_TitleRuleLeft"));
        LeftRule->SetBrushColor(FLinearColor(.66f, .46f, .24f, .86f));
        LeftRule->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, LeftRule, FVector2D(565.f, 113.f), FVector2D(360.f, 2.f), 12);
        auto* RightRule = Make<UBorder>(Selection, TEXT("Border_TitleRuleRight"));
        RightRule->SetBrushColor(FLinearColor(.66f, .46f, .24f, .86f));
        RightRule->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, RightRule, FVector2D(995.f, 113.f), FVector2D(360.f, 2.f), 12);
        auto* CenterMark = Make<UImage>(Selection, TEXT("Image_TitleDivider"));
        auto* CenterTexture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/PreparationSelection/Decorations/T_Selection_Quatrefoil.T_Selection_Quatrefoil"));
        if (!CenterTexture) return 1;
        CenterMark->SetBrushFromTexture(CenterTexture);
        CenterMark->SetColorAndOpacity(FLinearColor(2.5f, 2.0f, 1.45f, .95f));
        CenterMark->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, CenterMark, FVector2D(940.f, 90.f), FVector2D(40.f, 48.f), 13);

        auto MakeArrowButton = [&](const TCHAR* ButtonName, const TCHAR* LabelName,
            const TCHAR* Label, FVector2D Position, FVector2D Size)
        {
            auto* Button = Make<UButton>(Selection, ButtonName);
            Button->bIsVariable = true;
            FButtonStyle Style = Button->GetStyle();
            for (FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled})
                Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
            Style.NormalPadding = FMargin(0.f); Style.PressedPadding = FMargin(0.f);
            Button->SetStyle(Style);
            Place(Canvas, Button, Position, Size, 20);
            auto* Text = Make<UTextBlock>(Selection, LabelName);
            Text->SetText(FText::FromString(Label));
            auto Font = Title->GetFont(); Font.Size = 30; Text->SetFont(Font);
            Text->SetColorAndOpacity(FSlateColor(FLinearColor(.88f, .69f, .44f, 1.f)));
            Text->SetVisibility(ESlateVisibility::HitTestInvisible);
            Text->SetJustification(ETextJustify::Center);
            auto* Slot = CastChecked<UButtonSlot>(Button->AddChild(Text));
            Slot->SetHorizontalAlignment(HAlign_Center);
            Slot->SetVerticalAlignment(VAlign_Center);
            Slot->SetPadding(FMargin(0.f));
        };
        MakeArrowButton(TEXT("Button_ReturnFromSelection"), TEXT("Text_ReturnFromSelection"),
            TEXT("返回"), FVector2D(50.f, 945.f), FVector2D(410.f, 70.f));
        MakeArrowButton(TEXT("Button_ViewDossier"), TEXT("Text_ViewDossier"),
            TEXT("查看派遣卷宗"), FVector2D(1460.f, 945.f), FVector2D(410.f, 70.f));

        if (!Compile(Selection) || !Save(NavigationArt) || !Save(Selection))
        {
            UE_LOG(LogTemp, Error, TEXT("CommissionSelectionNavigation: compile/save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("CommissionSelectionNavigation SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("RestorePreparationButtonBase")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, *(FString(SheetPath) + TEXT(".WBP_PreparationSelection")));
        auto* Board = Sheet ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* Return = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        auto* Confirm = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ConfirmPreparation"))) : nullptr;
        auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
        auto* Art = LoadObject<UTexture2D>(nullptr, *(FString(ButtonSocketFolioPath) + TEXT(".T_PreparationSelection_FolioButtonSlots")));
        UImage* Shadows[] = {
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact"))),
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowSoft"))),
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowLeftContact")))
        };
        if (!BoardSlot || !Return || !Confirm || !Art
            || !Board->GetBrush().GetResourceObject()
            || !Board->GetBrush().GetResourceObject()->GetPathName().Contains(TEXT("FolioHD"))
            || BoardSlot->GetPosition() != FVector2D::ZeroVector
            || BoardSlot->GetSize() != FVector2D(680, 850)) return 1;
        for (auto* Shadow : Shadows) if (!Shadow) return 1;
        for (auto* Button : {Return, Confirm}) if (!Cast<UCanvasPanelSlot>(Button->Slot)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationButtonBase_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK
            || IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK) return 1;
        Board->SetBrushFromTexture(Art);
        for (auto* Shadow : Shadows) Shadow->SetBrushFromTexture(Art);
        // Sample the exact plate underneath each button. The surrounding base stays fixed.
        auto SetPlate = [Art](UButton* Button, FVector2D Position, FVector2D Size)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(Button->Slot);
            Slot->SetPosition(Position);
            Slot->SetSize(Size);
            auto Brush = [Art, Position, Size](FLinearColor Tint)
            {
                FSlateBrush Result;
                Result.SetResourceObject(Art);
                Result.DrawAs = ESlateBrushDrawType::Image;
                Result.ImageSize = Size;
                Result.SetUVRegion(FBox2f(FVector2f(Position / FVector2D(680, 850)),
                    FVector2f((Position + Size) / FVector2D(680, 850))));
                Result.TintColor = FSlateColor(Tint);
                return Result;
            };
            FButtonStyle Style = Button->GetStyle();
            Style.SetNormal(Brush(FLinearColor::White));
            Style.SetHovered(Brush(FLinearColor(1.65f, 1.48f, 1.16f, 1.f)));
            Style.SetPressed(Brush(FLinearColor(.48f, .43f, .36f, 1.f)));
            Style.SetDisabled(Brush(FLinearColor(.55f, .53f, .49f, 1.f)));
            Style.NormalPadding = FMargin(0);
            Style.PressedPadding = FMargin(0, 2, 0, 0);
            Button->SetStyle(Style);
        };
        SetPlate(Return, FVector2D(99, 758), FVector2D(214, 51));
        SetPlate(Confirm, FVector2D(362, 758), FVector2D(235, 51));
        if (!Compile(Sheet) || !Compile(BP) || !Save(Sheet) || !Save(BP)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationButtonBase SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("SeparatePreparationActionButtons")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* Return = Sheet && Sheet->WidgetTree
            ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        auto* Confirm = Sheet && Sheet->WidgetTree
            ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ConfirmPreparation"))) : nullptr;
        auto* ReturnSurface = Sheet && Sheet->WidgetTree
            ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_ReturnSurface"))) : nullptr;
        auto* ConfirmSurface = Sheet && Sheet->WidgetTree
            ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_ConfirmSurface"))) : nullptr;
        auto* ReturnSlot = Return ? Cast<UCanvasPanelSlot>(Return->Slot) : nullptr;
        auto* ConfirmSlot = Confirm ? Cast<UCanvasPanelSlot>(Confirm->Slot) : nullptr;
        UImage* Shadows[] = {
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact"))),
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowSoft"))),
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowLeftContact")))
        };
        const UObject* OldArt = Board ? Board->GetBrush().GetResourceObject() : nullptr;
        const FString ReturnPath = TEXT("/Game/UI/Commission/Transparent_Buttons_Icons/04b_Button_Cancel_Brown_Blank");
        const FString ConfirmPath = TEXT("/Game/UI/Commission/Transparent_Buttons_Icons/04_Button_Confirm_Red_Blank");
        if (!OldArt || OldArt->GetPathName() !=
                TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots.T_PreparationSelection_FolioButtonSlots")
            || !ReturnSlot || !ConfirmSlot || !ReturnSurface || !ConfirmSurface
            || ReturnSurface->GetVisibility() != ESlateVisibility::Collapsed
            || ConfirmSurface->GetVisibility() != ESlateVisibility::Collapsed
            || ReturnSlot->GetPosition() != FVector2D(105, 746)
            || ConfirmSlot->GetPosition() != FVector2D(348, 746)
            || FPackageName::DoesPackageExist(ReturnPath) || FPackageName::DoesPackageExist(ConfirmPath))
        {
            UE_LOG(LogTemp, Error, TEXT("SeparatePreparationButtons: unexpected prior state; refusing write"));
            return 1;
        }
        for (const UImage* Shadow : Shadows)
            if (!Shadow || Shadow->GetBrush().GetResourceObject() != OldArt) return 1;
        auto* PlainArt = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD.T_PreparationSelection_FolioHD"));
        if (!PlainArt || PlainArt->GetImportedSize() != FIntPoint(2100, 2996)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationSeparateButtons_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
                *AssetFile(SheetPath), false) != COPY_OK
            || IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")),
                *AssetFile(DossierPath), false) != COPY_OK) return 1;
        auto Import = [](const FString& AssetPath, const TCHAR* SourceName) -> UTexture2D*
        {
            const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/Transparent_Buttons_Icons") / SourceName;
            TArray<uint8> Bytes;
            if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return nullptr;
            const FString Name = FPackageName::GetShortName(AssetPath);
            auto* Factory = NewObject<UTextureFactory>();
            Factory->AddToRoot();
            const uint8* Begin = Bytes.GetData();
            auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
                CreatePackage(*AssetPath), *Name, RF_Public | RF_Standalone, nullptr, TEXT("png"),
                Begin, Begin + Bytes.Num(), GWarn));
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
        auto* ReturnArt = Import(ReturnPath, TEXT("04b_Button_Cancel_Brown_Blank.png"));
        auto* ConfirmArt = Import(ConfirmPath, TEXT("04_Button_Confirm_Red_Blank.png"));
        if (!ReturnArt || !ConfirmArt || ReturnArt->GetImportedSize() != FIntPoint(299, 76)
            || ConfirmArt->GetImportedSize() != FIntPoint(346, 75)) return 1;
        Board->SetBrushFromTexture(PlainArt);
        for (UImage* Shadow : Shadows) Shadow->SetBrushFromTexture(PlainArt);
        auto SetActionStyle = [](UButton* Button, UTexture2D* Art)
        {
            auto Brush = [Art](FLinearColor Color)
            {
                FSlateBrush Result;
                Result.DrawAs = ESlateBrushDrawType::Image;
                Result.ImageSize = FVector2D(Art->GetSizeX(), Art->GetSizeY());
                Result.SetResourceObject(Art);
                Result.TintColor = FSlateColor(Color);
                return Result;
            };
            FButtonStyle Style = Button->GetStyle();
            Style.SetNormal(Brush(FLinearColor(1.f, 1.f, 1.f, 1.f)));
            Style.SetHovered(Brush(FLinearColor(1.3f, 1.19f, 1.04f, 1.f)));
            Style.SetPressed(Brush(FLinearColor(.68f, .62f, .56f, 1.f)));
            Style.SetDisabled(Brush(FLinearColor(.56f, .53f, .48f, 1.f)));
            Style.NormalPadding = FMargin(0);
            Style.PressedPadding = FMargin(0, 2, 0, 0);
            Button->SetStyle(Style);
        };
        SetActionStyle(Return, ReturnArt);
        SetActionStyle(Confirm, ConfirmArt);
        ConfirmSlot->SetSize(FVector2D(245, 56));
        if (!Compile(Sheet) || !Compile(BP) || !Save(ReturnArt) || !Save(ConfirmArt)
            || !Save(Sheet) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("SeparatePreparationButtons: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("SeparatePreparationButtons SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("RevealPreparationButtonSockets")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* ReturnSurface = Sheet && Sheet->WidgetTree
            ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_ReturnSurface"))) : nullptr;
        auto* ConfirmSurface = Sheet && Sheet->WidgetTree
            ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_ConfirmSurface"))) : nullptr;
        auto* Return = Sheet && Sheet->WidgetTree
            ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ReturnToDossier"))) : nullptr;
        auto* Confirm = Sheet && Sheet->WidgetTree
            ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ConfirmPreparation"))) : nullptr;
        const UObject* BoardArt = Board ? Board->GetBrush().GetResourceObject() : nullptr;
        if (!BoardArt || BoardArt->GetPathName() !=
                TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots.T_PreparationSelection_FolioButtonSlots")
            || !ReturnSurface || !ConfirmSurface || !Return || !Confirm
            || ReturnSurface->GetVisibility() != ESlateVisibility::HitTestInvisible
            || ConfirmSurface->GetVisibility() != ESlateVisibility::HitTestInvisible
            || Return->GetStyle().Normal.DrawAs != ESlateBrushDrawType::NoDrawType
            || Confirm->GetStyle().Normal.DrawAs != ESlateBrushDrawType::NoDrawType)
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationButtonSockets: unexpected prior state; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationButtonSockets_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        ReturnSurface->SetVisibility(ESlateVisibility::Collapsed);
        ConfirmSurface->SetVisibility(ESlateVisibility::Collapsed);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationButtonSockets SAVED: integrated frame visible; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("LengthenPreparationScrollThumb")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Thumb = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_PreparationScrollThumb"))) : nullptr;
        auto* ThumbSlot = Thumb ? Cast<UCanvasPanelSlot>(Thumb->Slot) : nullptr;
        if (!ThumbSlot || ThumbSlot->GetPosition() != FVector2D(574, 248)
            || ThumbSlot->GetSize() != FVector2D(9, 120)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationThumbLength_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        ThumbSlot->SetSize(FVector2D(9, 305));
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationThumbLength SAVED: preview thumb height 305; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("BoostPreparationScrollTrack")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Track = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_PreparationScrollTrack"))) : nullptr;
        auto* TrackSlot = Track ? Cast<UCanvasPanelSlot>(Track->Slot) : nullptr;
        if (!TrackSlot || TrackSlot->GetPosition() != FVector2D(575, 248)
            || TrackSlot->GetSize() != FVector2D(7, 306)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationTrackContrast_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        Track->SetColorAndOpacity(FLinearColor(.30f, .22f, .16f, 1.f));
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationTrackContrast SAVED: darker fine rail; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("HidePreparationNativeScrollbar")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Scroll = Sheet && Sheet->WidgetTree
            ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        if (!Scroll || !Sheet->WidgetTree->FindWidget(TEXT("Image_PreparationScrollTrack"))
            || !Sheet->WidgetTree->FindWidget(TEXT("Image_PreparationScrollThumb"))) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationNativeScrollbar_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        Scroll->SetAlwaysShowScrollbar(false);
        Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationNativeScrollbar SAVED: native bar hidden; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("FixPreparationScrollbarGeometry")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree
            ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* Scroll = Sheet && Sheet->WidgetTree
            ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        auto* Up = Sheet && Sheet->WidgetTree
            ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_PreparationScrollUp"))) : nullptr;
        auto* Down = Sheet && Sheet->WidgetTree
            ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_PreparationScrollDown"))) : nullptr;
        auto* UpSlot = Up ? Cast<UCanvasPanelSlot>(Up->Slot) : nullptr;
        auto* DownSlot = Down ? Cast<UCanvasPanelSlot>(Down->Slot) : nullptr;
        auto* TrackTexture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/T_PreparationScrollTrack_v2.T_PreparationScrollTrack_v2"));
        auto* ThumbTexture = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/T_PreparationScrollThumb_v2.T_PreparationScrollThumb_v2"));
        if (!Canvas || !Scroll || !UpSlot || !DownSlot || !TrackTexture || !ThumbTexture
            || Sheet->WidgetTree->FindWidget(TEXT("Image_PreparationScrollTrack"))
            || UpSlot->GetPosition() != FVector2D(566, 219)
            || DownSlot->GetPosition() != FVector2D(566, 556))
        {
            UE_LOG(LogTemp, Error, TEXT("Preparation scrollbar geometry: unexpected asset; no changes"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationScrollbarGeometry_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        Scroll->SetAlwaysShowScrollbar(false);
        Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
        auto BrushFromTexture = [](UTexture2D* Texture, FVector2D Size, FVector2D Min, FVector2D Max)
        {
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.DrawAs = ESlateBrushDrawType::Image;
            Brush.ImageSize = Size;
            Brush.SetUVRegion(FBox2f(FVector2f(Min), FVector2f(Max)));
            Brush.TintColor = FSlateColor(FLinearColor::White);
            return Brush;
        };
        auto* Track = Make<UImage>(Sheet, TEXT("Image_PreparationScrollTrack"));
        Track->bIsVariable = true;
        Track->SetBrush(BrushFromTexture(TrackTexture, FVector2D(7, 306),
            FVector2D(320.f / 725.f, 32.f / 2170.f), FVector2D(408.f / 725.f, 2144.f / 2170.f)));
        Track->SetVisibility(ESlateVisibility::Visible);
        Place(Canvas, Track, FVector2D(575, 248), FVector2D(7, 306), 3);
        auto* Thumb = Make<UImage>(Sheet, TEXT("Image_PreparationScrollThumb"));
        Thumb->bIsVariable = true;
        Thumb->SetBrush(BrushFromTexture(ThumbTexture, FVector2D(9, 120),
            FVector2D(232.f / 725.f, 32.f / 2169.f), FVector2D(488.f / 725.f, 2136.f / 2169.f)));
        Thumb->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, Thumb, FVector2D(574, 248), FVector2D(9, 120), 4);
        UpSlot->SetZOrder(5);
        DownSlot->SetZOrder(5);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationScrollbarGeometry SAVED: aligned custom rail/thumb; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyPreparationScrollbarArt")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto Find = [&](const TCHAR* Name) -> UWidget*
        {
            return Sheet && Sheet->WidgetTree ? Sheet->WidgetTree->FindWidget(Name) : nullptr;
        };
        auto* Scroll = Cast<UScrollBox>(Find(TEXT("Scroll_Preparations")));
        auto* Up = Cast<UButton>(Find(TEXT("Button_PreparationScrollUp")));
        auto* Down = Cast<UButton>(Find(TEXT("Button_PreparationScrollDown")));
        auto* UpImage = Cast<UImage>(Find(TEXT("Image_PreparationScrollUp")));
        auto* DownImage = Cast<UImage>(Find(TEXT("Image_PreparationScrollDown")));
        auto* UpText = Cast<UTextBlock>(Find(TEXT("Text_PreparationScrollUp")));
        auto* DownText = Cast<UTextBlock>(Find(TEXT("Text_PreparationScrollDown")));
        if (!Scroll || !Up || !Down || !UpImage || !DownImage || !UpText || !DownText
            || !Cast<UOverlay>(Up->GetContent()) || !Cast<UOverlay>(Down->GetContent())
            || UpImage->GetParent() != Up->GetContent() || DownImage->GetParent() != Down->GetContent())
        {
            UE_LOG(LogTemp, Error, TEXT("Preparation scrollbar art: unexpected widget tree; no asset changed"));
            return 1;
        }
        const FString ArtDir = FPaths::ProjectContentDir() /
            TEXT("UI/Commission/PreparationSelection/ListStyle");
        struct FSpriteSource { const TCHAR* Name; FIntPoint Size; };
        const FSpriteSource Sources[] = {
            { TEXT("T_PreparationScrollUp_v2"), FIntPoint(1254, 1254) },
            { TEXT("T_PreparationScrollDown_v2"), FIntPoint(1254, 1254) },
            { TEXT("T_PreparationScrollThumb_v2"), FIntPoint(725, 2169) },
            { TEXT("T_PreparationScrollTrack_v2"), FIntPoint(725, 2170) },
        };
        for (const auto& Source : Sources)
        {
            const FString Package = FString(TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/")) + Source.Name;
            if (FPackageName::DoesPackageExist(Package)
                || !FPaths::FileExists(ArtDir / (FString(Source.Name) + TEXT(".png"))))
            {
                UE_LOG(LogTemp, Error, TEXT("Preparation scrollbar art: missing PNG or target exists: %s"), *Package);
                return 1;
            }
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationScrollbarArt_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        UTexture2D* Textures[UE_ARRAY_COUNT(Sources)] = {};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Sources); ++Index)
        {
            const auto& Source = Sources[Index];
            TArray<uint8> Bytes;
            if (!FFileHelper::LoadFileToArray(Bytes, *(ArtDir / (FString(Source.Name) + TEXT(".png"))))) return 1;
            const FString Package = FString(TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/")) + Source.Name;
            auto* Factory = NewObject<UTextureFactory>();
            const uint8* Begin = Bytes.GetData();
            Textures[Index] = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
                CreatePackage(*Package), Source.Name, RF_Public | RF_Standalone,
                nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
            if (!Textures[Index] || Textures[Index]->GetImportedSize() != Source.Size) return 1;
            Textures[Index]->LODGroup = TEXTUREGROUP_UI;
            Textures[Index]->CompressionSettings = TC_EditorIcon;
            Textures[Index]->MipGenSettings = TMGS_NoMipmaps;
            Textures[Index]->SRGB = true;
            Textures[Index]->PostEditChange();
            if (!Save(Textures[Index])) return 1;
        }
        auto Sprite = [](UTexture2D* Texture, FIntPoint Size, FVector2D Min, FVector2D Max)
        {
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.DrawAs = ESlateBrushDrawType::Image;
            Brush.ImageSize = FVector2D(Size);
            Brush.SetUVRegion(FBox2f(FVector2f(Min), FVector2f(Max)));
            Brush.TintColor = FSlateColor(FLinearColor::White);
            return Brush;
        };
        const FSlateBrush Track = Sprite(Textures[3], FIntPoint(13, 300),
            FVector2D(320.f / 725.f, 32.f / 2170.f), FVector2D(408.f / 725.f, 2144.f / 2170.f));
        const FSlateBrush Thumb = Sprite(Textures[2], FIntPoint(13, 145),
            FVector2D(232.f / 725.f, 32.f / 2169.f), FVector2D(488.f / 725.f, 2136.f / 2169.f));
        FSlateBrush Empty;
        Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
        auto Style = Scroll->GetWidgetBarStyle();
        Style.SetVerticalBackgroundImage(Track)
            .SetVerticalTopSlotImage(Empty)
            .SetVerticalBottomSlotImage(Empty)
            .SetNormalThumbImage(Thumb)
            .SetHoveredThumbImage(Thumb)
            .SetDraggedThumbImage(Thumb);
        Scroll->SetWidgetBarStyle(Style);
        Scroll->SetScrollbarThickness(FVector2D(13, 13));
        Scroll->SetScrollbarPadding(FMargin(2, 28, 2, 28));
        auto ApplyArrow = [&](UButton* Button, UImage* Image, UTextBlock* Text, UTexture2D* Texture)
        {
            Image->SetBrush(Sprite(Texture, FIntPoint(25, 27), FVector2D::ZeroVector, FVector2D(1, 1)));
            Image->SetVisibility(ESlateVisibility::HitTestInvisible);
            AlignOverlay(Image, HAlign_Fill, VAlign_Fill);
            Text->SetVisibility(ESlateVisibility::Collapsed);
            auto ButtonStyle = Button->GetStyle();
            for (FSlateBrush* Brush : {&ButtonStyle.Normal, &ButtonStyle.Hovered,
                &ButtonStyle.Pressed, &ButtonStyle.Disabled})
                Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
            ButtonStyle.NormalPadding = FMargin(0);
            ButtonStyle.PressedPadding = FMargin(0);
            Button->SetStyle(ButtonStyle);
        };
        ApplyArrow(Up, UpImage, UpText, Textures[0]);
        ApplyArrow(Down, DownImage, DownText, Textures[1]);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationScrollbarArt SAVED: supplied transparent sprites, 13px scroll rail; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("PolishPreparationScrollbar")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto Find = [&](const TCHAR* Name) -> UWidget*
        {
            return Sheet && Sheet->WidgetTree ? Sheet->WidgetTree->FindWidget(Name) : nullptr;
        };
        auto* Scroll = Cast<UScrollBox>(Find(TEXT("Scroll_Preparations")));
        auto* Up = Cast<UButton>(Find(TEXT("Button_PreparationScrollUp")));
        auto* Down = Cast<UButton>(Find(TEXT("Button_PreparationScrollDown")));
        auto* UpImage = Cast<UImage>(Find(TEXT("Image_PreparationScrollUp")));
        auto* DownImage = Cast<UImage>(Find(TEXT("Image_PreparationScrollDown")));
        auto* ArrowFontSource = Cast<UTextBlock>(Find(TEXT("Text_DetailName")));
        if (!Scroll || !Up || !Down || !UpImage || !DownImage || !ArrowFontSource
            || Up->GetContent() != UpImage || Down->GetContent() != DownImage
            || Find(TEXT("Text_PreparationScrollUp")))
        {
            UE_LOG(LogTemp, Error, TEXT("Preparation scrollbar polish: unexpected widgets; no asset changed"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationScrollbarPolish_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        auto Solid = [](FLinearColor Fill, float Radius, FLinearColor Edge, float EdgeWidth)
        {
            FSlateBrush Brush;
            Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
            Brush.TintColor = FSlateColor(Fill);
            Brush.OutlineSettings = FSlateBrushOutlineSettings(Radius, FSlateColor(Edge), EdgeWidth);
            return Brush;
        };
        const FSlateBrush Track = Solid(FLinearColor(.13f, .077f, .035f, .35f),
            2.f, FLinearColor(.22f, .135f, .068f, .42f), .7f);
        const FSlateBrush EmptyTrack = Solid(FLinearColor(.09f, .05f, .02f, .28f),
            2.f, FLinearColor(.18f, .11f, .05f, .28f), .6f);
        const FSlateBrush Thumb = Solid(FLinearColor(.24f, .145f, .075f, .96f),
            3.f, FLinearColor(.065f, .03f, .012f, .95f), 1.2f);
        const FSlateBrush HoverThumb = Solid(FLinearColor(.31f, .19f, .10f, .98f),
            3.f, FLinearColor(.075f, .035f, .014f, .98f), 1.2f);
        const FSlateBrush DragThumb = Solid(FLinearColor(.19f, .105f, .05f, 1.f),
            3.f, FLinearColor(.045f, .018f, .008f, 1.f), 1.2f);
        auto Style = Scroll->GetWidgetBarStyle();
        Style.SetVerticalBackgroundImage(Track)
            .SetVerticalTopSlotImage(EmptyTrack)
            .SetVerticalBottomSlotImage(EmptyTrack)
            .SetNormalThumbImage(Thumb)
            .SetHoveredThumbImage(HoverThumb)
            .SetDraggedThumbImage(DragThumb);
        Scroll->SetWidgetBarStyle(Style);
        Scroll->SetScrollbarThickness(FVector2D(15, 15));
        auto ReplaceArrow = [&](UButton* Button, UImage* OldImage, const TCHAR* Name, const TCHAR* Glyph)
        {
            Button->RemoveChild(OldImage);
            auto* Layers = Make<UOverlay>(Sheet, *FString::Printf(TEXT("Overlay_%s"), Name));
            Layers->AddChildToOverlay(OldImage);
            OldImage->SetVisibility(ESlateVisibility::Collapsed);
            auto* ArrowText = Make<UTextBlock>(Sheet, Name);
            auto Font = ArrowFontSource->GetFont(); Font.Size = 19; ArrowText->SetFont(Font);
            ArrowText->SetText(FText::FromString(Glyph));
            ArrowText->SetColorAndOpacity(FSlateColor(FLinearColor(.105f, .055f, .025f, 1.f)));
            ArrowText->SetJustification(ETextJustify::Center);
            ArrowText->SetVisibility(ESlateVisibility::HitTestInvisible);
            Layers->AddChildToOverlay(ArrowText);
            AlignOverlay(ArrowText, HAlign_Fill, VAlign_Center);
            auto* ButtonSlot = CastChecked<UButtonSlot>(Button->AddChild(Layers));
            ButtonSlot->SetPadding(FMargin(0));
            ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
            ButtonSlot->SetVerticalAlignment(VAlign_Center);
            auto ButtonStyle = Button->GetStyle();
            ButtonStyle.Normal = Solid(FLinearColor(.36f, .24f, .13f, .06f),
                2.f, FLinearColor::Transparent, 0.f);
            ButtonStyle.Hovered = Solid(FLinearColor(.35f, .21f, .09f, .18f),
                2.f, FLinearColor::Transparent, 0.f);
            ButtonStyle.Pressed = Solid(FLinearColor(.20f, .10f, .035f, .24f),
                2.f, FLinearColor::Transparent, 0.f);
            Button->SetStyle(ButtonStyle);
        };
        ReplaceArrow(Up, UpImage, TEXT("Text_PreparationScrollUp"), TEXT("▲"));
        ReplaceArrow(Down, DownImage, TEXT("Text_PreparationScrollDown"), TEXT("▼"));
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationScrollbarPolish SAVED: crisp native track/thumb/arrows; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("StylePreparationScrollbar")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Scroll = Sheet && Sheet->WidgetTree
            ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        auto* Canvas = Sheet && Sheet->WidgetTree
            ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* Slot = Scroll ? Cast<UCanvasPanelSlot>(Scroll->Slot) : nullptr;
        const FString TexturePackage = TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/T_PreparationScrollbarReference");
        if (!Canvas || !Slot || Slot->GetPosition() != FVector2D(90, 222)
            || Slot->GetSize() != FVector2D(500, 364)
            || Sheet->WidgetTree->FindWidget(TEXT("Button_PreparationScrollUp"))
            || FPackageName::DoesPackageExist(TexturePackage))
        {
            UE_LOG(LogTemp, Error, TEXT("Preparation scrollbar: unexpected current layout or texture; no changes"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationScrollbar_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        TArray<uint8> Bytes;
        const FString Source = FPaths::ProjectContentDir() /
            TEXT("UI/Commission/PreparationSelection/ListStyle/T_PreparationScrollbarReference.png");
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
            CreatePackage(*TexturePackage), TEXT("T_PreparationScrollbarReference"), RF_Public | RF_Standalone,
            nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        if (!Texture || Texture->GetImportedSize() != FIntPoint(84, 813)) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();
        if (!Save(Texture)) return 1;
        auto Crop = [&](float Left, float Top, float Right, float Bottom, FVector2D Size)
        {
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.DrawAs = ESlateBrushDrawType::Image;
            Brush.ImageSize = Size;
            Brush.SetUVRegion(FBox2f(FVector2f(Left / 84.f, Top / 813.f),
                FVector2f(Right / 84.f, Bottom / 813.f)));
            Brush.TintColor = FSlateColor(FLinearColor::White);
            return Brush;
        };
        auto Style = Scroll->GetWidgetBarStyle();
        const FSlateBrush Track = Crop(35, 430, 49, 730, FVector2D(14, 300));
        const FSlateBrush Thumb = Crop(28, 104, 57, 395, FVector2D(17, 145));
        Style.SetVerticalBackgroundImage(Track)
            .SetVerticalTopSlotImage(Track)
            .SetVerticalBottomSlotImage(Track)
            .SetNormalThumbImage(Thumb)
            .SetHoveredThumbImage(Thumb)
            .SetDraggedThumbImage(Thumb);
        Scroll->SetWidgetBarStyle(Style);
        Scroll->SetScrollbarThickness(FVector2D(17, 17));
        Scroll->SetScrollbarPadding(FMargin(2, 28, 2, 28));
        Scroll->SetAlwaysShowScrollbar(true);
        auto MakeArrow = [&](const TCHAR* ButtonName, const TCHAR* ImageName,
            FVector2D Position, float CropTop, float CropBottom)
        {
            auto* Button = Make<UButton>(Sheet, ButtonName);
            Button->bIsVariable = true;
            FButtonStyle ButtonStyle = Button->GetStyle();
            for (FSlateBrush* Brush : {&ButtonStyle.Normal, &ButtonStyle.Hovered,
                &ButtonStyle.Pressed, &ButtonStyle.Disabled})
                Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
            ButtonStyle.NormalPadding = FMargin(0); ButtonStyle.PressedPadding = FMargin(0);
            Button->SetStyle(ButtonStyle);
            auto* Arrow = Make<UImage>(Sheet, ImageName);
            Arrow->SetBrush(Crop(12, CropTop, 72, CropBottom, FVector2D(25, 27)));
            Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* ButtonSlot = CastChecked<UButtonSlot>(Button->AddChild(Arrow));
            ButtonSlot->SetPadding(FMargin(0));
            ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
            ButtonSlot->SetVerticalAlignment(VAlign_Fill);
            Place(Canvas, Button, Position, FVector2D(25, 27), 3);
        };
        MakeArrow(TEXT("Button_PreparationScrollUp"), TEXT("Image_PreparationScrollUp"),
            FVector2D(566, 219), 0, 82);
        MakeArrow(TEXT("Button_PreparationScrollDown"), TEXT("Image_PreparationScrollDown"),
            FVector2D(566, 556), 731, 813);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationScrollbar SAVED: dark functional scroll thumb and clickable arrows; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("TunePreparationTypeContrast")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Type = Sheet && Sheet->WidgetTree
            ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailType"))) : nullptr;
        auto* Stain = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_11"))) : nullptr;
        auto* TypeSlot = Type ? Cast<UCanvasPanelSlot>(Type->Slot) : nullptr;
        auto* StainSlot = Stain ? Cast<UCanvasPanelSlot>(Stain->Slot) : nullptr;
        if (!TypeSlot || !StainSlot || Type->GetParent() != Stain->GetParent()) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationTypeContrast_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        // The text was already on top; the underlying blot's opacity made its strokes blend in.
        StainSlot->SetZOrder(0);
        TypeSlot->SetZOrder(4);
        Stain->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, .42f));
        Type->SetColorAndOpacity(FSlateColor(FLinearColor(.025f, .012f, .004f, 1.f)));
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("Type contrast SAVED: text Z=4 ink dark, stain Z=0 alpha=.42; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("RaisePreparationTypeLabel")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Type = Sheet && Sheet->WidgetTree
            ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailType"))) : nullptr;
        auto* Stain = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_11"))) : nullptr;
        auto* TypeSlot = Type ? Cast<UCanvasPanelSlot>(Type->Slot) : nullptr;
        auto* StainSlot = Stain ? Cast<UCanvasPanelSlot>(Stain->Slot) : nullptr;
        UE_LOG(LogTemp, Display, TEXT("Type label probe: text pos=%s size=%s Z=%d; stain pos=%s size=%s Z=%d"),
            TypeSlot ? *TypeSlot->GetPosition().ToString() : TEXT("missing"),
            TypeSlot ? *TypeSlot->GetSize().ToString() : TEXT("missing"),
            TypeSlot ? TypeSlot->GetZOrder() : -1,
            StainSlot ? *StainSlot->GetPosition().ToString() : TEXT("missing"),
            StainSlot ? *StainSlot->GetSize().ToString() : TEXT("missing"),
            StainSlot ? StainSlot->GetZOrder() : -1);
        if (!TypeSlot || !StainSlot || Type->GetParent() != Stain->GetParent()
            || !FMath::IsNearlyEqual(TypeSlot->GetPosition().X - StainSlot->GetPosition().X, 7.f, 4.f)
            || !FMath::IsNearlyEqual(TypeSlot->GetPosition().Y - StainSlot->GetPosition().Y, 4.f, 4.f))
        {
            UE_LOG(LogTemp, Error, TEXT("Type label: unexpected widget layout; no asset changed"));
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("Type label before: text Z=%d stain Z=%d"),
            TypeSlot->GetZOrder(), StainSlot->GetZOrder());
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationTypeLabel_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")),
            *AssetFile(SheetPath), false) != COPY_OK) return 1;
        // Canvas siblings with equal Z paint in child order; give the ink text an explicit higher layer.
        StainSlot->SetZOrder(1);
        TypeSlot->SetZOrder(2);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("Type label SAVED: text Z=2, stain Z=1; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("LayoutPreparationDetail")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/T_ListIcon_WornPaper.T_ListIcon_WornPaper"));
        if (!Sheet || !Sheet->WidgetTree || !Texture) return 1;
        const TCHAR* Required[] = {TEXT("Border_DetailIconFrame"), TEXT("Border_DetailIconPaper"), TEXT("Image_DetailIcon"),
            TEXT("Text_DetailName"), TEXT("Text_DetailType"), TEXT("Text_DetailDescription"), TEXT("Text_DetailEmpty"),
            TEXT("Text_SelectionMessage"), TEXT("Image_11"), TEXT("Border_DetailPanel")};
        for (const TCHAR* Name : Required)
        {
            auto* W = Sheet->WidgetTree->FindWidget(Name);
            if (!W || !Cast<UCanvasPanelSlot>(W->Slot)) return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("PreparationDetail_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK) return 1;
        auto Move = [&](const TCHAR* Name, FVector2D Pos, FVector2D Size)
        {
            auto* W = Sheet->WidgetTree->FindWidget(Name);
            auto* S = CastChecked<UCanvasPanelSlot>(W->Slot);
            S->SetPosition(Pos); S->SetSize(Size);
            return W;
        };
        auto* Frame = CastChecked<UBorder>(Move(TEXT("Border_DetailIconFrame"), FVector2D(102, 638), FVector2D(100, 100)));
        Frame->SetBrushColor(FLinearColor::Transparent);
        Frame->SetVisibility(ESlateVisibility::Collapsed);
        auto* Paper = CastChecked<UBorder>(Move(TEXT("Border_DetailIconPaper"), FVector2D(102, 638), FVector2D(100, 100)));
        FSlateBrush Brush; Brush.SetResourceObject(Texture); Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.ImageSize = FVector2D(100, 100); Brush.TintColor = FSlateColor(FLinearColor::White);
        Paper->SetBrush(Brush); Paper->SetBrushColor(FLinearColor::White);
        Paper->SetVisibility(ESlateVisibility::Collapsed);
        Move(TEXT("Image_DetailIcon"), FVector2D(111, 647), FVector2D(82, 82))->SetVisibility(ESlateVisibility::Collapsed);
        auto Text = [&](const TCHAR* Id, FVector2D Pos, FVector2D Size, int32 FontSize)
        {
            auto* T = CastChecked<UTextBlock>(Move(Id, Pos, Size));
            auto Font = T->GetFont(); Font.Size = FontSize; T->SetFont(Font);
            return T;
        };
        Text(TEXT("Text_DetailName"), FVector2D(218, 640), FVector2D(354, 30), 22)->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        auto* Type = Text(TEXT("Text_DetailType"), FVector2D(223, 675), FVector2D(60, 21), 14);
        Type->SetJustification(ETextJustify::Center);
        Move(TEXT("Image_11"), FVector2D(216, 671), FVector2D(76, 29))->SetVisibility(ESlateVisibility::Collapsed);
        auto* Description = Text(TEXT("Text_DetailDescription"), FVector2D(218, 702), FVector2D(354, 32), 13);
        Description->SetAutoWrapText(true);
        Description->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        auto* Empty = Text(TEXT("Text_DetailEmpty"), FVector2D(105, 660), FVector2D(470, 36), 18);
        Empty->SetText(FText::FromString(TEXT("选择交付物后在此查看详情")));
        Empty->SetJustification(ETextJustify::Center);
        auto* Message = Text(TEXT("Text_SelectionMessage"), FVector2D(105, 732), FVector2D(470, 14), 10);
        Message->SetText(FText::GetEmpty()); Message->SetVisibility(ESlateVisibility::Collapsed);
        CastChecked<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_DetailPanel")))->SetBrushColor(FLinearColor::Transparent);
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationDetail SAVED: empty state, worn icon paper, compact aligned copy; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyPreparationIconPaper")))
    {
        auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow.WBP_PreparationEntryRow"));
        if (!Row || !Row->WidgetTree) return 1;
        auto* Frame = Cast<UBorder>(Row->WidgetTree->FindWidget(TEXT("Border_IconFrame")));
        auto* Paper = Cast<UBorder>(Row->WidgetTree->FindWidget(TEXT("Border_IconPaper")));
        auto* Idle = Cast<UTextBlock>(Row->WidgetTree->FindWidget(TEXT("Text_MarkerIdle")));
        const FString TexturePackage = TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/T_ListIcon_WornPaper");
        if (!Frame || !Paper || !Idle || FPackageName::DoesPackageExist(TexturePackage)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("PreparationIconPaper_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationEntryRow.uasset")), *AssetFile(PreparationEntryRowPath), false) != COPY_OK) return 1;
        TArray<uint8> Bytes;
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSelection/ListStyle/T_ListIcon_WornPaper.png");
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
            CreatePackage(*TexturePackage), TEXT("T_ListIcon_WornPaper"), RF_Public | RF_Standalone,
            nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        if (!Texture) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();
        if (!Save(Texture)) return 1;
        FSlateBrush PaperBrush;
        PaperBrush.SetResourceObject(Texture);
        PaperBrush.DrawAs = ESlateBrushDrawType::Image;
        PaperBrush.ImageSize = FVector2D(84, 76);
        PaperBrush.TintColor = FSlateColor(FLinearColor::White);
        Frame->SetBrushColor(FLinearColor::Transparent);
        Frame->SetPadding(FMargin(0));
        Paper->SetBrush(PaperBrush);
        Paper->SetBrushColor(FLinearColor::White);
        Paper->SetPadding(FMargin(7));
        Idle->SetColorAndOpacity(FSlateColor(FLinearColor(.18f, .09f, .035f, 1.f)));
        if (!Compile(Row)) return 1;
        Row->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignSizeMode = EDesignPreviewSizeMode::Desired;
        FBlueprintEditorUtils::MarkBlueprintAsModified(Row);
        if (!Save(Row)) return 1;
        UE_LOG(LogTemp, Display, TEXT("IconPaper SAVED texture=%s idle=brown frame=transparent; backup=%s"), *TexturePackage, *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("SpacePreparationRows")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow.WBP_PreparationEntryRow"));
        if (!Sheet || !Sheet->WidgetTree || !Row || !Row->WidgetTree) return 1;
        for (auto* WidgetBP : {Sheet, Row}) WidgetBP->WidgetTree->ForEachWidget([&](UWidget* W)
        {
            FString Info = W->GetName() + TEXT(" parent=") + GetNameSafe(W->GetParent());
            if (auto* S = Cast<UCanvasPanelSlot>(W->Slot)) Info += FString::Printf(TEXT(" pos=%s size=%s"), *S->GetPosition().ToString(), *S->GetSize().ToString());
            if (auto* B = Cast<UBorder>(W)) Info += TEXT(" color=") + B->GetBrushColor().ToString();
            if (auto* S = Cast<USizeBox>(W)) Info += FString::Printf(TEXT(" overrides=%g,%g"), S->GetWidthOverride(), S->GetHeightOverride());
            UE_LOG(LogTemp, Display, TEXT("RowSpacing probe %s"), *Info);
        });
        if (!FParse::Param(*Params, TEXT("Apply"))) return 0;
        auto* ListBG = Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_List")));
        auto* List = Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations")));
        auto* ListSlot = List ? Cast<UCanvasPanelSlot>(List->Slot) : nullptr;
        auto Find = [&](const TCHAR* Name) { return Row->WidgetTree->FindWidget(Name); };
        auto* RootSize = Cast<USizeBox>(Find(TEXT("Size_Row")));
        auto* ButtonSize = Cast<USizeBox>(Find(TEXT("Size_Button")));
        auto* IconSize = Cast<USizeBox>(Find(TEXT("Size_Icon")));
        auto* CopySize = Cast<USizeBox>(Find(TEXT("Size_Copy")));
        auto* MarkerSize = Cast<USizeBox>(Find(TEXT("Size_Marker")));
        auto* Copy = Cast<UVerticalBox>(Find(TEXT("Box_Copy")));
        auto* Summary = Cast<UTextBlock>(Find(TEXT("Text_Summary")));
        auto* Name = Cast<UTextBlock>(Find(TEXT("Text_Name")));
        auto* Top = Cast<UImage>(Find(TEXT("Image_RowPencilTop")));
        auto* Bottom = Cast<UImage>(Find(TEXT("Image_RowPencilBottom")));
        auto* Button = Cast<UButton>(Find(TEXT("Button_Entry")));
        if (!ListBG || !ListSlot || !RootSize || !ButtonSize || !IconSize || !CopySize || !MarkerSize || !Copy || !Summary || !Name || !Top || !Bottom || !Button) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("PreparationRowSpacing_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        for (const TCHAR* Path : {SheetPath, PreparationEntryRowPath})
            if (IFileManager::Get().Copy(*(BackupDir / FPaths::GetCleanFilename(AssetFile(Path))), *AssetFile(Path), false) != COPY_OK) return 1;
        ListBG->SetBrushColor(FLinearColor::Transparent);
        auto NoDraw = [](FSlateBrush& B) { B.DrawAs = ESlateBrushDrawType::NoDrawType; };
        auto Style = Button->GetStyle();
        NoDraw(Style.Normal); NoDraw(Style.Hovered); NoDraw(Style.Pressed); NoDraw(Style.Disabled);
        Style.NormalPadding = FMargin(0); Style.PressedPadding = FMargin(0);
        Button->SetStyle(Style);
        ListSlot->SetPosition(FVector2D(90, 222));
        ListSlot->SetSize(FVector2D(500, 364));
        RootSize->SetWidthOverride(484);
        RootSize->SetHeightOverride(91);
        ButtonSize->SetHeightOverride(83);
        IconSize->SetWidthOverride(84); IconSize->SetHeightOverride(76);
        CastChecked<UHorizontalBoxSlot>(IconSize->Slot)->SetVerticalAlignment(VAlign_Center);
        MarkerSize->SetWidthOverride(38);
        CopySize->SetWidthOverride(FMath::Max(100.f, RootSize->GetWidthOverride() - 126.f));
        CastChecked<USizeBoxSlot>(Copy->Slot)->SetVerticalAlignment(VAlign_Center);
        CastChecked<UVerticalBoxSlot>(Name->Slot)->SetPadding(FMargin(14, 0, 2, 0));
        CastChecked<UVerticalBoxSlot>(Summary->Slot)->SetPadding(FMargin(14, 7, 2, 0));
        if (auto* Diamond = Find(TEXT("Image_SelectedDiamond")))
            CastChecked<UOverlaySlot>(Diamond->Slot)->SetPadding(FMargin(7, 0, 0, 0));
        for (auto* Line : {Top, Bottom})
        {
            auto Brush = Line->GetBrush();
            Brush.SetUVRegion(FBox2f(FVector2f(0, 9.f/24.f), FVector2f(1, 15.f/24.f)));
            Brush.ImageSize.Y = 3.f;
            Line->SetBrush(Brush);
        }
        auto Shift = [&](const TCHAR* WidgetName, float DeltaY, float Height = 0.f)
        {
            auto* W = Sheet->WidgetTree->FindWidget(WidgetName);
            auto* S = W ? Cast<UCanvasPanelSlot>(W->Slot) : nullptr;
            if (!S) return;
            S->SetPosition(S->GetPosition() + FVector2D(0, DeltaY));
            if (Height > 0.f) S->SetSize(FVector2D(S->GetSize().X, Height));
        };
        // Give four larger rows their own space, keeping the detail block above the button sockets.
        Shift(TEXT("Text_DetailHeading"), 48);
        Shift(TEXT("Image"), 48);
        Shift(TEXT("Image_1"), 48);
        Shift(TEXT("Image_15"), 48);
        Shift(TEXT("Border_DetailPanel"), 48, 144);
        Shift(TEXT("Image_DetailIcon"), 38);
        Shift(TEXT("Border_DetailIconFrame"), 38);
        Shift(TEXT("Border_DetailIconPaper"), 38);
        Shift(TEXT("Text_DetailName"), 48);
        Shift(TEXT("Text_DetailType"), 32);
        Shift(TEXT("Image_11"), 32);
        Shift(TEXT("Text_DetailDescription"), 36, 44);
        Shift(TEXT("Text_DetailEmpty"), 36);
        Shift(TEXT("Text_SelectionMessage"), 19, 14);
        if (auto* Message = Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectionMessage"))))
        {
            auto Font = Message->GetFont(); Font.Size = 10; Message->SetFont(Font);
        }
        if (!Compile(Row) || !Compile(Sheet)) return 1;
        Row->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignSizeMode = EDesignPreviewSizeMode::Desired;
        FBlueprintEditorUtils::MarkBlueprintAsModified(Row);
        if (!Save(Row) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("RowSpacing SAVED viewport=500x364 row=484x91 content=83 icon=84x76; transparent list; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyPreparationRowArt")))
    {
        auto* RowBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow.WBP_PreparationEntryRow"));
        if (!RowBP || !RowBP->WidgetTree) return 1;
        auto Find = [&](const TCHAR* Name) { return RowBP->WidgetTree->FindWidget(Name); };
        auto* Tint = Cast<UBorder>(Find(TEXT("Border_SelectionTint")));
        auto* Surface = Cast<UBorder>(Find(TEXT("Border_RowSurface")));
        auto* Divider = Cast<UBorder>(Find(TEXT("Border_Divider")));
        auto* DividerSize = Cast<USizeBox>(Find(TEXT("Size_Divider")));
        auto* Marker = Cast<UTextBlock>(Find(TEXT("Text_MarkerSelected")));
        auto* Layers = Cast<UOverlay>(Find(TEXT("Overlay_Row")));
        if (!Tint || !Surface || !Divider || !DividerSize || !Marker || !Layers
            || Tint->GetContent() || Find(TEXT("Image_RowPencilTop"))) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationRowArt_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationEntryRow.uasset")),
            *AssetFile(PreparationEntryRowPath), false) != COPY_OK) return 1;
        const TCHAR* Names[] = {TEXT("list_row_pencil_top_v3"), TEXT("list_row_pencil_bottom_v3"),
            TEXT("list_selected_row_red_brown_v2"), TEXT("list_diamond_selected")};
        TArray<UTexture2D*> Textures;
        for (const TCHAR* Name : Names)
        {
            const FString PackagePath = FString(TEXT("/Game/UI/Commission/PreparationSelection/ListStyle/")) + Name;
            if (FPackageName::DoesPackageExist(PackagePath)) return 1;
            const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSelection/ListStyle") / (FString(Name) + TEXT(".png"));
            TArray<uint8> Bytes;
            if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
            auto* Factory = NewObject<UTextureFactory>();
            const uint8* Begin = Bytes.GetData();
            auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
                CreatePackage(*PackagePath), FName(Name), RF_Public | RF_Standalone, nullptr,
                TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
            if (!Texture) return 1;
            Texture->LODGroup = TEXTUREGROUP_UI;
            Texture->CompressionSettings = TC_EditorIcon;
            Texture->MipGenSettings = TMGS_NoMipmaps;
            Texture->SRGB = true;
            Texture->PostEditChange();
            if (!Save(Texture)) return 1;
            Textures.Add(Texture);
        }
        auto Brush = [](UTexture2D* Texture, FVector2D Size)
        {
            FSlateBrush Result;
            Result.SetResourceObject(Texture);
            Result.ImageSize = Size;
            Result.DrawAs = ESlateBrushDrawType::Image;
            Result.TintColor = FSlateColor(FLinearColor::White);
            return Result;
        };
        Surface->SetBrushColor(FLinearColor::Transparent);
        Tint->SetBrush(Brush(Textures[2], FVector2D(664, 70)));
        Tint->SetBrushColor(FLinearColor(1, 1, 1, .65f));
        Tint->SetPadding(FMargin(0));
        // The selected diamond shares the selection layer visibility, preserving the native binding contract.
        auto* SelectionLayers = Make<UOverlay>(RowBP, TEXT("Overlay_SelectedArt"));
        auto* TintSlot = CastChecked<UBorderSlot>(Tint->AddChild(SelectionLayers));
        TintSlot->SetHorizontalAlignment(HAlign_Fill);
        TintSlot->SetVerticalAlignment(VAlign_Fill);
        auto* Diamond = Make<UImage>(RowBP, TEXT("Image_SelectedDiamond"));
        Diamond->SetBrush(Brush(Textures[3], FVector2D(24, 24)));
        Diamond->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* DiamondSlot = SelectionLayers->AddChildToOverlay(Diamond);
        DiamondSlot->SetHorizontalAlignment(HAlign_Left);
        DiamondSlot->SetVerticalAlignment(VAlign_Center);
        DiamondSlot->SetPadding(FMargin(3, 0, 0, 0));
        Marker->SetText(FText::GetEmpty());
        auto* Top = Make<UImage>(RowBP, TEXT("Image_RowPencilTop"));
        Top->SetBrush(Brush(Textures[0], FVector2D(664, 5)));
        Top->SetVisibility(ESlateVisibility::HitTestInvisible);
        Layers->AddChildToOverlay(Top);
        AlignOverlay(Top, HAlign_Fill, VAlign_Top);
        Divider->SetBrush(Brush(Textures[1], FVector2D(664, 5)));
        Divider->SetBrushColor(FLinearColor::White);
        // Keep the 72-unit row height; render the bottom line inside the row instead of adding height.
        DividerSize->SetVisibility(ESlateVisibility::Collapsed);
        auto* Bottom = Make<UImage>(RowBP, TEXT("Image_RowPencilBottom"));
        Bottom->SetBrush(Brush(Textures[1], FVector2D(664, 5)));
        Bottom->SetVisibility(ESlateVisibility::HitTestInvisible);
        Layers->AddChildToOverlay(Bottom);
        AlignOverlay(Bottom, HAlign_Fill, VAlign_Bottom);
        if (!Compile(RowBP)) return 1;
        RowBP->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignSizeMode = EDesignPreviewSizeMode::Desired;
        FBlueprintEditorUtils::MarkBlueprintAsModified(RowBP);
        if (!Save(RowBP)) return 1;
        UE_LOG(LogTemp, Display, TEXT("PreparationRowArt SAVED: four textures, pencil edges and selected diamond; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("CreatePreparationEntryRow")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* SheetFont = Sheet && Sheet->WidgetTree
            ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailEmpty"))) : nullptr;
        UTextBlock* RowFontSource = SheetFont ? SheetFont : FontSource;
        if (!RowFontSource || FPackageName::DoesPackageExist(PreparationEntryRowPath))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow: missing font source or destination already exists; no asset was changed"));
            return 1;
        }

        auto* RowBP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
            UPreparationEntryRowWidgetBase::StaticClass(), CreatePackage(PreparationEntryRowPath),
            TEXT("WBP_PreparationEntryRow"), BPTYPE_Normal, UWidgetBlueprint::StaticClass(),
            UWidgetBlueprintGeneratedClass::StaticClass()));
        if (!RowBP) return 1;

        auto* RowRoot = Make<USizeBox>(RowBP, TEXT("Size_Row"));
        RowRoot->SetWidthOverride(664.f);
        RowRoot->SetHeightOverride(72.f);
        RowBP->WidgetTree->RootWidget = RowRoot;
        auto* Stack = Make<UVerticalBox>(RowBP, TEXT("Box_RowStack"));
        RowRoot->AddChild(Stack);
        auto* ButtonHeight = Make<USizeBox>(RowBP, TEXT("Size_Button"));
        ButtonHeight->SetHeightOverride(70.f);
        Stack->AddChildToVerticalBox(ButtonHeight);
        auto* Button = Make<UButton>(RowBP, TEXT("Button_Entry"));
        Button->bIsVariable = true;
        Button->SetBackgroundColor(FLinearColor::Transparent);
        ButtonHeight->AddChild(Button);
        auto* Layers = Make<UOverlay>(RowBP, TEXT("Overlay_Row"));
        auto* ButtonContentSlot = CastChecked<UButtonSlot>(Button->AddChild(Layers));
        ButtonContentSlot->SetPadding(FMargin(0.f));
        ButtonContentSlot->SetHorizontalAlignment(HAlign_Fill);
        ButtonContentSlot->SetVerticalAlignment(VAlign_Fill);

        auto* Surface = Make<UBorder>(RowBP, TEXT("Border_RowSurface"));
        Surface->SetBrushColor(FLinearColor(.57f, .41f, .25f, .08f));
        Surface->SetVisibility(ESlateVisibility::HitTestInvisible);
        Layers->AddChildToOverlay(Surface);
        AlignOverlay(Surface, HAlign_Fill, VAlign_Fill);
        auto* SelectionTint = Make<UBorder>(RowBP, TEXT("Border_SelectionTint"));
        SelectionTint->bIsVariable = true;
        SelectionTint->SetBrushColor(FLinearColor(.38f, .16f, .10f, .48f));
        SelectionTint->SetVisibility(ESlateVisibility::Collapsed);
        Layers->AddChildToOverlay(SelectionTint);
        AlignOverlay(SelectionTint, HAlign_Fill, VAlign_Fill);

        auto* Content = Make<UHorizontalBox>(RowBP, TEXT("Box_RowContent"));
        Content->SetVisibility(ESlateVisibility::HitTestInvisible);
        Layers->AddChildToOverlay(Content);
        AlignOverlay(Content, HAlign_Fill, VAlign_Fill);
        auto* MarkerBox = Make<USizeBox>(RowBP, TEXT("Size_Marker"));
        MarkerBox->SetWidthOverride(30.f);
        Content->AddChildToHorizontalBox(MarkerBox);
        auto* MarkerLayers = Make<UOverlay>(RowBP, TEXT("Overlay_Marker"));
        MarkerBox->AddChild(MarkerLayers);
        auto MakeMarker = [&](const TCHAR* Name, const TCHAR* Glyph, FLinearColor Color, ESlateVisibility Visibility)
        {
            auto* Marker = Make<UTextBlock>(RowBP, Name);
            Marker->bIsVariable = true;
            Marker->SetText(FText::FromString(Glyph));
            auto Font = RowFontSource->GetFont(); Font.Size = 18; Marker->SetFont(Font);
            Marker->SetColorAndOpacity(FSlateColor(Color));
            Marker->SetJustification(ETextJustify::Center);
            Marker->SetVisibility(Visibility);
            MarkerLayers->AddChildToOverlay(Marker);
            AlignOverlay(Marker, HAlign_Center, VAlign_Center);
            return Marker;
        };
        MakeMarker(TEXT("Text_MarkerIdle"), TEXT("◆"), FLinearColor(.37f, .29f, .18f), ESlateVisibility::HitTestInvisible);
        MakeMarker(TEXT("Text_MarkerSelected"), TEXT("◇"), FLinearColor(.44f, .045f, .025f), ESlateVisibility::Collapsed);

        auto* IconBox = Make<USizeBox>(RowBP, TEXT("Size_Icon"));
        IconBox->SetWidthOverride(70.f); IconBox->SetHeightOverride(64.f);
        Content->AddChildToHorizontalBox(IconBox);
        auto* IconFrame = Make<UBorder>(RowBP, TEXT("Border_IconFrame"));
        IconFrame->bIsVariable = true;
        IconFrame->SetBrushColor(FLinearColor(.26f, .16f, .075f, .58f));
        IconFrame->SetPadding(FMargin(1.f));
        IconFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
        IconBox->AddChild(IconFrame);
        auto* IconPaper = Make<UBorder>(RowBP, TEXT("Border_IconPaper"));
        IconPaper->bIsVariable = true;
        IconPaper->SetBrushColor(FLinearColor(.66f, .52f, .33f, .76f));
        IconPaper->SetPadding(FMargin(4.f));
        IconFrame->AddChild(IconPaper);
        auto* IconLayers = Make<UOverlay>(RowBP, TEXT("Overlay_Icon"));
        IconPaper->AddChild(IconLayers);
        auto* Icon = Make<UImage>(RowBP, TEXT("Image_Icon"));
        Icon->bIsVariable = true;
        Icon->SetVisibility(ESlateVisibility::Collapsed);
        IconLayers->AddChildToOverlay(Icon);
        AlignOverlay(Icon, HAlign_Fill, VAlign_Fill);
        auto* Placeholder = Make<UTextBlock>(RowBP, TEXT("Text_IconPlaceholder"));
        Placeholder->bIsVariable = true;
        Placeholder->SetText(FText::FromString(TEXT("◇")));
        auto PlaceholderFont = RowFontSource->GetFont(); PlaceholderFont.Size = 28; Placeholder->SetFont(PlaceholderFont);
        Placeholder->SetColorAndOpacity(FSlateColor(FLinearColor(.35f, .25f, .14f)));
        Placeholder->SetJustification(ETextJustify::Center);
        Placeholder->SetVisibility(ESlateVisibility::HitTestInvisible);
        IconLayers->AddChildToOverlay(Placeholder);
        AlignOverlay(Placeholder, HAlign_Center, VAlign_Center);

        auto* CopyBox = Make<USizeBox>(RowBP, TEXT("Size_Copy"));
        CopyBox->SetWidthOverride(520.f);
        Content->AddChildToHorizontalBox(CopyBox);
        auto* Copy = Make<UVerticalBox>(RowBP, TEXT("Box_Copy"));
        CopyBox->AddChild(Copy);
        auto MakeCopy = [&](const TCHAR* Name, const TCHAR* Sample, int32 FontSize, FLinearColor Color, FMargin Padding)
        {
            auto* Text = Make<UTextBlock>(RowBP, Name);
            Text->bIsVariable = true;
            Text->SetText(FText::FromString(Sample));
            auto Font = RowFontSource->GetFont(); Font.Size = FontSize; Text->SetFont(Font);
            Text->SetColorAndOpacity(FSlateColor(Color));
            Text->SetAutoWrapText(false);
            Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
            Text->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* Slot = Copy->AddChildToVerticalBox(Text);
            Slot->SetPadding(Padding);
            return Text;
        };
        MakeCopy(TEXT("Text_Name"), TEXT("物品名称"), 20, FLinearColor(.018f, .008f, .003f), FMargin(12.f, 7.f, 2.f, 0.f));
        MakeCopy(TEXT("Text_Summary"), TEXT("物品简短描述"), 14, FLinearColor(.065f, .035f, .014f), FMargin(12.f, 1.f, 2.f, 0.f));

        auto* DividerHeight = Make<USizeBox>(RowBP, TEXT("Size_Divider"));
        DividerHeight->SetHeightOverride(1.f);
        Stack->AddChildToVerticalBox(DividerHeight);
        auto* Divider = Make<UBorder>(RowBP, TEXT("Border_Divider"));
        Divider->bIsVariable = true;
        Divider->SetBrushColor(FLinearColor(.26f, .14f, .065f, .30f));
        Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
        DividerHeight->AddChild(Divider);

        if (!Compile(RowBP))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow: failed to compile the new widget blueprint"));
            return 1;
        }
        auto* RowDefault = RowBP->GeneratedClass
            ? RowBP->GeneratedClass->GetDefaultObject<UUserWidget>() : nullptr;
        if (!RowDefault) return 1;
        RowDefault->DesignSizeMode = EDesignPreviewSizeMode::Desired;
        FBlueprintEditorUtils::MarkBlueprintAsModified(RowBP);
        if (!Save(RowBP))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow: failed to save the new widget blueprint"));
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("PreparationEntryRow SAVED: %s"), PreparationEntryRowPath);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("FixPreparationEntryRowSlots")))
    {
        auto* RowBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow.WBP_PreparationEntryRow"));
        auto* RowRoot = RowBP && RowBP->WidgetTree
            ? Cast<USizeBox>(RowBP->WidgetTree->RootWidget) : nullptr;
        auto FindRow = [&](const TCHAR* Name) -> UWidget*
        {
            return RowBP && RowBP->WidgetTree ? RowBP->WidgetTree->FindWidget(Name) : nullptr;
        };
        auto* Layers = Cast<UOverlay>(FindRow(TEXT("Overlay_Row")));
        auto* ButtonSlot = Layers ? Cast<UButtonSlot>(Layers->Slot) : nullptr;
        auto* Surface = FindRow(TEXT("Border_RowSurface"));
        auto* Tint = FindRow(TEXT("Border_SelectionTint"));
        auto* Content = FindRow(TEXT("Box_RowContent"));
        auto* IdleMarker = FindRow(TEXT("Text_MarkerIdle"));
        auto* SelectedMarker = FindRow(TEXT("Text_MarkerSelected"));
        auto* Icon = FindRow(TEXT("Image_Icon"));
        auto* Placeholder = FindRow(TEXT("Text_IconPlaceholder"));
        UWidget* FillWidgets[] = {Surface, Tint, Content, Icon};
        UWidget* CenterWidgets[] = {IdleMarker, SelectedMarker, Placeholder};
        bool bExpectedSlots = ButtonSlot && ButtonSlot->GetHorizontalAlignment() == HAlign_Center
            && ButtonSlot->GetVerticalAlignment() == VAlign_Center;
        for (UWidget* Widget : FillWidgets)
        {
            auto* Slot = Widget ? Cast<UOverlaySlot>(Widget->Slot) : nullptr;
            bExpectedSlots &= Slot && Slot->GetHorizontalAlignment() == HAlign_Left
                && Slot->GetVerticalAlignment() == VAlign_Top;
        }
        for (UWidget* Widget : CenterWidgets)
        {
            auto* Slot = Widget ? Cast<UOverlaySlot>(Widget->Slot) : nullptr;
            bExpectedSlots &= Slot && Slot->GetHorizontalAlignment() == HAlign_Left
                && Slot->GetVerticalAlignment() == VAlign_Top;
        }
        auto* RowDefault = RowBP && RowBP->GeneratedClass
            ? RowBP->GeneratedClass->GetDefaultObject<UUserWidget>() : nullptr;
        if (!RowRoot || !RowRoot->IsWidthOverride() || !RowRoot->IsHeightOverride()
            || !FMath::IsNearlyEqual(RowRoot->GetWidthOverride(), 664.f)
            || !FMath::IsNearlyEqual(RowRoot->GetHeightOverride(), 72.f)
            || !RowDefault || RowDefault->DesignSizeMode != EDesignPreviewSizeMode::Desired
            || !bExpectedSlots)
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow slots: unexpected layout; no asset was changed"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationEntryRowSlots_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationEntryRow.uasset")),
            *AssetFile(PreparationEntryRowPath), false) != COPY_OK) return 1;
        ButtonSlot->SetPadding(FMargin(0.f));
        ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
        ButtonSlot->SetVerticalAlignment(VAlign_Fill);
        for (UWidget* Widget : FillWidgets) AlignOverlay(Widget, HAlign_Fill, VAlign_Fill);
        for (UWidget* Widget : CenterWidgets) AlignOverlay(Widget, HAlign_Center, VAlign_Center);
        if (!Compile(RowBP))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow slots: compile failed; backup=%s"), *BackupDir);
            return 1;
        }
        RowDefault = RowBP->GeneratedClass->GetDefaultObject<UUserWidget>();
        if (!RowDefault) return 1;
        RowDefault->DesignSizeMode = EDesignPreviewSizeMode::Desired;
        FBlueprintEditorUtils::MarkBlueprintAsModified(RowBP);
        if (!Save(RowBP))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow slots: save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("PreparationEntryRow slots SAVED: fill row/selection/icon, center markers; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("FixPreparationEntryRowSize")))
    {
        auto* RowBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationEntryRow.WBP_PreparationEntryRow"));
        auto* RowRoot = RowBP && RowBP->WidgetTree
            ? Cast<USizeBox>(RowBP->WidgetTree->RootWidget) : nullptr;
        auto* RowDefault = RowBP && RowBP->GeneratedClass
            ? RowBP->GeneratedClass->GetDefaultObject<UUserWidget>() : nullptr;
        if (!RowRoot || RowRoot->GetFName() != TEXT("Size_Row")
            || RowRoot->IsWidthOverride() || !RowRoot->IsHeightOverride()
            || !FMath::IsNearlyEqual(RowRoot->GetHeightOverride(), 72.f)
            || !RowDefault || RowDefault->DesignSizeMode != EDesignPreviewSizeMode::FillScreen)
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow size: unexpected layout; no asset was changed"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationEntryRowSize_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationEntryRow.uasset")),
            *AssetFile(PreparationEntryRowPath), false) != COPY_OK) return 1;
        RowRoot->SetWidthOverride(664.f);
        if (!Compile(RowBP))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow size: compile failed; backup=%s"), *BackupDir);
            return 1;
        }
        RowDefault = RowBP->GeneratedClass->GetDefaultObject<UUserWidget>();
        if (!RowDefault) return 1;
        RowDefault->DesignSizeMode = EDesignPreviewSizeMode::Desired;
        FBlueprintEditorUtils::MarkBlueprintAsModified(RowBP);
        if (!Save(RowBP))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationEntryRow size: save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("PreparationEntryRow size SAVED width=664 height=72 preview=Desired backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("TunePreparationContentRules")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        const TPair<const TCHAR*, float> Widths[] = {
            {TEXT("Border_TitleRuleRight"), 55.f},
            {TEXT("Border_ListHeadingRule"), 310.f},
            {TEXT("Border_DetailHeadingRule"), 315.f},
            {TEXT("Border_DetailTopRule"), 515.f}};
        if (!Sheet || !Sheet->WidgetTree) return 1;
        for (const auto& Rule : Widths)
        {
            auto* Widget = Sheet->WidgetTree->FindWidget(Rule.Key);
            if (!Widget || !Cast<UCanvasPanelSlot>(Widget->Slot)) return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationContentRules_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK)
            return 1;
        for (const auto& Rule : Widths)
        {
            auto* Slot = CastChecked<UCanvasPanelSlot>(Sheet->WidgetTree->FindWidget(Rule.Key)->Slot);
            Slot->SetSize(FVector2D(Rule.Value, Slot->GetSize().Y));
        }
        if (!Compile(Sheet) || !Save(Sheet)) return 1;
        UE_LOG(LogTemp, Display, TEXT("Preparation content rules TUNED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("PolishPreparationContent")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* Title = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
        auto* SlotText = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_SelectedPreparationSlot"))) : nullptr;
        auto* ListHeading = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_ListHeading"))) : nullptr;
        auto* DetailHeading = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailHeading"))) : nullptr;
        auto* DetailIcon = Sheet ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_DetailIcon"))) : nullptr;
        auto* DetailType = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailType"))) : nullptr;
        auto* DetailDescription = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailDescription"))) : nullptr;
        auto* DetailPanel = Sheet ? Cast<UBorder>(Sheet->WidgetTree->FindWidget(TEXT("Border_DetailPanel"))) : nullptr;
        if (!Canvas || !Title || !SlotText || !ListHeading || !DetailHeading || !DetailIcon
            || !DetailType || !DetailDescription || !DetailPanel
            || Sheet->WidgetTree->FindWidget(TEXT("Border_ListHeadingRule"))
            || !Cast<UCanvasPanelSlot>(SlotText->Slot) || !Cast<UCanvasPanelSlot>(DetailIcon->Slot))
        {
            UE_LOG(LogTemp, Error, TEXT("Preparation content polish: unexpected sheet; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationContent_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK)
            return 1;
        auto AddInkRule = [&](const TCHAR* Name, FVector2D Position, FVector2D Size, float Opacity)
        {
            auto* Rule = Make<UBorder>(Sheet, Name);
            Rule->SetBrushColor(FLinearColor(.23f, .11f, .045f, Opacity));
            Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
            Place(Canvas, Rule, Position, Size, 3);
        };
        AddInkRule(TEXT("Border_TitleRuleLeft"), FVector2D(168, 127), FVector2D(122, 2), .48f);
        AddInkRule(TEXT("Border_TitleRuleRight"), FVector2D(550, 127), FVector2D(55, 2), .48f);
        auto* SlotTag = Make<UBorder>(Sheet, TEXT("Border_SlotPaperTag"));
        SlotTag->SetBrushColor(FLinearColor(.38f, .24f, .13f, .28f));
        SlotTag->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, SlotTag, FVector2D(324, 159), FVector2D(192, 30), 2);
        auto* SlotCanvas = CastChecked<UCanvasPanelSlot>(SlotText->Slot);
        SlotCanvas->SetPosition(FVector2D(324, 159)); SlotCanvas->SetSize(FVector2D(192, 30));
        SlotText->SetText(FText::FromString(TEXT("准备位 · I")));
        auto SlotFont = SlotText->GetFont(); SlotFont.Size = 19; SlotText->SetFont(SlotFont);
        SlotText->SetJustification(ETextJustify::Center);
        AddInkRule(TEXT("Border_ListHeadingRule"), FVector2D(300, 224), FVector2D(310, 2), .55f);
        AddInkRule(TEXT("Border_DetailHeadingRule"), FVector2D(295, 569), FVector2D(315, 2), .55f);
        AddInkRule(TEXT("Border_DetailTopRule"), FVector2D(95, 535), FVector2D(515, 1), .38f);
        DetailPanel->SetBrushColor(FLinearColor(.31f, .18f, .075f, .12f));
        auto* IconFrame = Make<UBorder>(Sheet, TEXT("Border_DetailIconFrame"));
        IconFrame->SetBrushColor(FLinearColor(.23f, .12f, .055f, .65f));
        IconFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, IconFrame, FVector2D(110, 587), FVector2D(108, 108), 3);
        auto* IconPaper = Make<UBorder>(Sheet, TEXT("Border_DetailIconPaper"));
        IconPaper->SetBrushColor(FLinearColor(.63f, .48f, .29f, .78f));
        IconPaper->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, IconPaper, FVector2D(112, 589), FVector2D(104, 104), 3);
        auto* IconSlot = CastChecked<UCanvasPanelSlot>(DetailIcon->Slot);
        IconSlot->SetPosition(FVector2D(119, 596)); IconSlot->SetSize(FVector2D(90, 90));
        auto* TypeTag = Make<UBorder>(Sheet, TEXT("Border_DetailTypeTag"));
        TypeTag->SetBrushColor(FLinearColor(.40f, .28f, .15f, .34f));
        TypeTag->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Canvas, TypeTag, FVector2D(226, 625), FVector2D(82, 25), 3);
        auto* TypeSlot = CastChecked<UCanvasPanelSlot>(DetailType->Slot);
        TypeSlot->SetPosition(FVector2D(235, 627)); TypeSlot->SetSize(FVector2D(65, 22));
        auto TypeFont = DetailType->GetFont(); TypeFont.Size = 14; DetailType->SetFont(TypeFont);
        auto* DescriptionSlot = CastChecked<UCanvasPanelSlot>(DetailDescription->Slot);
        DescriptionSlot->SetPosition(FVector2D(226, 652)); DescriptionSlot->SetSize(FVector2D(450, 52));
        if (!Compile(Sheet) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("Preparation content polish: save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("Preparation content POLISHED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("AddPreparationListDetails")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Canvas = Sheet && Sheet->WidgetTree ? Cast<UCanvasPanel>(Sheet->WidgetTree->RootWidget) : nullptr;
        auto* List = Sheet ? Cast<UScrollBox>(Sheet->WidgetTree->FindWidget(TEXT("Scroll_Preparations"))) : nullptr;
        auto* DetailEmpty = Sheet ? Cast<UTextBlock>(Sheet->WidgetTree->FindWidget(TEXT("Text_DetailEmpty"))) : nullptr;
        auto* Confirm = Sheet ? Cast<UButton>(Sheet->WidgetTree->FindWidget(TEXT("Button_ConfirmPreparation"))) : nullptr;
        auto* Board = Sheet ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        if (!Canvas || !List || !DetailEmpty || !Confirm || !Board || List->GetChildrenCount() != 0
            || !Board->GetBrush().GetResourceObject()
            || Board->GetBrush().GetResourceObject()->GetPathName() !=
                TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots.T_PreparationSelection_FolioButtonSlots")
            || Sheet->WidgetTree->FindWidget(TEXT("Text_DetailName")))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationListDetails: unexpected sheet; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("PreparationListDetails_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK)
            return 1;
        const FSlateFontInfo BaseFont = DetailEmpty->GetFont();
        auto AddText = [&](const TCHAR* Name, int32 Size, FVector2D Pos, FVector2D Area)
        {
            auto* Label = Make<UTextBlock>(Sheet, Name);
            auto Font = BaseFont; Font.Size = Size; Label->SetFont(Font);
            Label->SetColorAndOpacity(FSlateColor(FLinearColor(.09f, .05f, .025f, 1.f)));
            Label->SetVisibility(ESlateVisibility::Collapsed);
            Place(Canvas, Label, Pos, Area, 4);
            return Label;
        };
        auto* Icon = Make<UImage>(Sheet, TEXT("Image_DetailIcon"));
        Icon->SetVisibility(ESlateVisibility::Collapsed);
        Place(Canvas, Icon, FVector2D(112, 588), FVector2D(104, 105), 4);
        AddText(TEXT("Text_DetailName"), 22, FVector2D(226, 585), FVector2D(330, 36));
        AddText(TEXT("Text_DetailType"), 16, FVector2D(226, 622), FVector2D(330, 27));
        auto* Description = AddText(TEXT("Text_DetailDescription"), 16, FVector2D(226, 650), FVector2D(330, 54));
        Description->SetAutoWrapText(true);
        AddText(TEXT("Text_SelectionMessage"), 15, FVector2D(110, 713), FVector2D(465, 27));
        if (!Compile(Sheet) || !Save(Sheet))
        {
            UE_LOG(LogTemp, Error, TEXT("PreparationListDetails: save failed; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("PreparationListDetails SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyButtonSocketFolioTrial")))
    {
        auto* Sheet = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = Sheet && Sheet->WidgetTree
            ? Cast<UImage>(Sheet->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        const UObject* OldBoard = Board ? Board->GetBrush().GetResourceObject() : nullptr;
        UImage* Shadows[] = {
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact"))),
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowSoft"))),
            Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowLeftContact")))
        };
        if (!Sheet || !Board || !OldBoard || OldBoard->GetPathName() !=
            TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD.T_PreparationSelection_FolioHD")
            || FPackageName::DoesPackageExist(ButtonSocketFolioPath))
        {
            UE_LOG(LogTemp, Error, TEXT("ButtonSocketFolio: unexpected folio state; refusing write"));
            return 1;
        }
        for (const UImage* Shadow : Shadows)
            if (!Shadow || Shadow->GetBrush().GetResourceObject() != OldBoard)
            {
                UE_LOG(LogTemp, Error, TEXT("ButtonSocketFolio: shadow does not match old silhouette; refusing write"));
                return 1;
            }
        const FString Source = FPaths::ProjectContentDir() /
            TEXT("UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("ButtonSocketFolioTrial_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSelection.uasset")), *AssetFile(SheetPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
            CreatePackage(ButtonSocketFolioPath), TEXT("T_PreparationSelection_FolioButtonSlots"),
            RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Texture || Texture->GetImportedSize() != FIntPoint(1050, 1498)) return 1;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->SRGB = true;
        Texture->PostEditChange();
        Board->SetBrushFromTexture(Texture);
        for (UImage* Shadow : Shadows) Shadow->SetBrushFromTexture(Texture);
        if (!Compile(Sheet) || !Compile(BP) || !Save(Texture) || !Save(Sheet) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("ButtonSocketFolio: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("ButtonSocketFolio SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("TuneFolioLeftContactShadow")))
    {
        auto* Sheet = Cast<UUserWidget>(BP->WidgetTree->FindWidget(TEXT("PreparationSelection")));
        auto* SheetSlot = Sheet ? Cast<UCanvasPanelSlot>(Sheet->Slot) : nullptr;
        auto* SheetBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = SheetBP && SheetBP->WidgetTree
            ? Cast<UImage>(SheetBP->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
        auto* Shadow = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowLeftContact")));
        auto* ShadowSlot = Shadow ? Cast<UCanvasPanelSlot>(Shadow->Slot) : nullptr;
        if (!SheetSlot || !BoardSlot || !ShadowSlot
            || !ShadowSlot->GetPosition().Equals(
                SheetSlot->GetPosition() + BoardSlot->GetPosition() + FVector2D(-12.f, -4.f), .1f)
            || !ShadowSlot->GetSize().Equals(BoardSlot->GetSize(), .1f)
            || !FMath::IsNearlyEqual(Shadow->GetColorAndOpacity().A, .28f, .001f))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioLeftContactTune: unexpected prior state; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("FolioLeftContactTune_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        ShadowSlot->SetPosition(SheetSlot->GetPosition() + BoardSlot->GetPosition() + FVector2D(-6.f, -2.f));
        Shadow->SetColorAndOpacity(FLinearColor(.012f, .006f, .003f, .42f));
        if (!Compile(BP) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioLeftContactTune: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("FolioLeftContactTune SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("AddFolioLeftContactShadow")))
    {
        auto* Content = Cast<UCanvasPanel>(BP->WidgetTree->FindWidget(TEXT("Canvas_DeskContent")));
        auto* Sheet = Cast<UUserWidget>(BP->WidgetTree->FindWidget(TEXT("PreparationSelection")));
        auto* SheetSlot = Sheet ? Cast<UCanvasPanelSlot>(Sheet->Slot) : nullptr;
        auto* SheetBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = SheetBP && SheetBP->WidgetTree
            ? Cast<UImage>(SheetBP->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
        auto* RightContact = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact")));
        if (!Content || !SheetSlot || !BoardSlot || !Board || !Board->GetBrush().GetResourceObject()
            || !RightContact || BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowLeftContact"))
            || !FMath::IsNearlyEqual(RightContact->GetColorAndOpacity().A, .48f, .001f))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioLeftContact: unexpected prior state; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("FolioLeftContact_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        auto* Shadow = Make<UImage>(BP, TEXT("Image_FolioShadowLeftContact"));
        Shadow->SetBrushFromTexture(CastChecked<UTexture2D>(Board->GetBrush().GetResourceObject()));
        Shadow->SetColorAndOpacity(FLinearColor(.012f, .006f, .003f, .42f));
        Shadow->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Content, Shadow, SheetSlot->GetPosition() + BoardSlot->GetPosition() + FVector2D(-6.f, -2.f),
            BoardSlot->GetSize(), 0);
        if (!Compile(BP) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioLeftContact: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("FolioLeftContact SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("AlignFolioContactShadows")))
    {
        auto* Sheet = Cast<UUserWidget>(BP->WidgetTree->FindWidget(TEXT("PreparationSelection")));
        auto* SheetSlot = Sheet ? Cast<UCanvasPanelSlot>(Sheet->Slot) : nullptr;
        auto* SheetBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = SheetBP && SheetBP->WidgetTree
            ? Cast<UImage>(SheetBP->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
        auto* Contact = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact")));
        auto* Soft = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowSoft")));
        auto* ContactSlot = Contact ? Cast<UCanvasPanelSlot>(Contact->Slot) : nullptr;
        auto* SoftSlot = Soft ? Cast<UCanvasPanelSlot>(Soft->Slot) : nullptr;
        if (!SheetSlot || !BoardSlot || !ContactSlot || !SoftSlot
            || !ContactSlot->GetSize().Equals(SheetSlot->GetSize(), .1f)
            || !SoftSlot->GetSize().Equals(SheetSlot->GetSize(), .1f)
            || !FMath::IsNearlyEqual(Contact->GetColorAndOpacity().A, .48f, .001f)
            || !FMath::IsNearlyEqual(Soft->GetColorAndOpacity().A, .22f, .001f))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioShadowGeometry: unexpected prior state; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("FolioShadowGeometry_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        ContactSlot->SetPosition(SheetSlot->GetPosition() + BoardSlot->GetPosition() + FVector2D(10.f, 14.f));
        SoftSlot->SetPosition(SheetSlot->GetPosition() + BoardSlot->GetPosition() + FVector2D(24.f, 32.f));
        ContactSlot->SetSize(BoardSlot->GetSize());
        SoftSlot->SetSize(BoardSlot->GetSize());
        if (!Compile(BP) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioShadowGeometry: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("FolioShadowGeometry SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("TuneFolioContactShadows")))
    {
        auto* Sheet = Cast<UUserWidget>(BP->WidgetTree->FindWidget(TEXT("PreparationSelection")));
        auto* SheetSlot = Sheet ? Cast<UCanvasPanelSlot>(Sheet->Slot) : nullptr;
        auto* Contact = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact")));
        auto* Soft = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowSoft")));
        auto* ContactSlot = Contact ? Cast<UCanvasPanelSlot>(Contact->Slot) : nullptr;
        auto* SoftSlot = Soft ? Cast<UCanvasPanelSlot>(Soft->Slot) : nullptr;
        if (!SheetSlot || !ContactSlot || !SoftSlot
            || !ContactSlot->GetPosition().Equals(SheetSlot->GetPosition() + FVector2D(6.f, 9.f), .1f)
            || !SoftSlot->GetPosition().Equals(SheetSlot->GetPosition() + FVector2D(14.f, 20.f), .1f)
            || !FMath::IsNearlyEqual(Contact->GetColorAndOpacity().A, .27f, .001f)
            || !FMath::IsNearlyEqual(Soft->GetColorAndOpacity().A, .10f, .001f))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioContactShadows: unexpected prior state; refusing write"));
            return 1;
        }
        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("FolioContactShadowTune_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;
        Contact->SetColorAndOpacity(FLinearColor(.03f, .016f, .008f, .48f));
        Soft->SetColorAndOpacity(FLinearColor(.03f, .016f, .008f, .22f));
        ContactSlot->SetPosition(SheetSlot->GetPosition() + FVector2D(10.f, 14.f));
        SoftSlot->SetPosition(SheetSlot->GetPosition() + FVector2D(24.f, 32.f));
        if (!Compile(BP) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("FolioContactShadows: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("FolioContactShadows SAVED; backup=%s"), *BackupDir);
        return 0;
    }
    if (FParse::Param(*Params, TEXT("ApplyContactShadows")))
    {
        auto* Content = Cast<UCanvasPanel>(BP->WidgetTree->FindWidget(TEXT("Canvas_DeskContent")));
        auto* Dossier = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_BackgroundDossier")));
        auto* Sheet = Cast<UUserWidget>(BP->WidgetTree->FindWidget(TEXT("PreparationSelection")));
        auto* SheetBP = LoadObject<UWidgetBlueprint>(nullptr,
            TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSelection.WBP_PreparationSelection"));
        auto* Board = SheetBP && SheetBP->WidgetTree
            ? Cast<UImage>(SheetBP->WidgetTree->FindWidget(TEXT("Image_SelectionBoard"))) : nullptr;
        auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
        auto* DossierSlot = Dossier ? Cast<UCanvasPanelSlot>(Dossier->Slot) : nullptr;
        auto* SheetSlot = Sheet ? Cast<UCanvasPanelSlot>(Sheet->Slot) : nullptr;
        auto* Desk = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_PanDesk")));
        if (!Content || !DossierSlot || !SheetSlot || !BoardSlot || !Desk || Desk->GetParent() != Content
            || !Board || !Dossier->GetBrush().GetResourceObject() || !Board->GetBrush().GetResourceObject()
            || Dossier->GetBrush().GetResourceObject()->GetPathName() !=
                TEXT("/Game/UI/Commission/Background/T_DispatchDossier_RingClip.T_DispatchDossier_RingClip")
            || Board->GetBrush().GetResourceObject()->GetPathName() !=
                TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioHD.T_PreparationSelection_FolioHD")
            || BP->WidgetTree->FindWidget(TEXT("Image_DossierShadowContact"))
            || BP->WidgetTree->FindWidget(TEXT("Image_DossierShadowSoft"))
            || BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowContact"))
            || BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowSoft"))
            || BP->WidgetTree->FindWidget(TEXT("Image_FolioShadowLeftContact")))
        {
            UE_LOG(LogTemp, Error, TEXT("ContactShadows: unexpected layout or existing layer; refusing write"));
            return 1;
        }

        const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("CommissionContactShadows_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *AssetFile(DossierPath), false) != COPY_OK
            || !FFileHelper::SaveStringToFile(Manifest, *(BackupDir / TEXT("layout-before.txt")))) return 1;

        struct FShadowSource
        {
            const TCHAR* Label;
            UTexture2D* Texture;
            FVector2D Position;
            FVector2D Size;
        };
        const FShadowSource Sources[] = {
            {TEXT("Dossier"), CastChecked<UTexture2D>(Dossier->GetBrush().GetResourceObject()),
                DossierSlot->GetPosition(), DossierSlot->GetSize()},
            {TEXT("Folio"), CastChecked<UTexture2D>(Board->GetBrush().GetResourceObject()),
                SheetSlot->GetPosition() + BoardSlot->GetPosition(), BoardSlot->GetSize()}
        };
        for (const FShadowSource& Source : Sources)
        {
            const bool bFolio = FCString::Strcmp(Source.Label, TEXT("Folio")) == 0;
            for (const TCHAR* Layer : { TEXT("Soft"), TEXT("Contact") })
            {
                const bool bContact = FCString::Strcmp(Layer, TEXT("Contact")) == 0;
                const FString Name = FString::Printf(TEXT("Image_%sShadow%s"), Source.Label, Layer);
                auto* Shadow = Make<UImage>(BP, *Name);
                Shadow->SetBrushFromTexture(Source.Texture);
                Shadow->SetColorAndOpacity(FLinearColor(.03f, .016f, .008f,
                    bFolio ? (bContact ? .48f : .22f) : (bContact ? .27f : .10f)));
                Shadow->SetVisibility(ESlateVisibility::HitTestInvisible);
                const FVector2D Offset = bFolio
                    ? (bContact ? FVector2D(10.f, 14.f) : FVector2D(24.f, 32.f))
                    : (bContact ? FVector2D(6.f, 9.f) : FVector2D(14.f, 20.f));
                Place(Content, Shadow, Source.Position + Offset, Source.Size, 0);
            }
        }
        auto* LeftShadow = Make<UImage>(BP, TEXT("Image_FolioShadowLeftContact"));
        LeftShadow->SetBrushFromTexture(CastChecked<UTexture2D>(Board->GetBrush().GetResourceObject()));
        LeftShadow->SetColorAndOpacity(FLinearColor(.012f, .006f, .003f, .42f));
        LeftShadow->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Content, LeftShadow, SheetSlot->GetPosition() + BoardSlot->GetPosition() + FVector2D(-6.f, -2.f),
            BoardSlot->GetSize(), 0);
        if (!Compile(BP) || !Save(BP))
        {
            UE_LOG(LogTemp, Error, TEXT("ContactShadows: partial save; backup=%s"), *BackupDir);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("ContactShadows SAVED; backup=%s"), *BackupDir);
        return 0;
    }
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
