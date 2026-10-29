#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/Texture2D.h"
#include "Factories/TextureFactory.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 InstallPreparationRemoveButton()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Existing = Cast<UButton>(Tree.FindWidget(TEXT("Button_ClearPreparation")));
    auto* ExistingSlot = Existing ? Cast<UCanvasPanelSlot>(Existing->Slot) : nullptr;
    // Migrate only the first stock placement; never overwrite later artist edits.
    if (Existing && (!ExistingSlot || !ExistingSlot->GetPosition().Equals(FVector2D(-3.f,3.f))))
    {
        UE_LOG(LogTemp, Display, TEXT("RemoveInk: already authored; preserving layout"));
        return 0;
    }
    auto* Card = Cast<UImage>(Tree.FindWidget(TEXT("Image_ItemCard")));
    auto* Canvas = Card ? Cast<UCanvasPanel>(Card->GetParent()) : nullptr;
    auto* CardSlot = Card ? Cast<UCanvasPanelSlot>(Card->Slot) : nullptr;
    if (!Canvas || !CardSlot) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationRemove_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup, true);
    if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_PreparationSlot.uasset")), *Filename, false) != COPY_OK) return 1;
    const FString TexturePath(TEXT("/Game/UI/Commission/PreparationSlot/Icons/T_Preparation_RemoveInk"));
    auto* Texture = LoadObject<UTexture2D>(nullptr, *TexturePath);
    if (!Texture)
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSlot/SourcePNG/T_Preparation_RemoveInk.png")))) return 1;
        const uint8* Begin = Bytes.GetData();
        auto* Factory = NewObject<UTextureFactory>();
        Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(*TexturePath),
            TEXT("T_Preparation_RemoveInk"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        if (!Texture) return 1;
        FAssetRegistryModule::AssetCreated(Texture);
    }
    Texture->LODGroup = TEXTUREGROUP_UI; Texture->CompressionSettings = TC_EditorIcon;
    Texture->MipGenSettings = TMGS_SimpleAverage; Texture->Filter = TF_Trilinear;
    Texture->NeverStream = true; Texture->MaxTextureSize = 128;
    Texture->AddressX = TA_Clamp; Texture->AddressY = TA_Clamp; Texture->SRGB = true;
    Texture->PostEditChange();
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString TextureFile = FPackageName::LongPackageNameToFilename(TexturePath, TEXT(".uasset"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(TextureFile), true);
    if (!UPackage::SavePackage(Texture->GetOutermost(), Texture, *TextureFile, Args)) return 1;
    BP->Modify(); Tree.Modify();
    auto* Button = Existing ? Existing : Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_ClearPreparation"));
    if (!Existing) { Button->bIsVariable = true; BP->OnVariableAdded(Button->GetFName()); }
    FSlateBrush Brush; Brush.DrawAs = ESlateBrushDrawType::Image;
    Brush.SetResourceObject(Texture); Brush.ImageSize = FVector2D(24.f);
    FButtonStyle Style = Button->GetStyle();
    Style.Normal = Style.Hovered = Style.Pressed = Style.Disabled = Brush;
    Style.Hovered.TintColor = FSlateColor(FLinearColor(.6f,.6f,.6f,1.f));
    Style.Pressed.TintColor = FSlateColor(FLinearColor(.4f,.4f,.4f,1.f));
    Style.NormalPadding = Style.PressedPadding = FMargin(0.f);
    Button->SetStyle(Style); Button->SetCursor(EMouseCursor::Hand);
    Button->SetRenderTransformPivot(FVector2D(.5f));
    Button->SetVisibility(ESlateVisibility::Collapsed);
    auto* Slot = ExistingSlot ? ExistingSlot : Canvas->AddChildToCanvas(Button);
    const auto Anchors = CardSlot->GetAnchors();
    Slot->SetAnchors(FAnchors(Anchors.Maximum.X, Anchors.Minimum.Y));
    Slot->SetAlignment(FVector2D(1.f,0.f));
    Slot->SetPosition(FVector2D(-13.f,16.f)); Slot->SetSize(FVector2D(24.f));
    Slot->SetZOrder(30);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("RemoveInk: SAVED button+texture; backup=%s"), *Backup);
    return 0;
}
