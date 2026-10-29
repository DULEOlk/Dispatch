#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ScaleBox.h"
#include "Factories/TextureFactory.h"
#include "Engine/Texture2D.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

// Explicit one-time authoring entry: no runtime asset mutation.
int32 ImprovePreparationColumnDividers()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    auto* Divider = BP && BP->WidgetTree ? Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_ColumnDivider"))) : nullptr;
    auto* Slot = Divider ? Cast<UCanvasPanelSlot>(Divider->Slot) : nullptr;
    auto* PrepBP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation.WBP_DispatchPage_Preparation"));
    auto* Row = PrepBP && PrepBP->WidgetTree ? Cast<UHorizontalBox>(PrepBP->WidgetTree->FindWidget(TEXT("Box_PreparationSlots"))) : nullptr;
    auto* RowSlot = Row ? Cast<UCanvasPanelSlot>(Row->Slot) : nullptr;
    auto* Canvas = Row ? Cast<UCanvasPanel>(Row->GetParent()) : nullptr;
    if (!Slot || !RowSlot || !Canvas || Row->GetChildrenCount() != 3) return 1;
    const FString File = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString PrepFile = FPackageName::LongPackageNameToFilename(PrepBP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationDivider_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup, true);
    if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_PreparationSlot.uasset")), *File, false) != COPY_OK
        || IFileManager::Get().Copy(*(Backup / TEXT("WBP_DispatchPage_Preparation.uasset")), *PrepFile, false) != COPY_OK) return 1;
    BP->Modify();
    PrepBP->Modify();
    // Keep the original ink/UV and endpoints; give the fine source stroke enough screen pixels.
    const FMargin Old = Slot->GetOffsets();
    const float Center = Old.Left + Old.Right * .5f;
    Slot->SetOffsets(FMargin(Center - 2.f, Old.Top, 4.f, Old.Bottom));
    Divider->SetBrushColor(FLinearColor(1.f,1.f,1.f,.9f));
    // Right rules belong to the three slots; one left outside rule belongs to the row.
    auto* Left = Cast<UBorder>(PrepBP->WidgetTree->FindWidget(TEXT("Border_PreparationLeftEdge")));
    if (!Left)
    {
        Left = PrepBP->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Border_PreparationLeftEdge"));
        PrepBP->OnVariableAdded(Left->GetFName());
        Canvas->AddChildToCanvas(Left);
    }
    if (Left->GetParent() != Canvas) return 1;
    Left->SetBrush(Divider->Background);
    Left->SetBrushColor(Divider->GetBrushColor());
    Left->SetPadding(FMargin(0.f));
    Left->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* LeftSlot = CastChecked<UCanvasPanelSlot>(Left->Slot);
    const float RowHeight = RowSlot->GetSize().Y;
    const float Top = RowSlot->GetPosition().Y + RowHeight * Slot->GetAnchors().Minimum.Y + Old.Top;
    const float Bottom = RowSlot->GetPosition().Y + RowHeight * Slot->GetAnchors().Maximum.Y - Old.Bottom;
    LeftSlot->SetPosition(FVector2D(RowSlot->GetPosition().X + Center - 2.f, Top));
    LeftSlot->SetSize(FVector2D(4.f, Bottom - Top));
    LeftSlot->SetZOrder(RowSlot->GetZOrder() + 1);
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(PrepBP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    FKismetEditorUtilities::CompileBlueprint(PrepBP);
    if (BP->Status == BS_Error || PrepBP->Status == BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *File, Args)
        || !UPackage::SavePackage(PrepBP->GetOutermost(), PrepBP, *PrepFile, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationDivider: SAVED four boundaries 4px/.90; original texture/endpoints retained; backup=%s"), *Backup);
    return 0;
}

int32 AuthorPreparationPrintedCard()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Layers = Cast<UCanvasPanel>(Tree.FindWidget(TEXT("Canvas_SlotLayers")));
    auto* Button = Cast<UButton>(Tree.FindWidget(TEXT("Button_PreparationSlot")));
    auto* Interior = Cast<UBorder>(Tree.FindWidget(TEXT("Border_Interior")));
    auto* Item = Cast<UImage>(Tree.FindWidget(TEXT("Image_Item")));
    auto* ItemName = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_ItemName")));
    auto* Number = Cast<UTextBlock>(Tree.FindWidget(TEXT("Text_SlotNumber")));
    if (!Layers || !Button || !Interior || !Item || !ItemName || !Number
        || Tree.FindWidget(TEXT("Image_Registration")))
    {
        UE_LOG(LogTemp, Error, TEXT("PrintedCard: unexpected/already authored hierarchy; no changes"));
        return 1;
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationPrintedCard_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    auto Texture = [&SaveArgs](const TCHAR* Name, bool bGlow = false) -> UTexture2D*
    {
        const FString PackageName = FString(TEXT("/Game/UI/Commission/PreparationSlot/PrintedCard/")) + Name;
        if (auto* Existing = LoadObject<UTexture2D>(nullptr, *(PackageName + TEXT(".") + Name))) return Existing;
        auto* Package = CreatePackage(*PackageName);
        UTexture2D* Result = nullptr;
        if (bGlow)
        {
            constexpr int32 Side = 256;
            TArray<FColor> Pixels;
            Pixels.SetNumUninitialized(Side * Side);
            for (int32 Y = 0; Y < Side; ++Y)
                for (int32 X = 0; X < Side; ++X)
                {
                    const float DX = (X + .5f - Side * .5f) / (Side * .5f);
                    const float DY = (Y + .5f - Side * .5f) / (Side * .5f);
                    const float R2 = DX * DX + DY * DY;
                    const float Alpha = FMath::Square(FMath::Max(0.f, 1.f - R2));
                    Pixels[Y * Side + X] = FColor(255, 217, 145, FMath::RoundToInt(255.f * Alpha));
                }
            Result = NewObject<UTexture2D>(Package, Name, RF_Public | RF_Standalone);
            Result->Source.Init(Side, Side, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
        }
        else
        {
            TArray<uint8> Bytes;
            if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() /
                TEXT("UI/Commission/PreparationSlot/PrintedCard") / (FString(Name) + TEXT(".png"))))) return nullptr;
            auto* Factory = NewObject<UTextureFactory>();
            Factory->AddToRoot();
            const uint8* Begin = Bytes.GetData();
            Result = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), Package,
                Name, RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
            Factory->RemoveFromRoot();
        }
        if (!Result) return nullptr;
        Result->LODGroup = TEXTUREGROUP_UI;
        Result->CompressionSettings = TC_EditorIcon;
        Result->MipGenSettings = TMGS_NoMipmaps;
        Result->SRGB = true;
        Result->NeverStream = true;
        Result->PostEditChange();
        const FString Path = FPackageName::LongPackageNameToFilename(PackageName, TEXT(".uasset"));
        return UPackage::SavePackage(Package, Result, *Path, SaveArgs) ? Result : nullptr;
    };
    auto* Registration = Texture(TEXT("T_Slot_Registration_v1"));
    auto* Card = Texture(TEXT("T_Slot_Parchment_v1"));
    auto* Clip = Texture(TEXT("T_Slot_Clip_v1"));
    auto* Glow = Texture(TEXT("T_Slot_WarmGlow_v1"), true);
    if (!Registration || !Card || !Clip || !Glow) return 1;
    BP->Modify();
    Tree.Modify();
    auto Place = [Layers](UWidget* Widget, FAnchors Anchors, int32 Z)
    {
        Widget->RemoveFromParent();
        auto* Slot = Layers->AddChildToCanvas(Widget);
        Slot->SetAnchors(Anchors);
        Slot->SetOffsets(FMargin(0.f));
        Slot->SetZOrder(Z);
        Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
    };
    auto Image = [BP, &Tree, &Place](const TCHAR* Name, UTexture2D* Tex, FAnchors Anchors, int32 Z, bool bFilled)
    {
        auto* Result = Tree.ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Result->bIsVariable = true;
        BP->OnVariableAdded(Result->GetFName());
        Result->SetBrushFromTexture(Tex);
        Place(Result, Anchors, Z);
        if (bFilled)
        {
            Result->SetVisibility(ESlateVisibility::Collapsed);
            Result->bHiddenInDesigner = true;
        }
        return Result;
    };
    Image(TEXT("Image_Registration"), Registration, FAnchors(.02f, .12f, .98f, 1.f), 1, false)->SetRenderOpacity(.48f);
    Image(TEXT("Image_SlotGlow"), Glow, FAnchors(0.f, .08f, 1.f, 1.f), 0, false)->SetRenderOpacity(0.f);
    auto* Shadow = Image(TEXT("Image_CardShadow"), Card, FAnchors(.04f, .16f, .96f, .98f), 2, true);
    Shadow->SetColorAndOpacity(FLinearColor(.035f, .018f, .008f, 1.f));
    Shadow->SetRenderOpacity(.27f);
    Shadow->SetRenderTranslation(FVector2D(1.f, 3.f));
    Image(TEXT("Image_ItemCard"), Card, FAnchors(.04f, .16f, .96f, .98f), 3, true);
    Image(TEXT("Image_CardClip"), Clip, FAnchors(.42f, .10f, .58f, .29f), 7, true);
    Interior->SetBrushColor(FLinearColor::Transparent);
    Interior->bHiddenInDesigner = true;
    auto* OldFrame = Cast<UImage>(Tree.FindWidget(TEXT("Image_HoverFrame")));
    if (OldFrame) { OldFrame->SetRenderOpacity(0.f); OldFrame->bHiddenInDesigner = true; }
    FButtonStyle Style = Button->GetStyle();
    FSlateBrush None;
    None.DrawAs = ESlateBrushDrawType::NoDrawType;
    Style.SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None);
    Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
    Button->SetStyle(Style);
    CastChecked<UCanvasPanelSlot>(Button->Slot)->SetZOrder(10);
    Item->RemoveFromParent();
    auto* Fit = Tree.ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("Scale_ItemFit"));
    BP->OnVariableAdded(Fit->GetFName());
    Fit->SetStretch(EStretch::ScaleToFit);
    Place(Fit, FAnchors(.20f, .30f, .80f, .71f), 5);
    Fit->AddChild(Item);
    Item->SetVisibility(ESlateVisibility::Collapsed);
    Item->SetDesiredSizeOverride(FVector2D(128.f, 128.f));
    Place(ItemName, FAnchors(.12f, .74f, .88f, .91f), 6);
    ItemName->SetVisibility(ESlateVisibility::Collapsed);
    ItemName->SetJustification(ETextJustify::Center);
    ItemName->SetAutoWrapText(true);
    auto Font = ItemName->GetFont(); Font.Size = 15; ItemName->SetFont(Font);
    Place(Number, FAnchors(.30f, .015f, .70f, .14f), 6);
    Number->bHiddenInDesigner = false;
    Number->SetText(FText::FromString(TEXT("I")));
    Number->SetJustification(ETextJustify::Center);
    Font = Number->GetFont(); Font.Size = 16; Number->SetFont(Font);
    auto* Label = CastChecked<UTextBlock>(Tree.FindWidget(TEXT("Text_EmptyLabel")));
    Font = Label->GetFont(); Font.Size = 16; Label->SetFont(Font);
    Label->SetColorAndOpacity(FLinearColor(.09f, .045f, .018f, 1.f));
    if (auto* Empty = Tree.FindWidget(TEXT("Vertical_Empty")))
        Empty->SetRenderTranslation(FVector2D(0.f, 8.f));
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, SaveArgs)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PrintedCard: SAVED %s; backup=%s"), *Filename, *Backup);
    return 0;
}

int32 EnhancePreparationSlotCorners()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Canvas = Cast<UCanvasPanel>(Tree.FindWidget(TEXT("Canvas_SlotLayers")));
    if (!Canvas || !Tree.FindWidget(TEXT("Image_Registration")) || Tree.FindWidget(TEXT("Image_CornerTL"))) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotCorners_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    const FString TexturePath = TEXT("/Game/UI/Commission/PreparationSlot/PrintedCard/T_Slot_CornerInk_v1");
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() /
        TEXT("UI/Commission/PreparationSlot/PrintedCard/T_Slot_CornerInk_v1.png")))) return 1;
    auto* Factory = NewObject<UTextureFactory>();
    Factory->AddToRoot();
    const uint8* Begin = Bytes.GetData();
    auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(*TexturePath),
        TEXT("T_Slot_CornerInk_v1"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!Texture) return 1;
    Texture->LODGroup = TEXTUREGROUP_UI; Texture->CompressionSettings = TC_EditorIcon;
    Texture->MipGenSettings = TMGS_NoMipmaps; Texture->SRGB = true; Texture->NeverStream = true;
    Texture->PostEditChange();
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Texture->GetOutermost(), Texture,
        *FPackageName::LongPackageNameToFilename(TexturePath, TEXT(".uasset")), Args)) return 1;
    BP->Modify(); Tree.Modify();
    auto Layout = [&Tree](const TCHAR* Name, FAnchors Anchors)
    {
        if (auto* Widget = Tree.FindWidget(Name))
            if (auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
            { Slot->SetAnchors(Anchors); Slot->SetOffsets(FMargin(0.f)); }
    };
    // Grow the visual surfaces rather than the row/hit targets, preserving inter-slot spacing.
    Layout(TEXT("Image_Registration"), FAnchors(-.052f, .0755f, 1.052f, 1.0875f));
    Layout(TEXT("Image_ItemCard"), FAnchors(-.029f, .0985f, 1.029f, 1.0415f));
    Layout(TEXT("Image_CardShadow"), FAnchors(-.029f, .0985f, 1.029f, 1.0415f));
    Layout(TEXT("Image_SlotGlow"), FAnchors(-.04f, .025f, 1.04f, 1.06f));
    Layout(TEXT("Scale_ItemFit"), FAnchors(.155f, .2595f, .845f, .731f));
    Layout(TEXT("Text_ItemName"), FAnchors(.063f, .745f, .937f, .94f));
    Layout(TEXT("Image_CardClip"), FAnchors(.408f, .09f, .592f, .3085f));
    Layout(TEXT("Text_SlotNumber"), FAnchors(.30f, .015f, .70f, .14f));
    const TCHAR* Names[] = {TEXT("Image_CornerTL"), TEXT("Image_CornerTR"), TEXT("Image_CornerBL"), TEXT("Image_CornerBR")};
    const FAnchors Positions[] = {
        FAnchors(.075f, .165f, .235f, .325f), FAnchors(.765f, .165f, .925f, .325f),
        FAnchors(.075f, .835f, .235f, .995f), FAnchors(.765f, .835f, .925f, .995f)};
    for (int32 I = 0; I < 4; ++I)
    {
        auto* Corner = Tree.ConstructWidget<UImage>(UImage::StaticClass(), Names[I]);
        Corner->bIsVariable = true;
        BP->OnVariableAdded(Corner->GetFName());
        Corner->SetBrushFromTexture(Texture);
        auto Brush = Corner->GetBrush();
        // Source PNG kept intact. UVs exclude its large transparent margins.
        Brush.SetUVRegion(FBox2f(FVector2f(.18f, .17f), FVector2f(.57f, .60f)));
        Corner->SetBrush(Brush);
        Corner->SetRenderTransformPivot(FVector2D(.5f, .5f));
        Corner->SetRenderScale(FVector2D(I % 2 ? -1.f : 1.f, I >= 2 ? -1.f : 1.f));
        Corner->SetVisibility(ESlateVisibility::HitTestInvisible);
        Corner->SetColorAndOpacity(FLinearColor(.28f, .018f, .009f, 1.f));
        Corner->SetRenderOpacity(0.f);
        auto* Slot = Canvas->AddChildToCanvas(Corner);
        Slot->SetAnchors(Positions[I]); Slot->SetOffsets(FMargin(0.f)); Slot->SetZOrder(8);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("SlotCorners: SAVED; backup=%s"), *Backup);
    return 0;
}

int32 ExposePreparationSlotDesignerFrame()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Frame = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Registration")));
    if (!Frame || !Frame->Slot) return 1;
    auto* FrameSlot = Cast<UCanvasPanelSlot>(Frame->Slot);
    if (!FrameSlot) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotDesignerFrame_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    FrameSlot->SetZOrder(20);
    Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PreparationSlotDesignerFrame: frame is top selectable layer; backup=%s"), *Backup);
    return 0;
}

// Opt-in: keep the user's source pixels intact and only replace the two slot brushes.
int32 UseOriginalPreparationOrnament()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Frame = Cast<UImage>(Tree.FindWidget(TEXT("Image_Registration")));
    const TCHAR* CornerNames[] = {TEXT("Image_CornerTL"), TEXT("Image_CornerTR"),
        TEXT("Image_CornerBL"), TEXT("Image_CornerBR")};
    UImage* CornerImages[4] = {};
    for (int32 I = 0; I < 4; ++I)
        CornerImages[I] = Cast<UImage>(Tree.FindWidget(CornerNames[I]));
    if (!Frame || !Frame->Slot || !CornerImages[0] || !CornerImages[1]
        || !CornerImages[2] || !CornerImages[3]) return 1;

    const FString WidgetFilename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationOriginalOrnament_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *WidgetFilename, false) != COPY_OK) return 1;

    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
    auto Import = [&SaveArgs](const TCHAR* Name) -> UTexture2D*
    {
        const FString PackageName = FString(TEXT("/Game/UI/Commission/PreparationSlot/OriginalOrnament/")) + Name;
        if (auto* Existing = LoadObject<UTexture2D>(nullptr, *(PackageName + TEXT(".") + Name))) return Existing;
        TArray<uint8> Bytes;
        const FString Source = FPaths::ProjectContentDir() /
            TEXT("UI/Commission/PreparationSlot/OriginalOrnament") / (FString(Name) + TEXT(".png"));
        if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return nullptr;
        auto* Factory = NewObject<UTextureFactory>();
        Factory->AddToRoot();
        const uint8* Begin = Bytes.GetData();
        auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),
            CreatePackage(*PackageName), Name, RF_Public | RF_Standalone, nullptr,
            TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
        Factory->RemoveFromRoot();
        if (!Texture) return nullptr;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->NeverStream = true;
        Texture->PostEditChange();
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, TEXT(".uasset"));
        return UPackage::SavePackage(Texture->GetOutermost(), Texture, *Filename, SaveArgs) ? Texture : nullptr;
    };
    auto* Body = Import(TEXT("T_DeliveryOrnament_Body_v1"));
    auto* Corners = Import(TEXT("T_DeliveryOrnament_Corners_v1"));
    if (!Body || !Corners) return 1;

    BP->Modify();
    Tree.Modify();
    Frame->SetBrushFromTexture(Body);
    // Each layer uses its corresponding source corner; do not mirror or redraw the filigree.
    constexpr float W = 1132.f;
    constexpr float H = 1389.f;
    const FBox2f Regions[] = {
        FBox2f(FVector2f(130.f / W, 166.f / H), FVector2f(365.f / W, 401.f / H)),
        FBox2f(FVector2f(770.f / W, 166.f / H), FVector2f(1005.f / W, 401.f / H)),
        FBox2f(FVector2f(128.f / W, 972.f / H), FVector2f(363.f / W, 1207.f / H)),
        FBox2f(FVector2f(770.f / W, 972.f / H), FVector2f(1005.f / W, 1207.f / H))
    };
    for (int32 I = 0; I < 4; ++I)
    {
        auto* Corner = CornerImages[I];
        Corner->SetBrushFromTexture(Corners);
        auto Brush = Corner->GetBrush();
        Brush.SetUVRegion(Regions[I]);
        Corner->SetBrush(Brush);
        Corner->SetRenderScale(FVector2D(1.f, 1.f));
        Corner->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *WidgetFilename, SaveArgs)) return 1;
    UE_LOG(LogTemp, Display, TEXT("OriginalOrnament: SAVED; backup=%s; body=%s; corners=%s"),
        *Backup, *Body->GetPathName(), *Corners->GetPathName());
    return 0;
}

// Opt-in authoring: crop the user's original artwork into aspect-correct arc/rules,
// then print a quiet rule between cells without touching the source PNGs or hit targets.
int32 ArrangeOriginalPreparationGrid()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto& Tree = *BP->WidgetTree;
    auto* Layers = Cast<UCanvasPanel>(Tree.FindWidget(TEXT("Canvas_SlotLayers")));
    auto* Arc = Cast<UImage>(Tree.FindWidget(TEXT("Image_Registration")));
    auto* ArcSlot = Arc ? Cast<UCanvasPanelSlot>(Arc->Slot) : nullptr;
    auto* Source = Arc ? Cast<UTexture2D>(Arc->GetBrush().GetResourceObject()) : nullptr;
    if (!Layers || !ArcSlot || !Source
        || Source->GetFName() != TEXT("T_DeliveryOrnament_Body_v1")
        || Tree.FindWidget(TEXT("Image_RegistrationTopRule"))
        || Tree.FindWidget(TEXT("Image_RegistrationBottomRule"))
        || Tree.FindWidget(TEXT("Border_ColumnDivider")))
    {
        UE_LOG(LogTemp, Error, TEXT("PrintedGrid: unexpected widget state; refusing write"));
        return 1;
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationPrintedGrid_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;

    BP->Modify();
    Tree.Modify();
    constexpr float W = 1132.f;
    constexpr float H = 1389.f;
    auto Crop = [](UImage* Image, const FBox2f& UV)
    {
        auto Brush = Image->GetBrush();
        Brush.SetUVRegion(UV);
        Image->SetBrush(Brush);
    };
    // The arc occupies an almost square region in the original tall source.
    Crop(Arc, FBox2f(FVector2f(91.f / W, 200.f / H), FVector2f(1041.f / W, 1155.f / H)));
    ArcSlot->SetAnchors(FAnchors(.16f, .20f, .84f, .90f));
    ArcSlot->SetOffsets(FMargin(0.f));

    auto AddRule = [&](const TCHAR* Name, const FBox2f& UV, const FAnchors& Anchors)
    {
        auto* Rule = Tree.ConstructWidget<UImage>(UImage::StaticClass(), Name);
        Rule->bIsVariable = true;
        BP->OnVariableAdded(Rule->GetFName());
        Rule->SetBrushFromTexture(Source);
        Crop(Rule, UV);
        Rule->SetRenderOpacity(.48f);
        Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* Slot = Layers->AddChildToCanvas(Rule);
        Slot->SetAnchors(Anchors);
        Slot->SetOffsets(FMargin(0.f));
        Slot->SetZOrder(19);
    };
    AddRule(TEXT("Image_RegistrationTopRule"),
        FBox2f(FVector2f(51.f / W, 26.f / H), FVector2f(1081.f / W, 188.f / H)),
        FAnchors(-.025f, .10f, 1.025f, .27f));
    AddRule(TEXT("Image_RegistrationBottomRule"),
        FBox2f(FVector2f(51.f / W, 1160.f / H), FVector2f(1081.f / W, 1370.f / H)),
        FAnchors(-.025f, .81f, 1.025f, 1.04f));

    auto* Divider = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Border_ColumnDivider"));
    Divider->bIsVariable = true;
    BP->OnVariableAdded(Divider->GetFName());
    Divider->SetBrushColor(FLinearColor(.24f, .13f, .065f, .28f));
    Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* DividerSlot = Layers->AddChildToCanvas(Divider);
    DividerSlot->SetAnchors(FAnchors(1.f, .15f, 1.f, .96f));
    DividerSlot->SetOffsets(FMargin(-.5f, 0.f, 1.f, 0.f));
    DividerSlot->SetZOrder(18);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PrintedGrid: SAVED; backup=%s"), *Backup);
    return 0;
}

int32 TuneOriginalPreparationGrid()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Arc = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Registration")));
    auto* Divider = Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_ColumnDivider")));
    auto* ArcSlot = Arc ? Cast<UCanvasPanelSlot>(Arc->Slot) : nullptr;
    if (!ArcSlot || !Divider
        || !BP->WidgetTree->FindWidget(TEXT("Image_RegistrationTopRule"))
        || !BP->WidgetTree->FindWidget(TEXT("Image_RegistrationBottomRule"))
        || !FMath::IsNearlyEqual(ArcSlot->GetAnchors().Minimum.X, .16f)) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationPrintedGridCircle_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    ArcSlot->SetAnchors(FAnchors(.12f, .20f, .88f, .90f));
    Divider->SetBrushColor(FLinearColor(.24f, .13f, .065f, .45f));
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PrintedGridCircle: SAVED; backup=%s"), *Backup);
    return 0;
}

int32 TunePreparationPrintedCard()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Ink = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Registration")));
    auto* Label = Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("Text_EmptyLabel")));
    if (!Ink || !Label) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationPrintedCardTune_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    Ink->SetRenderOpacity(.48f);
    if (BP->WidgetTree->FindWidget(TEXT("Image_CornerTL")))
    {
        // Number must stay inside the slot, below the outer page's central diamond.
        auto Layout = [BP](const TCHAR* Name, FAnchors Anchors)
        {
            if (auto* Widget = BP->WidgetTree->FindWidget(Name))
                if (auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
                { Slot->SetAnchors(Anchors); Slot->SetOffsets(FMargin(0.f)); }
        };
        Layout(TEXT("Text_SlotNumber"), FAnchors(.30f, .015f, .70f, .14f));
        Layout(TEXT("Image_Registration"), FAnchors(-.052f, .0755f, 1.052f, 1.0875f));
        Layout(TEXT("Image_CardClip"), FAnchors(.408f, .09f, .592f, .3085f));
        Layout(TEXT("Image_CornerTL"), FAnchors(.075f, .165f, .235f, .325f));
        Layout(TEXT("Image_CornerTR"), FAnchors(.765f, .165f, .925f, .325f));
        Layout(TEXT("Image_CornerBL"), FAnchors(.075f, .835f, .235f, .995f));
        Layout(TEXT("Image_CornerBR"), FAnchors(.765f, .835f, .925f, .995f));
    }
    const FLinearColor Color(.09f, .045f, .018f, 1.f);
    Label->SetColorAndOpacity(Color);
    for (const TCHAR* Name : {TEXT("Border_AddHorizontal"), TEXT("Border_AddVertical")})
        if (auto* Part = Cast<UBorder>(BP->WidgetTree->FindWidget(Name))) Part->SetBrushColor(Color);
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("PrintedCard: TUNED; backup=%s"), *Backup);
    return 0;
}

int32 SetPreparationSlotDesignerPreview()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    auto* Default = BP && BP->GeneratedClass
        ? BP->GeneratedClass->GetDefaultObject<UUserWidget>() : nullptr;
    if (!Default) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSlotDesignerPreview_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    Default->Modify();
    Default->DesignSizeMode = EDesignPreviewSizeMode::Custom;
    Default->DesignTimeSize = FVector2D(224.f, 217.f);
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("Preparation slot designer preview SAVED at 224x217; backup=%s"), *Backup);
    return 0;
}

int32 RefineCompactPreparationGrid()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    auto* Texture = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/PreparationSlot/OriginalOrnament/T_DeliveryOrnament_Divider_v1.T_DeliveryOrnament_Divider_v1"));
    if (!BP || !BP->WidgetTree || !Texture) return 1;
    auto* Arc = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Registration")));
    auto* Divider = Cast<UBorder>(BP->WidgetTree->FindWidget(TEXT("Border_ColumnDivider")));
    auto* ArcSlot = Arc ? Cast<UCanvasPanelSlot>(Arc->Slot) : nullptr;
    auto* DividerSlot = Divider ? Cast<UCanvasPanelSlot>(Divider->Slot) : nullptr;
    if (!ArcSlot || !DividerSlot || !FMath::IsNearlyEqual(ArcSlot->GetAnchors().Minimum.X, .13f)) return 1;
    const TCHAR* Names[] = {TEXT("Image_RegistrationTopRule"), TEXT("Image_RegistrationBottomRule"),
        TEXT("Image_CornerTL"), TEXT("Image_CornerTR"), TEXT("Image_CornerBL"), TEXT("Image_CornerBR")};
    for (const auto* Name : Names)
        if (!BP->WidgetTree->FindWidget(Name)
            || !Cast<UCanvasPanelSlot>(BP->WidgetTree->FindWidget(Name)->Slot)) return 1;
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationCompactGrid_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    auto Layout = [BP](const TCHAR* Name, FAnchors Anchors)
    {
        auto* Slot = CastChecked<UCanvasPanelSlot>(BP->WidgetTree->FindWidget(Name)->Slot);
        Slot->SetAnchors(Anchors);
        Slot->SetOffsets(FMargin(0.f));
    };
    // Enlarge the circle without stretching it; rules end only a little beyond it.
    Layout(TEXT("Image_Registration"), FAnchors(.075f, .15f, .925f, .95f));
    Layout(TEXT("Image_RegistrationTopRule"), FAnchors(.045f, .06f, .955f, .23f));
    Layout(TEXT("Image_RegistrationBottomRule"), FAnchors(.045f, .87f, .955f, 1.10f));
    Layout(TEXT("Image_CornerTL"), FAnchors(.055f, .135f, .215f, .295f));
    Layout(TEXT("Image_CornerTR"), FAnchors(.785f, .135f, .945f, .295f));
    Layout(TEXT("Image_CornerBL"), FAnchors(.055f, .805f, .215f, .965f));
    Layout(TEXT("Image_CornerBR"), FAnchors(.785f, .805f, .945f, .965f));
    Divider->SetBrushFromTexture(Texture);
    FSlateBrush Brush;
    Brush.SetResourceObject(Texture);
    Brush.DrawAs = ESlateBrushDrawType::Image;
    // Trim only transparent source padding, preserving the supplied ink pixels.
    Brush.SetUVRegion(FBox2f(FVector2f(27.f / 64.f, 50.f / 1389.f),
        FVector2f(38.f / 64.f, 1335.f / 1389.f)));
    Divider->SetBrush(Brush);
    Divider->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, .72f));
    DividerSlot->SetAnchors(FAnchors(1.f, .08f, 1.f, .98f));
    DividerSlot->SetOffsets(FMargin(2.5f, 0.f, 2.f, 0.f));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("CompactPreparationGrid: SAVED; backup=%s"), *Backup);
    return 0;
}

static int32 InstallPreparationCardVariant(const TCHAR* OldName, const TCHAR* NewName, float ExpectedMinX,
    bool bNewTextureIncludesClip = false)
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Card = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_ItemCard")));
    auto* Shadow = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_CardShadow")));
    auto* Clip = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_CardClip")));
    auto* CardSlot = Card ? Cast<UCanvasPanelSlot>(Card->Slot) : nullptr;
    auto* ShadowSlot = Shadow ? Cast<UCanvasPanelSlot>(Shadow->Slot) : nullptr;
    const FString OldTexturePath = FString::Printf(
        TEXT("/Game/UI/Commission/PreparationSlot/PrintedCard/%s.%s"), OldName, OldName);
    if (!CardSlot || !ShadowSlot || (bNewTextureIncludesClip && !Clip) || !Card->GetBrush().GetResourceObject()
        || Card->GetBrush().GetResourceObject()->GetPathName() != OldTexturePath
        || !FMath::IsNearlyEqual(CardSlot->GetAnchors().Minimum.X, ExpectedMinX))
    {
        UE_LOG(LogTemp, Error, TEXT("InstallPreparationCardVariant: unexpected card; no asset was changed"));
        return 1;
    }
    const FString SourcePath = FPaths::ProjectContentDir() /
        TEXT("UI/Commission/PreparationSlot/PrintedCard") / (FString(NewName) + TEXT(".png"));
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *SourcePath)) return 1;
    const FString BPFile = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationCard_") + FString(NewName) + TEXT("_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
        TEXT("WBP_PreparationSlot.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *BPFile, false) != COPY_OK) return 1;

    const FString TexturePackageName = FString(TEXT("/Game/UI/Commission/PreparationSlot/PrintedCard/")) + NewName;
    auto* TexturePackage = CreatePackage(*TexturePackageName);
    auto* Factory = NewObject<UTextureFactory>();
    Factory->AddToRoot();
    const uint8* Begin = Bytes.GetData();
    auto* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), TexturePackage,
        FName(NewName), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin,
        Begin + Bytes.Num(), GWarn));
    Factory->RemoveFromRoot();
    if (!Texture) return 1;
    Texture->LODGroup = TEXTUREGROUP_UI;
    Texture->CompressionSettings = TC_EditorIcon;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->SRGB = true;
    Texture->NeverStream = true;
    Texture->PostEditChange();
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString TextureFile = FPackageName::LongPackageNameToFilename(TexturePackageName, TEXT(".uasset"));
    if (!UPackage::SavePackage(TexturePackage, Texture, *TextureFile, Args)) return 1;

    BP->Modify();
    Card->SetBrushFromTexture(Texture);
    Shadow->SetBrushFromTexture(Texture);
    // This particular user-supplied paper already has its metal clip painted into the sprite.
    if (bNewTextureIncludesClip) Clip->SetRenderOpacity(0.f);
    // The source card is portrait; avoid stretching it across the square slot.
    const FAnchors PortraitBounds(.12f, .11f, .88f, .99f);
    CardSlot->SetAnchors(PortraitBounds);
    ShadowSlot->SetAnchors(PortraitBounds);
    CardSlot->SetOffsets(FMargin(0.f));
    ShadowSlot->SetOffsets(FMargin(0.f));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !UPackage::SavePackage(BP->GetOutermost(), BP, *BPFile, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("InstallPreparationCardVariant: SAVED %s and widget; backup=%s"), NewName, *Backup);
    return 0;
}

int32 InstallPlainPreparationCard()
{
    return InstallPreparationCardVariant(TEXT("T_Slot_Parchment_v1"), TEXT("T_Slot_Parchment_v2"), -.029f);
}

int32 InstallAgedPreparationCard()
{
    return InstallPreparationCardVariant(TEXT("T_Slot_Parchment_v2"), TEXT("T_Slot_Parchment_v3"), .12f);
}

int32 InstallWeatheredPreparationCard()
{
    return InstallPreparationCardVariant(TEXT("T_Slot_Parchment_v3"), TEXT("T_Slot_Parchment_v4"), .12f);
}

int32 InstallUserClipPreparationCard()
{
    return InstallPreparationCardVariant(TEXT("T_Slot_Parchment_v4"), TEXT("T_Slot_UserClipPaper_v1"), .12f, true);
}

int32 TightenPreparationSlotGrid()
{
    auto* SlotBP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    auto* DeskBP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    if (!SlotBP || !SlotBP->WidgetTree || !DeskBP || !DeskBP->WidgetTree) return 1;
    auto* Divider = Cast<UBorder>(SlotBP->WidgetTree->FindWidget(TEXT("Border_ColumnDivider")));
    auto* DividerSlot = Divider ? Cast<UCanvasPanelSlot>(Divider->Slot) : nullptr;
    auto* Row = Cast<UHorizontalBox>(DeskBP->WidgetTree->FindWidget(TEXT("Box_PreparationSlots")));
    auto* RowSlot = Row ? Cast<UCanvasPanelSlot>(Row->Slot) : nullptr;
    if (!DividerSlot || !RowSlot || Row->GetChildrenCount() != 3
        || !FMath::IsNearlyEqual(RowSlot->GetSize().X, 670.938f, 1.f)
        || !FMath::IsNearlyEqual(RowSlot->GetSize().Y, 216.637f, 1.f)
        || !FMath::IsNearlyEqual(DividerSlot->GetAnchors().Minimum.Y, .08f))
    {
        UE_LOG(LogTemp, Error, TEXT("TightenPreparationSlotGrid: unexpected layout; no asset was changed"));
        return 1;
    }
    TArray<UHorizontalBoxSlot*> Children;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto* Child = Cast<UHorizontalBoxSlot>(Row->GetChildAt(Index)->Slot);
        if (!Child || !FMath::IsNearlyEqual(Child->GetPadding().Left, 3.5f)
            || !FMath::IsNearlyEqual(Child->GetPadding().Right, 3.5f)) return 1;
        Children.Add(Child);
    }
    const FString SlotFile = FPackageName::LongPackageNameToFilename(SlotBP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString DeskFile = FPackageName::LongPackageNameToFilename(DeskBP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationTightGrid_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*BackupDir, true);
    if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSlot.uasset")), *SlotFile, false) != COPY_OK
        || IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *DeskFile, false) != COPY_OK) return 1;

    SlotBP->Modify();
    DeskBP->Modify();
    const float NewRowWidth = 651.f;
    const float Inset = (RowSlot->GetSize().X - NewRowWidth) * .5f;
    RowSlot->SetPosition(RowSlot->GetPosition() + FVector2D(Inset, 0.f));
    RowSlot->SetSize(FVector2D(NewRowWidth, RowSlot->GetSize().Y));
    for (auto* Child : Children)
    {
        const FMargin Old = Child->GetPadding();
        Child->SetPadding(FMargin(0.f, Old.Top, 0.f, Old.Bottom));
    }
    DividerSlot->SetAnchors(FAnchors(1.f, .18f, 1.f, .89f));
    DividerSlot->SetOffsets(FMargin(-1.f, 0.f, 2.f, 0.f));
    FBlueprintEditorUtils::MarkBlueprintAsModified(SlotBP);
    FBlueprintEditorUtils::MarkBlueprintAsModified(DeskBP);
    FKismetEditorUtilities::CompileBlueprint(SlotBP);
    FKismetEditorUtilities::CompileBlueprint(DeskBP);
    if (SlotBP->Status == BS_Error || DeskBP->Status == BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(SlotBP->GetOutermost(), SlotBP, *SlotFile, Args)
        || !UPackage::SavePackage(DeskBP->GetOutermost(), DeskBP, *DeskFile, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("TightenPreparationSlotGrid: SAVED both widgets; backup=%s"), *BackupDir);
    return 0;
}

int32 SquarePreparationSlotGrid()
{
    auto* SlotBP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_PreparationSlot.WBP_PreparationSlot"));
    auto* DeskBP = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    if (!SlotBP || !SlotBP->WidgetTree || !DeskBP || !DeskBP->WidgetTree) return 1;
    auto* Arc = Cast<UImage>(SlotBP->WidgetTree->FindWidget(TEXT("Image_Registration")));
    auto* Top = Cast<UImage>(SlotBP->WidgetTree->FindWidget(TEXT("Image_RegistrationTopRule")));
    auto* Bottom = Cast<UImage>(SlotBP->WidgetTree->FindWidget(TEXT("Image_RegistrationBottomRule")));
    auto* ArcSlot = Arc ? Cast<UCanvasPanelSlot>(Arc->Slot) : nullptr;
    auto* TopSlot = Top ? Cast<UCanvasPanelSlot>(Top->Slot) : nullptr;
    auto* BottomSlot = Bottom ? Cast<UCanvasPanelSlot>(Bottom->Slot) : nullptr;
    auto* Row = Cast<UHorizontalBox>(DeskBP->WidgetTree->FindWidget(TEXT("Box_PreparationSlots")));
    auto* RowSlot = Row ? Cast<UCanvasPanelSlot>(Row->Slot) : nullptr;
    auto* Default = SlotBP->GeneratedClass
        ? SlotBP->GeneratedClass->GetDefaultObject<UUserWidget>() : nullptr;
    if (!ArcSlot || !TopSlot || !BottomSlot || !RowSlot || !Default || Row->GetChildrenCount() != 3
        || !FMath::IsNearlyEqual(RowSlot->GetSize().X, 670.938f, 1.f)
        || !FMath::IsNearlyEqual(RowSlot->GetSize().Y, 216.637f, 1.f)
        || !FMath::IsNearlyEqual(ArcSlot->GetAnchors().Minimum.X, .12f)
        || !FMath::IsNearlyEqual(TopSlot->GetAnchors().Minimum.X, -.025f)
        || !FMath::IsNearlyEqual(BottomSlot->GetAnchors().Minimum.X, -.025f)
        || Default->DesignSizeMode != EDesignPreviewSizeMode::Custom)
    {
        UE_LOG(LogTemp, Error, TEXT("SquarePreparationSlotGrid: unexpected layout; no asset was changed"));
        return 1;
    }
    TArray<UHorizontalBoxSlot*> Children;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto* Child = Cast<UHorizontalBoxSlot>(Row->GetChildAt(Index)->Slot);
        if (!Child || !FMath::IsNearlyEqual(Child->GetPadding().Left, 8.f)
            || !FMath::IsNearlyEqual(Child->GetPadding().Right, 8.f))
        {
            UE_LOG(LogTemp, Error, TEXT("SquarePreparationSlotGrid: unexpected row padding; no asset was changed"));
            return 1;
        }
        Children.Add(Child);
    }
    const FString SlotFile = FPackageName::LongPackageNameToFilename(SlotBP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString DeskFile = FPackageName::LongPackageNameToFilename(DeskBP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString BackupDir = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("PreparationSquareGrid_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*BackupDir, true);
    if (IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_PreparationSlot.uasset")), *SlotFile, false) != COPY_OK
        || IFileManager::Get().Copy(*(BackupDir / TEXT("WBP_CommissionDispatch.uasset")), *DeskFile, false) != COPY_OK)
        return 1;

    SlotBP->Modify();
    DeskBP->Modify();
    ArcSlot->SetAnchors(FAnchors(.13f, .20f, .87f, .90f));
    TopSlot->SetAnchors(FAnchors(.025f, .10f, .975f, .27f));
    BottomSlot->SetAnchors(FAnchors(.025f, .81f, .975f, 1.04f));
    for (auto* Child : Children)
    {
        const FMargin Old = Child->GetPadding();
        Child->SetPadding(FMargin(3.5f, Old.Top, 3.5f, Old.Bottom));
    }
    Default->Modify();
    Default->DesignTimeSize = FVector2D(217.f, 217.f);
    FBlueprintEditorUtils::MarkBlueprintAsModified(SlotBP);
    FBlueprintEditorUtils::MarkBlueprintAsModified(DeskBP);
    FKismetEditorUtilities::CompileBlueprint(SlotBP);
    FKismetEditorUtilities::CompileBlueprint(DeskBP);
    if (SlotBP->Status == BS_Error || DeskBP->Status == BS_Error) return 1;
    // Compiling may recreate the generated class default object.
    if (auto* NewDefault = SlotBP->GeneratedClass->GetDefaultObject<UUserWidget>())
    {
        NewDefault->DesignSizeMode = EDesignPreviewSizeMode::Custom;
        NewDefault->DesignTimeSize = FVector2D(217.f, 217.f);
    }
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(SlotBP->GetOutermost(), SlotBP, *SlotFile, Args)
        || !UPackage::SavePackage(DeskBP->GetOutermost(), DeskBP, *DeskFile, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("SquarePreparationSlotGrid: SAVED both widgets; backup=%s"), *BackupDir);
    return 0;
}
