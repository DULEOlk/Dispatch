#include "CommissionCardEffectsCommandlet.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/MovieScene2DTransformTrack.h"
#include "Animation/MovieScene2DTransformSection.h"
#include "MovieScene.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "Tracks/MovieSceneColorTrack.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Sections/MovieSceneColorSection.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Animation/UMGSequencePlayer.h"
#include "UObject/UnrealType.h"
#include "Misc/AutomationTest.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/CanvasPanel.h"
#include "Engine/Texture2D.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "Factories/TextureFactory.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/FileHelper.h"

namespace
{
int32 UseSharedPreparationDividers()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Frame = Cast<UImage>(Tree.FindWidget(TEXT("Image_DecorPreparationFrame")));
    auto* Top = Cast<UImage>(Tree.FindWidget(TEXT("Image_PreparationDividerTop")));
    auto* Bottom = Cast<UImage>(Tree.FindWidget(TEXT("Image_PreparationDividerBottom")));
    auto* Canvas = Cast<UCanvasPanel>(Tree.FindWidget(TEXT("Canvas_ActionArtwork")));
    auto* Row = Cast<UHorizontalBox>(Tree.FindWidget(TEXT("Box_PreparationSlots")));
    auto* Artwork = Cast<UImage>(Tree.FindWidget(TEXT("Image_DispatchActionArtwork")));
    if (!Canvas || !Row || Row->GetChildrenCount() != 3 || !Artwork || (!Frame && (!Top || !Bottom))) return 1;
    const auto* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : Cast<UCanvasPanelSlot>(Top->Slot);
    const auto* RowSlot = Cast<UCanvasPanelSlot>(Row->Slot);
    const auto* ArtworkSlot = Cast<UCanvasPanelSlot>(Artwork->Slot);
    if (!FrameSlot || !RowSlot || !ArtworkSlot) return 1;
    const float Left = FrameSlot->GetPosition().X;
    const float Width = FrameSlot->GetSize().X;
    const FVector2D RowPosition = RowSlot->GetPosition(), RowSize = RowSlot->GetSize();
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("DispatchDividers_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup, true);
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_CommissionDispatch.uasset")), *Filename, false) != COPY_OK) return 1;
    const FString TexturePackage(TEXT("/Game/UI/Commission/PreparationSlot/T_Preparation_SharedDivider"));
    UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *TexturePackage);
    if (!Texture)
    {
        const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Commission/PreparationSlot/SourcePNG/T_Preparation_SharedDivider.png");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
        auto* Factory = NewObject<UTextureFactory>();
        const uint8* Begin = Bytes.GetData();
        Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(*TexturePackage),
            TEXT("T_Preparation_SharedDivider"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        if (!Texture) return 1;
        FAssetRegistryModule::AssetCreated(Texture);
    }
    if (Texture->GetImportedSize() != FIntPoint(2172, 724)) return 1;
    Texture->LODGroup = TEXTUREGROUP_UI; Texture->CompressionSettings = TC_EditorIcon;
    Texture->MipGenSettings = TMGS_SimpleAverage; Texture->Filter = TF_Trilinear;
    Texture->NeverStream = true; Texture->AddressX = TA_Clamp; Texture->AddressY = TA_Clamp;
    Texture->SRGB = true; Texture->PostEditChange();
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString TextureFilename = FPackageName::LongPackageNameToFilename(TexturePackage, FPackageName::GetAssetPackageExtension());
    if (!UPackage::SavePackage(Texture->GetOutermost(), Texture, *TextureFilename, Args)) return 1;
    BP->Modify(); Tree.Modify();
    // Replace the old decoration as a whole. The three slot widgets are untouched.
    BP->OnVariableRemoved(TEXT("Image_DecorPreparationFrame"));
    if (Frame) Tree.RemoveWidget(Frame);
    FSlateBrush Brush;
    Brush.SetResourceObject(Texture); Brush.DrawAs = ESlateBrushDrawType::Image;
    Brush.ImageSize = FVector2D(2132.f, 68.f);
    Brush.SetUVRegion(FBox2f(FVector2f(20.f / 2172.f, 324.f / 724.f), FVector2f(2152.f / 2172.f, 392.f / 724.f)));
    const float Height = Width * 68.f / 2132.f;
    for (int32 Index = 0; Index < 2; ++Index)
    {
        UImage* Image = Index == 0 ? Top : Bottom;
        const FName Name(Index == 0 ? TEXT("Image_PreparationDividerTop") : TEXT("Image_PreparationDividerBottom"));
        if (!Image)
        {
            Image = Tree.ConstructWidget<UImage>(UImage::StaticClass(), Name);
            Canvas->AddChildToCanvas(Image); BP->OnVariableAdded(Name);
        }
        Image->SetBrush(Brush); Image->SetColorAndOpacity(FLinearColor::White);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* Slot = CastChecked<UCanvasPanelSlot>(Image->Slot);
        Slot->SetAnchors(FAnchors(0.f)); Slot->SetAlignment(FVector2D::ZeroVector); Slot->SetAutoSize(false);
        const float CenterY = Index == 0 ? RowPosition.Y - 16.f : RowPosition.Y + RowSize.Y + 16.f;
        Slot->SetPosition(FVector2D(Left, CenterY - Height * .5f)); Slot->SetSize(FVector2D(Width, Height));
        Slot->SetZOrder(ArtworkSlot->GetZOrder() - 1);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("SharedDividers: removed entire old frame; row unchanged; width=%.3f; backup=%s"), Width, *Backup);
    return 0;
}

int32 CreatePreparationSlotBlueprint()
{
    constexpr TCHAR AssetPath[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot");
    if (LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot")))
    {
        UE_LOG(LogTemp, Error, TEXT("PreparationSlot: asset already exists; refusing overwrite"));
        return 1;
    }
    UTexture2D* NormalTexture = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/PreparationSlot/T_PreparationSlot_Frame_Normal.T_PreparationSlot_Frame_Normal"));
    UTexture2D* HoverTexture = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/PreparationSlot/T_PreparationSlot_Frame_Hover.T_PreparationSlot_Frame_Hover"));
    if (!NormalTexture || !HoverTexture) return 1;

    UPackage* Package = CreatePackage(AssetPath);
    auto* BP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
        UUserWidget::StaticClass(), Package, TEXT("WBP_PreparationSlot"), BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Size = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_Slot"));
    Size->SetMinDesiredWidth(160.f);
    Size->SetMinDesiredHeight(160.f);
    Tree.RootWidget = Size;
    auto* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_PreparationSlot"));
    Button->bIsVariable = true;
    FButtonStyle Style = Button->GetStyle();
    FSlateBrush NormalBrush;
    NormalBrush.DrawAs = ESlateBrushDrawType::Image;
    NormalBrush.ImageSize = FVector2D(160.f, 160.f);
    NormalBrush.SetResourceObject(NormalTexture);
    FSlateBrush HoverBrush = NormalBrush;
    HoverBrush.SetResourceObject(HoverTexture);
    FSlateBrush PressedBrush = HoverBrush;
    PressedBrush.TintColor = FSlateColor(FLinearColor(0.8f, 0.7f, 0.58f, 1.f));
    Style.SetNormal(NormalBrush).SetHovered(HoverBrush).SetPressed(PressedBrush);
    Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
    Button->SetStyle(Style);
    Size->AddChild(Button);

    auto* Overlay = Tree.ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Overlay_Content"));
    Button->AddChild(Overlay);
    auto* Interior = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Border_Interior"));
    Interior->bIsVariable = true;
    Interior->SetBrushColor(FLinearColor(0.34f, 0.23f, 0.12f, 0.32f));
    Interior->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* InteriorSlot = Overlay->AddChildToOverlay(Interior);
    InteriorSlot->SetPadding(FMargin(13.f));
    InteriorSlot->SetHorizontalAlignment(HAlign_Fill);
    InteriorSlot->SetVerticalAlignment(VAlign_Fill);

    auto AddText = [&Tree, Overlay](const TCHAR* Name, const TCHAR* Value, int32 FontSize,
        EHorizontalAlignment Horizontal, EVerticalAlignment Vertical, FMargin Padding)
    {
        auto* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text->bIsVariable = true;
        Text->SetText(FText::FromString(Value));
        Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.17f, 0.10f, 0.055f, 1.f)));
        FSlateFontInfo Font = Text->GetFont();
        Font.Size = FontSize;
        Text->SetFont(Font);
        Text->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* Slot = Overlay->AddChildToOverlay(Text);
        Slot->SetHorizontalAlignment(Horizontal);
        Slot->SetVerticalAlignment(Vertical);
        Slot->SetPadding(Padding);
        return Text;
    };
    AddText(TEXT("Text_SlotNumber"), TEXT("1"), 13, HAlign_Left, VAlign_Top, FMargin(17.f, 13.f, 0.f, 0.f));
    auto* Empty = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Vertical_Empty"));
    Empty->bIsVariable = true;
    Empty->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* EmptySlot = Overlay->AddChildToOverlay(Empty);
    EmptySlot->SetHorizontalAlignment(HAlign_Center);
    EmptySlot->SetVerticalAlignment(VAlign_Center);
    auto* Add = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Text_Add"));
    Add->bIsVariable = true;
    Add->SetText(FText::FromString(TEXT("+")));
    Add->SetColorAndOpacity(FSlateColor(FLinearColor(0.17f, 0.10f, 0.055f, 1.f)));
    FSlateFontInfo AddFont = Add->GetFont();
    AddFont.Size = 42;
    Add->SetFont(AddFont);
    Empty->AddChildToVerticalBox(Add)->SetHorizontalAlignment(HAlign_Center);
    auto* Label = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Text_EmptyLabel"));
    Label->bIsVariable = true;
    Label->SetText(FText::FromString(TEXT("选择交付物")));
    Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.17f, 0.10f, 0.055f, 1.f)));
    FSlateFontInfo LabelFont = Label->GetFont();
    LabelFont.Size = 17;
    Label->SetFont(LabelFont);
    Empty->AddChildToVerticalBox(Label)->SetHorizontalAlignment(HAlign_Center);

    auto* Item = Tree.ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_Item"));
    Item->bIsVariable = true;
    Item->SetVisibility(ESlateVisibility::Collapsed);
    auto* ItemSlot = Overlay->AddChildToOverlay(Item);
    ItemSlot->SetHorizontalAlignment(HAlign_Center);
    ItemSlot->SetVerticalAlignment(VAlign_Center);
    ItemSlot->SetPadding(FMargin(20.f, 16.f, 20.f, 36.f));
    auto* ItemName = AddText(TEXT("Text_ItemName"), TEXT(""), 17,
        HAlign_Center, VAlign_Bottom, FMargin(15.f, 0.f, 15.f, 18.f));
    ItemName->SetVisibility(ESlateVisibility::Collapsed);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(AssetPath, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package, BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlot: created %s"), *Filename);
    return 0;
}

int32 AddPreparationSlotRow()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    UClass* SlotClass = LoadClass<UUserWidget>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot_C"));
    if (!BP || !BP->WidgetTree || !SlotClass) return 1;
    auto* Canvas = Cast<UCanvasPanel>(BP->WidgetTree->FindWidget(TEXT("Canvas_PreparationPlaceholders")));
    if (!Canvas || Canvas->GetChildrenCount() != 1
        || !BP->WidgetTree->FindWidget(TEXT("Text_LabelPreparation"))
        || BP->WidgetTree->FindWidget(TEXT("Box_PreparationSlots")))
    {
        UE_LOG(LogTemp, Error, TEXT("PreparationSlotRow: unexpected or already modified hierarchy; refusing overwrite"));
        return 1;
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(
        BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotRow_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_CommissionDispatch.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;

    BP->Modify();
    BP->WidgetTree->Modify();
    auto* Row = BP->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Box_PreparationSlots"));
    Row->bIsVariable = true;
    BP->OnVariableAdded(Row->GetFName());
    auto* RowSlot = Canvas->AddChildToCanvas(Row);
    RowSlot->SetPosition(FVector2D(910.f, 640.f));
    RowSlot->SetSize(FVector2D(600.f, 180.f));
    RowSlot->SetZOrder(5);
    for (int32 I = 0; I < 3; ++I)
    {
        const FName ChildName(*FString::Printf(TEXT("PreparationSlot_%d"), I + 1));
        auto* Child = BP->WidgetTree->ConstructWidget<UUserWidget>(SlotClass, ChildName);
        if (!Child) return 1;
        BP->OnVariableAdded(Child->GetFName());
        auto* ChildSlot = Row->AddChildToHorizontalBox(Child);
        ChildSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ChildSlot->SetPadding(FMargin(8.f, 0.f));
        ChildSlot->SetHorizontalAlignment(HAlign_Fill);
        ChildSlot->SetVerticalAlignment(VAlign_Fill);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlotRow: saved %s; backup=%s"), *Filename, *Backup);
    return 0;
}

int32 AddPreparationSlotTransition()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree || BP->ParentClass != UUserWidget::StaticClass()) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Layers = Cast<UCanvasPanel>(Tree.FindWidget(TEXT("Canvas_SlotLayers")));
    auto* Button = Cast<UButton>(Tree.FindWidget(TEXT("Button_PreparationSlot")));
    if (!Layers || !Button || Tree.FindWidget(TEXT("Image_HoverFrame"))) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotTransition_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    Tree.Modify();
    auto* HoverFrame = Tree.ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_HoverFrame"));
    HoverFrame->bIsVariable = true;
    BP->OnVariableAdded(HoverFrame->GetFName());
    HoverFrame->SetBrush(Button->GetStyle().Hovered);
    HoverFrame->SetRenderOpacity(0.f);
    HoverFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* FrameSlot = Layers->AddChildToCanvas(HoverFrame);
    FrameSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    FrameSlot->SetOffsets(FMargin(0.f));
    FrameSlot->SetZOrder(2);
    FButtonStyle Style = Button->GetStyle();
    Style.SetHovered(Style.Normal).SetPressed(Style.Normal);
    Button->SetStyle(Style);
    BP->ParentClass = UPreparationSlotWidgetBase::StaticClass();
    FBlueprintEditorUtils::RefreshAllNodes(BP);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlotTransition: saved %s; backup=%s"), *Filename, *Backup);
    return 0;
}

int32 RepairPreparationSlotHitTarget()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    auto* Frame = BP && BP->WidgetTree
        ? Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_DecorPreparationFrame"))) : nullptr;
    if (!Frame || !Frame->GetParent()
        || Frame->GetParent()->GetFName() != TEXT("Canvas_Decorations_Foreground")) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(
        BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotHitTarget_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_CommissionDispatch.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    Frame->Modify();
    // Transparent pixels in this foreground decoration must not occlude the three buttons.
    Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlotHitTarget: saved %s; backup=%s"), *Filename, *Backup);
    return 0;
}

int32 RepairPreparationSlotLayers()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Root = Cast<USizeBox>(Tree.RootWidget);
    auto* Button = Cast<UButton>(Tree.FindWidget(TEXT("Button_PreparationSlot")));
    auto* Content = Cast<UOverlay>(Tree.FindWidget(TEXT("Overlay_Content")));
    auto* Interior = Cast<UBorder>(Tree.FindWidget(TEXT("Border_Interior")));
    auto* Item = Cast<UImage>(Tree.FindWidget(TEXT("Image_Item")));
    auto* ItemName = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_ItemName")));
    if (!Root || !Button || !Content || !Interior || !Item || !ItemName
        || Root->GetContent() != Button || Button->GetContent() != Content
        || Interior->GetParent() != Content || Tree.FindWidget(TEXT("Canvas_SlotLayers")))
    {
        UE_LOG(LogTemp, Error, TEXT("PreparationSlotLayers: unexpected hierarchy; refusing mutation"));
        return 1;
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(
        BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotLayers_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    Tree.Modify();
    Content->RemoveChild(Interior);
    Root->RemoveChild(Button);
    auto* Layers = Tree.ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_SlotLayers"));
    BP->OnVariableAdded(Layers->GetFName());
    Root->AddChild(Layers);
    auto* InteriorSlot = Layers->AddChildToCanvas(Interior);
    // The frame texture's inner line is at approximately 11% of its source size.
    // Proportional anchors keep the tint inside that line at any parent size.
    InteriorSlot->SetAnchors(FAnchors(0.11f, 0.11f, 0.89f, 0.89f));
    InteriorSlot->SetOffsets(FMargin(0.f));
    InteriorSlot->SetZOrder(0);
    auto* ButtonSlot = Layers->AddChildToCanvas(Button);
    ButtonSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    ButtonSlot->SetOffsets(FMargin(0.f));
    ButtonSlot->SetZOrder(1);
    // Designing ignores runtime Visibility. Hide the unassigned image in both modes.
    Item->SetVisibility(ESlateVisibility::Collapsed);
    Item->bHiddenInDesigner = true;
    ItemName->SetVisibility(ESlateVisibility::Collapsed);
    ItemName->bHiddenInDesigner = true;
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlotLayers: saved %s; backup=%s"), *Filename, *Backup);
    return 0;
}

int32 RepairPreparationSlotVisual()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    auto* DispatchBP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    if (!BP || !BP->WidgetTree || !DispatchBP || !DispatchBP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Button = Cast<UButton>(Tree.FindWidget(TEXT("Button_PreparationSlot")));
    auto* ContentSlot = Button ? Cast<UButtonSlot>(Button->GetContentSlot()) : nullptr;
    auto* Interior = Cast<UBorder>(Tree.FindWidget(TEXT("Border_Interior")));
    auto* Empty = Cast<UVerticalBox>(Tree.FindWidget(TEXT("Vertical_Empty")));
    auto* AddText = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_Add")));
    auto* Label = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_EmptyLabel")));
    auto* Number = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_SlotNumber")));
    auto* ItemName = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_ItemName")));
    auto* DossierText = Cast<UTextBlock>(DispatchBP->WidgetTree->FindWidget(TEXT("Text_SpecialRequirements")));
    if (!ContentSlot || !Interior || !Empty || !AddText || !Label || !Number || !ItemName
        || !DossierText || !DossierText->GetFont().FontObject
        || Empty->GetChildrenCount() != 2 || Empty->GetChildAt(0) != AddText
        || Empty->GetChildAt(1) != Label || Tree.FindWidget(TEXT("Overlay_Add")))
    {
        UE_LOG(LogTemp, Error, TEXT("PreparationSlotVisual: unexpected hierarchy; refusing mutation"));
        return 1;
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(
        BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotVisual_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;

    BP->Modify();
    Tree.Modify();
    ContentSlot->SetHorizontalAlignment(HAlign_Fill);
    ContentSlot->SetVerticalAlignment(VAlign_Fill);
    Interior->SetBrush(FSlateColorBrush(FLinearColor::White));
    Interior->SetBrushColor(FLinearColor(0.28f, 0.16f, 0.08f, 0.52f));
    Interior->SetPadding(FMargin(0.f));

    const FName AddTextName = AddText->GetFName();
    if (!Tree.RemoveWidget(AddText)) return 1;
    AddText->Rename(nullptr, GetTransientPackage());
    BP->OnVariableRemoved(AddTextName);
    auto AddWidget = [BP, &Tree](auto* Widget)
    {
        BP->OnVariableAdded(Widget->GetFName());
        Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Widget;
    };
    auto* GraphicSize = AddWidget(Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_AddGraphic")));
    GraphicSize->SetWidthOverride(38.f);
    GraphicSize->SetHeightOverride(38.f);
    auto* GraphicSlot = Cast<UVerticalBoxSlot>(Empty->InsertChildAt(0, GraphicSize));
    if (!GraphicSlot) return 1;
    GraphicSlot->SetHorizontalAlignment(HAlign_Center);
    GraphicSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
    auto* Cross = AddWidget(Tree.ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Overlay_Add")));
    GraphicSize->AddChild(Cross);
    const FLinearColor Ink(0.10f, 0.055f, 0.025f, 1.f);
    auto AddStroke = [BP, &Tree, Cross, Ink](const TCHAR* SizeName, const TCHAR* BorderName, float Width, float Height)
    {
        auto* StrokeSize = Tree.ConstructWidget<USizeBox>(USizeBox::StaticClass(), SizeName);
        BP->OnVariableAdded(StrokeSize->GetFName());
        StrokeSize->SetWidthOverride(Width);
        StrokeSize->SetHeightOverride(Height);
        StrokeSize->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* Stroke = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), BorderName);
        BP->OnVariableAdded(Stroke->GetFName());
        Stroke->SetBrush(FSlateColorBrush(FLinearColor::White));
        Stroke->SetBrushColor(Ink);
        Stroke->SetPadding(FMargin(0.f));
        Stroke->SetVisibility(ESlateVisibility::HitTestInvisible);
        StrokeSize->AddChild(Stroke);
        auto* Slot = Cross->AddChildToOverlay(StrokeSize);
        Slot->SetHorizontalAlignment(HAlign_Center);
        Slot->SetVerticalAlignment(VAlign_Center);
    };
    AddStroke(TEXT("Size_AddHorizontal"), TEXT("Border_AddHorizontal"), 34.f, 3.f);
    AddStroke(TEXT("Size_AddVertical"), TEXT("Border_AddVertical"), 3.f, 34.f);

    const FSlateFontInfo BodyFont = DossierText->GetFont();
    auto SetInkText = [&BodyFont, &Ink](UTextBlock* Text, int32 Size)
    {
        FSlateFontInfo Font = BodyFont;
        Font.Size = Size;
        Text->SetFont(Font);
        Text->SetColorAndOpacity(FSlateColor(Ink));
    };
    SetInkText(Label, 19);
    SetInkText(Number, 14);
    SetInkText(ItemName, 19);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlotVisual: saved %s; backup=%s"), *Filename, *Backup);
    return 0;
}
}

int32 OrganizeCommissionDispatchBlueprint();
int32 SplitCommissionDispatchPages();
int32 ImprovePreparationColumnDividers();
int32 ArrangeDispatchInProgressLayout(bool bInspectOnly);
int32 SquareDispatchCarriedItemSlots();
int32 AddCarriedEmptyPatterns();
int32 OrganizeInProgressBindings();
int32 ArrangeCompletedPage();
int32 AlignCompletedPage();
int32 ReplaceDispatchStamps();
int32 AddProgressStampEstimate();
int32 AddObservationEmptyDecoration();
int32 AuditDecoratedDispatchPages();
int32 TunePreparationBannerInk();
int32 AddAwaitingReportStamp();
int32 AuditNotebookMetaLayout();
int32 RestoreNotebookCornerImage();
int32 AuditNotebookReadingSpace();
int32 MigrateLegacyQuestArt(bool bApply);
int32 AuthorNotebookNPCAssociations();
int32 ScaleNPCPortraits();
int32 MoveVerticalInkBehindPageText();
int32 ApplyNotebookReadingSpace();
int32 SplitNotebookMetaFields();
int32 TuneDispatchDescriptionLayout();
int32 AddNotebookOrnaments();
int32 AuditNotebookOrnamentLayout();
int32 OrganizeDecoratedDispatchPages();
int32 CleanupDispatchDataWidgets();
int32 AuditExistingDispatchData();
int32 ImportDispatchReferenceAssets();
int32 ScaleCarriedEmptyPatterns(float PatternScale);
int32 AuthorRelatedObservationRow();
int32 TuneRelatedObservationRow();
int32 CompactRelatedObservationRow();
int32 ArrangeReferenceObservationRows();
int32 ShortenObservationDividers();
int32 InstallObservationScrollbar();
int32 PreviewRelatedObservationRow();
int32 InstallPreparationRemoveButton();
int32 AuthorPreparationPrintedCard();
int32 TunePreparationPrintedCard();
int32 EnhancePreparationSlotCorners();
int32 ExposePreparationSlotDesignerFrame();
int32 UseOriginalPreparationOrnament();
int32 ArrangeOriginalPreparationGrid();
int32 TuneOriginalPreparationGrid();
int32 SetPreparationSlotDesignerPreview();
int32 SquarePreparationSlotGrid();
int32 RefineCompactPreparationGrid();
int32 TightenPreparationSlotGrid();
int32 InstallPlainPreparationCard();
int32 InstallAgedPreparationCard();
int32 InstallWeatheredPreparationCard();
int32 InstallUserClipPreparationCard();

int32 UCommissionCardEffectsCommandlet::Main(const FString& Params)
{
    if (FParse::Param(*Params, TEXT("MoveVerticalInkBehindPageText"))) return MoveVerticalInkBehindPageText();
    if (FParse::Param(*Params, TEXT("AuthorNotebookNPCAssociations"))) return AuthorNotebookNPCAssociations();
    if (FParse::Param(*Params, TEXT("ScaleNPCPortraits"))) return ScaleNPCPortraits();
    if (FParse::Param(*Params, TEXT("AuditLegacyQuestArt"))) return MigrateLegacyQuestArt(false);
    if (FParse::Param(*Params, TEXT("MigrateLegacyQuestArt"))) return MigrateLegacyQuestArt(true);
    if (FParse::Param(*Params, TEXT("AuthorObservationRow"))) return AuthorRelatedObservationRow();
    if (FParse::Param(*Params, TEXT("TuneObservationRow"))) return TuneRelatedObservationRow();
    if (FParse::Param(*Params, TEXT("CompactObservationRows"))) return CompactRelatedObservationRow();
    if (FParse::Param(*Params, TEXT("ArrangeReferenceObservationRows"))) return ArrangeReferenceObservationRows();
    if (FParse::Param(*Params, TEXT("ShortenObservationDividers"))) return ShortenObservationDividers();
    if (FParse::Param(*Params, TEXT("InstallObservationScrollbar"))) return InstallObservationScrollbar();
    if (FParse::Param(*Params, TEXT("PreviewObservationRow"))) return PreviewRelatedObservationRow();
    if (FParse::Param(*Params, TEXT("SquareCarriedItemSlots"))) return SquareDispatchCarriedItemSlots();
    if (FParse::Param(*Params, TEXT("AddCarriedEmptyPatterns"))) return AddCarriedEmptyPatterns();
    if (FParse::Param(*Params, TEXT("OrganizeInProgressBindings"))) return OrganizeInProgressBindings();
    if (FParse::Param(*Params, TEXT("ArrangeCompletedPage"))) return ArrangeCompletedPage();
    if (FParse::Param(*Params, TEXT("AlignCompletedPage"))) return AlignCompletedPage();
    if (FParse::Param(*Params, TEXT("ReplaceDispatchStamps"))) return ReplaceDispatchStamps();
    if (FParse::Param(*Params, TEXT("AddProgressStampEstimate"))) return AddProgressStampEstimate();
    if (FParse::Param(*Params, TEXT("AddObservationEmptyDecoration"))) return AddObservationEmptyDecoration();
    if (FParse::Param(*Params, TEXT("AuditDecoratedPages"))) return AuditDecoratedDispatchPages();
    if (FParse::Param(*Params, TEXT("TunePreparationBannerInk"))) return TunePreparationBannerInk();
    if (FParse::Param(*Params, TEXT("AddAwaitingReportStamp"))) return AddAwaitingReportStamp();
    if (FParse::Param(*Params, TEXT("AuditNotebookMetaLayout"))) return AuditNotebookMetaLayout();
    if (FParse::Param(*Params, TEXT("RestoreNotebookCornerImage"))) return RestoreNotebookCornerImage();
    if (FParse::Param(*Params, TEXT("AuditNotebookReadingSpace"))) return AuditNotebookReadingSpace();
    if (FParse::Param(*Params, TEXT("ApplyNotebookReadingSpace"))) return ApplyNotebookReadingSpace();
    if (FParse::Param(*Params, TEXT("SplitNotebookMetaFields"))) return SplitNotebookMetaFields();
    if (FParse::Param(*Params, TEXT("TuneDispatchDescriptionLayout"))) return TuneDispatchDescriptionLayout();
    if (FParse::Param(*Params, TEXT("AddNotebookOrnaments"))) return AddNotebookOrnaments();
    if (FParse::Param(*Params, TEXT("AuditNotebookOrnamentLayout"))) return AuditNotebookOrnamentLayout();
    if (FParse::Param(*Params, TEXT("OrganizeDecoratedPages"))) return OrganizeDecoratedDispatchPages();
    if (FParse::Param(*Params, TEXT("CleanupDispatchDataWidgets"))) return CleanupDispatchDataWidgets();
    if (FParse::Param(*Params, TEXT("AuditExistingDispatchData"))) return AuditExistingDispatchData();
    if (FParse::Param(*Params, TEXT("ImportDispatchReferenceAssets"))) return ImportDispatchReferenceAssets();
    if (FParse::Param(*Params, TEXT("ScaleCarriedEmptyPatterns")))
    {
        float PatternScale=1.5f;
        FParse::Value(*Params,TEXT("PatternScale="),PatternScale);
        return ScaleCarriedEmptyPatterns(PatternScale);
    }
    if (FParse::Param(*Params, TEXT("InspectInProgressLayout"))) return ArrangeDispatchInProgressLayout(true);
    if (FParse::Param(*Params, TEXT("ArrangeInProgressLayout"))) return ArrangeDispatchInProgressLayout(false);
    if (FParse::Param(*Params, TEXT("ImprovePreparationColumnDividers"))) return ImprovePreparationColumnDividers();
    if (FParse::Param(*Params, TEXT("SplitDispatchPages"))) return SplitCommissionDispatchPages();
    if (FParse::Param(*Params, TEXT("InstallPreparationRemoveButton"))) return InstallPreparationRemoveButton();
    if (FParse::Param(*Params, TEXT("UseSharedPreparationDividers"))) return UseSharedPreparationDividers();
    if (FParse::Param(*Params, TEXT("InstallUserClipPreparationCard"))) return InstallUserClipPreparationCard();
    if (FParse::Param(*Params, TEXT("InstallWeatheredPreparationCard"))) return InstallWeatheredPreparationCard();
    if (FParse::Param(*Params, TEXT("InstallAgedPreparationCard"))) return InstallAgedPreparationCard();
    if (FParse::Param(*Params, TEXT("InstallPlainPreparationCard"))) return InstallPlainPreparationCard();
    if (FParse::Param(*Params, TEXT("TightenPreparationSlotGrid"))) return TightenPreparationSlotGrid();
    if (FParse::Param(*Params, TEXT("RefineCompactPreparationGrid"))) return RefineCompactPreparationGrid();
    if (FParse::Param(*Params, TEXT("SetPreparationSlotDesignerPreview"))) return SetPreparationSlotDesignerPreview();
    if (FParse::Param(*Params, TEXT("SquarePreparationSlotGrid"))) return SquarePreparationSlotGrid();
    if (FParse::Param(*Params, TEXT("AuthorPreparationPrintedCard"))) return AuthorPreparationPrintedCard();
    if (FParse::Param(*Params, TEXT("TunePreparationPrintedCard"))) return TunePreparationPrintedCard();
    if (FParse::Param(*Params, TEXT("EnhancePreparationSlotCorners"))) return EnhancePreparationSlotCorners();
    if (FParse::Param(*Params, TEXT("ExposePreparationSlotDesignerFrame"))) return ExposePreparationSlotDesignerFrame();
    if (FParse::Param(*Params, TEXT("UseOriginalPreparationOrnament"))) return UseOriginalPreparationOrnament();
    if (FParse::Param(*Params, TEXT("ArrangeOriginalPreparationGrid"))) return ArrangeOriginalPreparationGrid();
    if (FParse::Param(*Params, TEXT("TuneOriginalPreparationGrid"))) return TuneOriginalPreparationGrid();
    if (FParse::Param(*Params, TEXT("CreatePreparationSlot"))) return CreatePreparationSlotBlueprint();
    if (FParse::Param(*Params, TEXT("AddPreparationSlotRow"))) return AddPreparationSlotRow();
    if (FParse::Param(*Params, TEXT("RepairPreparationSlotVisual"))) return RepairPreparationSlotVisual();
    if (FParse::Param(*Params, TEXT("RepairPreparationSlotLayers"))) return RepairPreparationSlotLayers();
    if (FParse::Param(*Params, TEXT("RepairPreparationSlotHitTarget"))) return RepairPreparationSlotHitTarget();
    if (FParse::Param(*Params, TEXT("AddPreparationSlotTransition"))) return AddPreparationSlotTransition();
    if (FParse::Param(*Params, TEXT("OrganizeDispatch"))) return OrganizeCommissionDispatchBlueprint();
    if (FParse::Param(*Params, TEXT("InspectDispatch")) || FParse::Param(*Params, TEXT("InspectCompletedLayout")))
    {
        auto* DispatchBP = LoadObject<UWidgetBlueprint>(nullptr, FParse::Param(*Params, TEXT("InspectCompletedLayout"))
            ? TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed")
            : TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
        if (!DispatchBP || !DispatchBP->WidgetTree) return 1;
        UE_LOG(LogTemp, Display, TEXT("DispatchInspect Parent=%s Animations=%d"), *GetPathNameSafe(DispatchBP->ParentClass), DispatchBP->Animations.Num());
        DispatchBP->WidgetTree->ForEachWidget([](UWidget* W)
        {
            auto* Image = Cast<UImage>(W);
            auto* Text = Cast<UTextBlock>(W);
            auto* Slot = Cast<UCanvasPanelSlot>(W->Slot);
            UE_LOG(LogTemp, Display, TEXT("DispatchInspect %s type=%s parent=%s text=[%s] brush=%s pos=%s size=%s z=%d"),
                *W->GetName(), *W->GetClass()->GetName(), *GetNameSafe(W->GetParent()),
                Text ? *Text->GetText().ToString().Replace(TEXT("\n"), TEXT(" / ")) : TEXT(""),
                Image ? *GetPathNameSafe(Image->GetBrush().GetResourceObject()) : TEXT("-"),
                Slot ? *Slot->GetPosition().ToString() : TEXT("-"), Slot ? *Slot->GetSize().ToString() : TEXT("-"), Slot ? Slot->GetZOrder() : 0);
        });
        return 0;
    }
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard"));
    if (!BP || !BP->WidgetTree) return 1;
    BP->WidgetTree->ForEachWidget([](UWidget* W)
    {
        auto* Image = Cast<UImage>(W);
        UE_LOG(LogTemp, Display, TEXT("CardEffects Widget %s class=%s parent=%s brush=%s opacity=%g"),
            *W->GetName(), *W->GetClass()->GetName(), *GetNameSafe(W->GetParent()),
            Image ? *GetPathNameSafe(Image->GetBrush().GetResourceObject()) : TEXT("-"), W->GetRenderOpacity());
    });
    UWidgetAnimation* Hover = nullptr;
    UWidgetAnimation* Dim = nullptr;
    for (UWidgetAnimation* Anim : BP->Animations)
    {
        UE_LOG(LogTemp, Display, TEXT("CardEffects Animation %s duration=%g"), *Anim->GetName(), Anim->GetEndTime());
        for (const auto& B : Anim->AnimationBindings)
            UE_LOG(LogTemp, Display, TEXT("CardEffects Binding %s root=%d"), *B.WidgetName.ToString(), B.bIsRootWidget);
        if (Anim->GetFName() == TEXT("Anim_Hover")) Hover = Anim;
        if (Anim->GetFName() == TEXT("Anim_Dim")) Dim = Anim;
    }
    if (FParse::Param(*Params, TEXT("RepairDimBinding")))
    {
        if (!Dim || !Dim->MovieScene) return 1;
        const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
        const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("DimBinding_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_CommissionCard.uasset");
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
        if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
        BP->Modify();
        Dim->MovieScene->Rename(TEXT("Anim_Dim"), Dim, REN_DontCreateRedirectors);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status == BS_Error) return 1;
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args) ? 0 : 1;
    }
    if (FParse::Param(*Params, TEXT("Probe")))
    {
        auto* Card = NewObject<UCommissionCardWidgetBase>(GetTransientPackage(), BP->GeneratedClass);
        Card->Initialize();
        Card->TakeWidget();
        auto* Property = FindFProperty<FObjectPropertyBase>(Card->GetClass(), TEXT("Anim_Dim"));
        auto* Bound = Property ? Cast<UWidgetAnimation>(Property->GetObjectPropertyValue_InContainer(Card)) : nullptr;
        UE_LOG(LogTemp, Display, TEXT("CardEffects PROBE bound=%s initial=%s"), *GetNameSafe(Bound), *Card->GetColorAndOpacity().ToString());
        if (!Bound) return 1;
        Card->SetCardDimmed(true);
        Card->FlushAnimations();
        Card->SetAnimationCurrentTime(Bound, .15f);
        Card->FlushAnimations();
        UE_LOG(LogTemp, Display, TEXT("CardEffects PROBE dimmed=%d color=%s"), Card->bIsDimmed, *Card->GetColorAndOpacity().ToString());
        Card->PlayAnimation(Bound, .15f);
        Card->FlushAnimations();
        UE_LOG(LogTemp, Display, TEXT("CardEffects PROBE explicitPlayback=%s"), *Card->GetColorAndOpacity().ToString());
        const bool bApplied = Card->GetColorAndOpacity().R < .8f;
        Card->StopAllAnimations();
        return bApplied ? 0 : 1;
    }
    if (FParse::Param(*Params, TEXT("Verify")))
    {
        bool bValid = Hover && Dim;
        bool bShadowOpacity = false, bShadowTransform = false, bDimColor = false;
        if (Hover) for (const auto& B : Hover->AnimationBindings)
        {
            if (B.WidgetName != TEXT("Image_Shadow")) continue;
            bShadowOpacity = Hover->MovieScene->FindTrack<UMovieSceneFloatTrack>(B.AnimationGuid, TEXT("RenderOpacity")) != nullptr;
            bShadowTransform = Hover->MovieScene->FindTrack<UMovieScene2DTransformTrack>(B.AnimationGuid, TEXT("RenderTransform")) != nullptr;
        }
        if (Dim) for (const auto& B : Dim->AnimationBindings)
        {
            if (!B.bIsRootWidget) continue;
            auto* Track = Dim->MovieScene->FindTrack<UMovieSceneColorTrack>(B.AnimationGuid, TEXT("ColorAndOpacity"));
            if (!Track || Track->GetAllSections().Num() != 1) continue;
            auto* Section = Cast<UMovieSceneColorSection>(Track->GetAllSections()[0]);
            if (!Section) continue;
            float Start = 0, End = 0, Alpha = 0;
            Section->GetRedChannel().Evaluate(FFrameTime(0), Start);
            Section->GetRedChannel().Evaluate(Dim->MovieScene->GetTickResolution().AsFrameTime(0.15), End);
            Section->GetAlphaChannel().Evaluate(FFrameTime(0), Alpha);
            bDimColor = FMath::IsNearlyEqual(Start, 1.f) && FMath::IsNearlyEqual(End, .65f) && FMath::IsNearlyEqual(Alpha, 1.f);
        }
        bValid &= bShadowOpacity && bShadowTransform && bDimColor;
        UE_LOG(LogTemp, Display, TEXT("CardEffects VERIFY %s shadowOpacity=%d shadowTransform=%d dimRGB=%d"), bValid ? TEXT("PASS") : TEXT("FAIL"), bShadowOpacity, bShadowTransform, bDimColor);
        return bValid ? 0 : 1;
    }
    // Inspection is read-only and is the default.
    if (!FParse::Param(*Params, TEXT("Apply"))) return 0;
    auto* Shadow = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Shadow")));
    if (!Hover || !Shadow || !Shadow->GetBrush().GetResourceObject() || Dim)
    {
        UE_LOG(LogTemp, Error, TEXT("CardEffects requires existing hover and textured shadow, and no preexisting Anim_Dim; refusing overwrite"));
        return 1;
    }
    for (const auto& B : Hover->AnimationBindings)
        if (B.WidgetName == Shadow->GetFName()) return 1; // Preserve any hand-authored shadow tracks.

    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("CardEffects_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_CommissionCard.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    Hover->Modify();
    Hover->MovieScene->Modify();
    const FFrameNumber HoverEnd = Hover->MovieScene->GetTickResolution().AsFrameNumber(Hover->GetEndTime());
    auto Keys = [](FMovieSceneFloatChannel& C, float Start, float End, FFrameNumber EndFrame)
    {
        C.SetDefault(Start);
        C.AddCubicKey(FFrameNumber(0), Start);
        C.AddCubicKey(EndFrame, End);
        C.AutoSetTangents();
    };
    const FGuid ShadowID = Hover->MovieScene->AddPossessable(Shadow->GetName(), Shadow->GetClass());
    FWidgetAnimationBinding ShadowBinding;
    ShadowBinding.WidgetName = Shadow->GetFName();
    ShadowBinding.AnimationGuid = ShadowID;
    Hover->AnimationBindings.Add(ShadowBinding);
    auto* OpacityTrack = Hover->MovieScene->AddTrack<UMovieSceneFloatTrack>(ShadowID);
    OpacityTrack->SetPropertyNameAndPath(TEXT("RenderOpacity"), TEXT("RenderOpacity"));
    auto* Opacity = CastChecked<UMovieSceneFloatSection>(OpacityTrack->CreateNewSection());
    OpacityTrack->AddSection(*Opacity);
    Opacity->SetRange(TRange<FFrameNumber>::All());
    Opacity->EvalOptions.CompletionMode = EMovieSceneCompletionMode::KeepState;
    Keys(Opacity->GetChannel(), .2f, .45f, HoverEnd);

    auto* TransformTrack = Hover->MovieScene->AddTrack<UMovieScene2DTransformTrack>(ShadowID);
    TransformTrack->SetPropertyNameAndPath(TEXT("RenderTransform"), TEXT("RenderTransform"));
    auto* Transform = CastChecked<UMovieScene2DTransformSection>(TransformTrack->CreateNewSection());
    TransformTrack->AddSection(*Transform);
    Transform->SetRange(TRange<FFrameNumber>::All());
    Transform->EvalOptions.CompletionMode = EMovieSceneCompletionMode::KeepState;
    Transform->SetMask(FMovieScene2DTransformMask(EMovieScene2DTransformChannel::TranslationY | EMovieScene2DTransformChannel::Scale));
    FWidgetTransform Base = Shadow->GetRenderTransform();
    Keys(Transform->Translation[1], Base.Translation.Y + 6.f, Base.Translation.Y + 20.f, HoverEnd);
    Keys(Transform->Scale[0], Base.Scale.X, Base.Scale.X * 1.05f, HoverEnd);
    Keys(Transform->Scale[1], Base.Scale.Y, Base.Scale.Y * 1.05f, HoverEnd);
    Shadow->Modify();
    Base.Translation.Y += 6.f;
    Shadow->SetRenderTransform(Base);
    Shadow->SetRenderOpacity(.2f);
    Shadow->SetVisibility(ESlateVisibility::HitTestInvisible);

    Dim = NewObject<UWidgetAnimation>(BP, TEXT("Anim_Dim"), RF_Transactional);
    Dim->SetDisplayLabel(TEXT("Anim_Dim"));
    Dim->MovieScene = NewObject<UMovieScene>(Dim, TEXT("Anim_Dim"), RF_Transactional);
    Dim->MovieScene->SetTickResolutionDirectly(FFrameRate(24000, 1));
    Dim->MovieScene->SetDisplayRate(FFrameRate(30, 1));
    const FFrameNumber DimEnd(3600);
    Dim->MovieScene->SetPlaybackRange(0, DimEnd.Value);
    const FGuid RootID = Dim->MovieScene->AddPossessable(BP->GetName(), UUserWidget::StaticClass());
    FWidgetAnimationBinding RootBinding;
    RootBinding.WidgetName = BP->GetFName();
    RootBinding.bIsRootWidget = true;
    RootBinding.AnimationGuid = RootID;
    Dim->AnimationBindings.Add(RootBinding);
    auto* ColorTrack = Dim->MovieScene->AddTrack<UMovieSceneColorTrack>(RootID);
    ColorTrack->SetPropertyNameAndPath(TEXT("ColorAndOpacity"), TEXT("ColorAndOpacity"));
    auto* Color = CastChecked<UMovieSceneColorSection>(ColorTrack->CreateNewSection());
    ColorTrack->AddSection(*Color);
    Color->SetRange(TRange<FFrameNumber>::All());
    Color->EvalOptions.CompletionMode = EMovieSceneCompletionMode::KeepState;
    Keys(Color->GetRedChannel(), 1.f, .65f, DimEnd);
    Keys(Color->GetGreenChannel(), 1.f, .65f, DimEnd);
    Keys(Color->GetBlueChannel(), 1.f, .65f, DimEnd);
    Color->GetAlphaChannel().SetDefault(1.f);
    BP->Animations.Add(Dim);
    BP->OnVariableAdded(Dim->GetFName());
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    Args.SaveFlags = SAVE_NoError;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("CardEffects SAVED; backup=%s"), *Backup);
    return 0;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionCardDimPlaybackTest,
    "Dispatch.Widget.CommissionSelection.DimPlayback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionCardDimPlaybackTest::RunTest(const FString& Parameters)
{
    auto* Probe = NewObject<UCommissionCardEffectsCommandlet>();
    return TestEqual(TEXT("Dim animation changes actual runtime RGB"), Probe->Main(TEXT("-Probe")), 0);
}
#endif
