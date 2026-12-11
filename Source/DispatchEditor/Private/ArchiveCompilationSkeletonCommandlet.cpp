#include "ArchiveCompilationSkeletonCommandlet.h"
#include "StoryWorkspace/SArchiveBellPreview.h"
#include "WidgetBlueprint.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/NativeWidgetHost.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "IAssetTools.h"
#include "UObject/ObjectRedirector.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Layout/WidgetPath.h"
#include "Misc/ScopeExit.h"
#include "Misc/AutomationTest.h"
#include "Widgets/Input/SButton.h"
#include "Misc/FileHelper.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/ScrollBoxSlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/SavePackage.h"
#include "HAL/FileManager.h"
#include "AssetImportTask.h"
#include "Widget/ArchiveEventCardWidget.h"

namespace
{
const FString ArchiveWidgetDirectory = TEXT("/Game/BluePrints/Widget/ArchiveCompilation");
const FString ArchiveArtDirectory = TEXT("/Game/UI/ArchiveCompilation");

bool SaveArchiveAsset(UObject* Asset)
{
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Asset->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    return UPackage::SavePackage(Asset->GetOutermost(), Asset, *Filename, Args);
}

// One-time migration of the hand-authored desk mock into the selected-event view.
int32 MigrateOrganizingMock()
{
    auto* Desk = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveDesk.WBP_ArchiveDesk")));
    auto* View = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Root = View ? Cast<UCanvasPanel>(View->WidgetTree->RootWidget) : nullptr;
    if (!Desk || !Root || Root->GetChildrenCount() != 3 || View->WidgetTree->FindWidget(TEXT("Host_EvidenceBoard"))) return 160;
    struct FPart { const TCHAR* Name; const TCHAR* Parent; const TCHAR* NewName; FVector4 Rect; };
    // Rectangles are in the designer's 1920 x 1080 desk coordinates.
    const FPart Parts[] = {
        {TEXT("Image_7"), TEXT("Shadow_RecordBook"), TEXT("Image_MaterialFrame"), FVector4(421,188,314.6,717.4)},
        {TEXT("Image_17"), TEXT("Shadow_RecordBook"), TEXT("Image_MaterialBox"), FVector4(476,240,32.2,25)},
        {TEXT("Image_18"), TEXT("Shadow_RecordBook"), TEXT("Image_MaterialDivider"), FVector4(460,268,239.2,6.4)},
        {TEXT("Image_19"), TEXT("Shadow_RecordBook"), TEXT("Image_MaterialTab"), FVector4(468,280,59.1,40)},
        {TEXT("Image_24"), TEXT("Shadow_RecordBook"), TEXT("Image_StatusStrip"), FVector4(446.1,898.7,1398.1,67.1)},
        {TEXT("Image_23"), TEXT("Canvas_RecordDate"), TEXT("Image_EventAccent"), FVector4(463.5,156,67,32.8)},
        {TEXT("TextBlock_3"), TEXT("Canvas_RecordDate"), TEXT("Text_EventHeading"), FVector4(507.5,148,146.7,40)}
    };
    for (const auto& Part : Parts)
    {
        auto* Source = Desk->WidgetTree->FindWidget(Part.Name);
        if (!Source || GetNameSafe(Source->GetParent()) != Part.Parent) return 161;
    }
    auto* Tree = View->WidgetTree.Get();
    for (const FName Name : {FName(TEXT("Text_ChoicePrompt")), FName(TEXT("Canvas_ChoiceContent")), FName(TEXT("Canvas_EvidenceChoices")),
        FName(TEXT("Canvas_EventOverview")), FName(TEXT("Text_CurrentEvent"))})
    {
        auto* Stub = Tree->FindWidget(Name);
        if (!Stub) return 162;
        Stub->RemoveFromParent();
        Stub->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
        View->OnVariableRemoved(Name);
    }
    auto Place = [View](UCanvasPanel* Parent, UWidget* Child, FVector4 Rect, FVector4 Bounds)
    {
        View->OnVariableAdded(Child->GetFName());
        auto* Slot = Parent->AddChildToCanvas(Child);
        Slot->SetAnchors(FAnchors((Rect.X-Bounds.X)/Bounds.Z,(Rect.Y-Bounds.Y)/Bounds.W,
            (Rect.X+Rect.Z-Bounds.X)/Bounds.Z,(Rect.Y+Rect.W-Bounds.Y)/Bounds.W));
        Slot->SetOffsets(FMargin(0));
    };
    const FVector4 Workspace(446,139,1408,822);
    auto Group = [&](FName Name, FVector4 Rect)
    {
        auto* GroupPanel = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
        GroupPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        Place(Root, GroupPanel, Rect, Workspace);
        return GroupPanel;
    };
    const FVector4 RailBounds(446,188,290,717), FooterBounds(446,898,1408,63), HeaderBounds(446,139,1408,55);
    auto* Rail = Group(TEXT("Canvas_Materials"), RailBounds);
    auto* Footer = Group(TEXT("Canvas_Status"), FooterBounds);
    auto* Header = Group(TEXT("Canvas_EventHeading"), HeaderBounds);
    for (const auto& Part : Parts)
    {
        auto* Source = Desk->WidgetTree->FindWidget(Part.Name);
        const bool bTitle = GetNameSafe(Source->GetParent()) == TEXT("Canvas_RecordDate");
        const bool bFooter = Source->GetFName() == TEXT("Image_24");
        Source->RemoveFromParent();
        Desk->OnVariableRemoved(Source->GetFName());
        auto* Copy = DuplicateObject<UWidget>(Source, Tree, Part.NewName);
        Source->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
        Copy->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(bTitle ? Header : bFooter ? Footer : Rail, Copy, Part.Rect, bTitle ? HeaderBounds : bFooter ? FooterBounds : RailBounds);
    }
    auto* Host = Tree->ConstructWidget<UNativeWidgetHost>(UNativeWidgetHost::StaticClass(), TEXT("Host_EvidenceBoard"));
    Place(Root, Host, FVector4(737,194,1105,700), Workspace);
    auto* Tip = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Text_BoardControls"));
    Tip->SetText(FText::FromString(TEXT("右键拖动画布　·　点铜钉连线　·　点红线查看依据")));
    Tip->SetFont(FSlateFontInfo(CastChecked<UTextBlock>(Tree->FindWidget(TEXT("Text_EventHeading")))->GetFont().FontObject, 16));
    Tip->SetColorAndOpacity(FSlateColor(FLinearColor(1.f,.76f,.45f)));
    Tip->SetVisibility(ESlateVisibility::HitTestInvisible);
    Place(Footer, Tip, FVector4(1235,918,594,32), FooterBounds);
    for (auto* BP : {View, Desk})
    {
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status == BS_Error) return 163;
    }
    return SaveArchiveAsset(View) && SaveArchiveAsset(Desk) ? 0 : 164;
}

int32 LayOutMaterialFilters()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* Rail = Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_Materials"))) : nullptr;
    if (!Rail || Tree->FindWidget(TEXT("Button_FilterAll"))) return 170;
    auto* Icon = Tree->FindWidget(TEXT("Image_MaterialBox"));
    auto* Rule = Cast<UImage>(Tree->FindWidget(TEXT("Image_MaterialDivider")));
    auto* OldTab = Cast<UImage>(Tree->FindWidget(TEXT("Image_MaterialTab")));
    auto* Heading = Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_EventHeading")));
    if (!Icon || !Rule || !OldTab || !Heading || Icon->GetParent() != Rail ||
        Rule->GetParent() != Rail || OldTab->GetParent() != Rail) return 171;

    // Layout guide for the material rail. Coordinates track the same proportions as its frame.
    auto Position = [](UWidget* Child, float X, float Y, float W, float H)
    {
        auto* Slot = CastChecked<UCanvasPanelSlot>(Child->Slot);
        Slot->SetAnchors(FAnchors(X/290.f, Y/717.f, (X+W)/290.f, (Y+H)/717.f));
        Slot->SetAlignment(FVector2D::ZeroVector);
        Slot->SetOffsets(FMargin(0));
    };
    auto Add = [&](UWidget* Child, float X, float Y, float W, float H)
    {
        BP->OnVariableAdded(Child->GetFName());
        Rail->AddChildToCanvas(Child);
        Position(Child, X, Y, W, H);
    };
    const FLinearColor Gold(.94f,.71f,.42f);
    auto MakeLabel = [&](FName Name, const TCHAR* Value, int32 Size, FLinearColor Ink)
    {
        auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Label->SetText(FText::FromString(Value));
        auto Font = Heading->GetFont();
        Font.Size = Size;
        Label->SetFont(Font);
        Label->SetColorAndOpacity(FSlateColor(Ink));
        Label->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Label;
    };

    const FSlateBrush Leather = OldTab->GetBrush();
    auto* Parchment = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/ArchiveCompilation/Labels/exec-76b53ac8-9073-4570-8d5a-abd5ed5b4825.exec-76b53ac8-9073-4570-8d5a-abd5ed5b4825"));
    if (!Parchment || !Leather.GetResourceObject()) return 173;
    const FName OldName = OldTab->GetFName();
    OldTab->RemoveFromParent();
    OldTab->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
    BP->OnVariableRemoved(OldName);
    Position(Icon, 25, 36, 32, 25);
    Add(MakeLabel(TEXT("Text_MaterialHeading"), TEXT("已获得的材料"), 18, Gold), 66, 31, 187, 38);
    Position(Rule, 15, 72, 240, 5);
    auto* LowerRule = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_MaterialListDivider"));
    LowerRule->SetBrush(Rule->GetBrush());
    LowerRule->SetColorAndOpacity(Rule->GetColorAndOpacity());
    LowerRule->SetVisibility(ESlateVisibility::HitTestInvisible);
    Add(LowerRule, 15, 123, 240, 5);

    const TCHAR* Keys[] = {TEXT("All"), TEXT("Fact"), TEXT("Event"), TEXT("Object")};
    const TCHAR* Labels[] = {TEXT("全部"), TEXT("事实"), TEXT("事件"), TEXT("对象")};
    for (int32 I = 0; I < UE_ARRAY_COUNT(Keys); ++I)
    {
        auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), FName(FString(TEXT("Button_Filter")) + Keys[I]));
        Add(Button, 15 + I*61, 84, 57, 33);
        // Temporary slot faces for art registration. The hit area and text stay editable in UMG.
        const bool bActive = I == 0;
        FSlateBrush Face = Leather;
        Face.DrawAs = ESlateBrushDrawType::Image;
        Face.SetUVRegion(FBox2f(FVector2f(.064f,.132f), FVector2f(.938f,.866f)));
        Face.TintColor = FSlateColor(FLinearColor(.78f,.73f,.70f,1.f));
        if (bActive)
        {
            Face.SetResourceObject(Parchment);
            Face.SetUVRegion(FBox2f(FVector2f(.115f,.246f), FVector2f(.887f,.753f)));
            Face.TintColor = FSlateColor(FLinearColor(1.f,.89f,.72f,1.f));
        }
        FButtonStyle Style;
        Style.SetNormal(Face).SetHovered(Face).SetPressed(Face).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
        Button->SetStyle(Style);
        auto* Label = MakeLabel(FName(FString(TEXT("Text_Filter")) + Keys[I]), Labels[I], 14,
            bActive ? FLinearColor(.065f,.027f,.010f) : FLinearColor(.72f,.51f,.30f));
        BP->OnVariableAdded(Label->GetFName());
        auto* Slot = CastChecked<UButtonSlot>(Button->AddChild(Label));
        Slot->SetPadding(FMargin(0));
        Slot->SetHorizontalAlignment(HAlign_Center);
        Slot->SetVerticalAlignment(VAlign_Center);
    }
    auto* List = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("List_MaterialEntries"));
    List->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Add(List, 15, 136, 240, 553);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 172;
}

// Keep the leather frame continuous while registering the four baked wells to the filter row.
int32 AlignMaterialRailArtwork()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* Frame = Tree ? Cast<UImage>(Tree->FindWidget(TEXT("Image_MaterialFrame"))) : nullptr;
    auto* Rail = Frame ? Cast<UCanvasPanel>(Frame->GetParent()) : nullptr;
    auto* Texture = LoadObject<UTexture2D>(nullptr, *(ArchiveArtDirectory / TEXT("Board/T_ArchiveMaterialRail_FourSlots.T_ArchiveMaterialRail_FourSlots")));
    if (!Rail || !Texture) return 174;

    // Atlas pixel boundaries and their matching Y positions in the 290 x 717 rail.
    const float TexY[] = {0, 275, 344, 1984};
    const float RailY[] = {3, 78, 110, 713};
    const FName Names[] = {Frame->GetFName(), TEXT("Image_MaterialFilterStrip"), TEXT("Image_MaterialFrameLower")};
    for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
    {
        auto* Part = Cast<UImage>(Tree->FindWidget(Names[I]));
        if (!Part)
        {
            Part = Tree->ConstructWidget<UImage>(UImage::StaticClass(), Names[I]);
            BP->OnVariableAdded(Part->GetFName());
            Rail->AddChildToCanvas(Part);
        }
        FSlateBrush Brush;
        Brush.SetResourceObject(Texture);
        Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.SetUVRegion(FBox2f(FVector2f(0,TexY[I]/1984.f), FVector2f(1,TexY[I+1]/1984.f)));
        Part->SetBrush(Brush);
        Part->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* Slot = CastChecked<UCanvasPanelSlot>(Part->Slot);
        Slot->SetAnchors(FAnchors(-22.f/290.f, RailY[I]/717.f, 1.f, RailY[I+1]/717.f));
        Slot->SetOffsets(FMargin(0));
        Slot->SetZOrder(-1);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 175;
}

int32 AddBellMaterialButtons()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* List = Tree ? Cast<UVerticalBox>(Tree->FindWidget(TEXT("List_MaterialEntries"))) : nullptr;
    auto* Heading = Tree ? Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_MaterialHeading"))) : nullptr;
    if (!List || !Heading || List->GetChildrenCount() != 0) return 176;

    auto LoadArt = [](const TCHAR* Kind)
    {
        const FString Name = FString(TEXT("T_ArchiveMaterial_")) + Kind;
        return LoadObject<UTexture2D>(nullptr, *(ArchiveArtDirectory / TEXT("MaterialEntries") / (Name + TEXT(".") + Name)));
    };
    auto* Paper = LoadArt(TEXT("Paper"));
    auto* Fact = LoadArt(TEXT("Fact"));
    auto* Event = LoadArt(TEXT("Event"));
    auto* Object = LoadArt(TEXT("Object"));
    if (!Paper || !Fact || !Event || !Object) return 177;

    // The list and future scrollbar share the same reference frame as the filter wells.
    auto* ListSlot = CastChecked<UCanvasPanelSlot>(List->Slot);
    ListSlot->SetAnchors(FAnchors(15.f/290.f,130.f/717.f,243.f/290.f,657.f/717.f));
    ListSlot->SetOffsets(FMargin(0));
    FSlateBrush Face;
    Face.SetResourceObject(Paper);
    Face.DrawAs = ESlateBrushDrawType::Image;
    FSlateBrush Hover = Face;
    Hover.TintColor = FSlateColor(FLinearColor(1.12f,1.08f,1.02f));
    FSlateBrush Pressed = Face;
    Pressed.TintColor = FSlateColor(FLinearColor(.83f,.78f,.71f));
    FButtonStyle Style;
    Style.SetNormal(Face).SetHovered(Hover).SetPressed(Pressed)
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,0));
    struct FEntry { const TCHAR* Id; const TCHAR* Caption; UTexture2D* Icon; float Weight; };
    const FEntry Entries[] = {
        {TEXT("BellWitness"), TEXT("商人在后巷\n听见两声钟响"), Fact, 1.16f},
        {TEXT("PullRope"), TEXT("钟绳被牵动"), Event, 1.f},
        {TEXT("BellRings"), TEXT("发出两声钟响"), Event, 1.f},
        {TEXT("GoToTower"), TEXT("守夜人前往钟楼"), Event, 1.f},
        {TEXT("NorthWind"), TEXT("北风"), Object, 1.f},
        {TEXT("BellTower"), TEXT("钟楼"), Object, 1.f},
        {TEXT("OpenWindow"), TEXT("钟楼窗户\n没有关闭"), Fact, 1.16f},
        {TEXT("RopeWear"), TEXT("钟绳上有\n新近的磨痕"), Fact, 1.16f},
    };
    auto Font = Heading->GetFont();
    Font.Size = 13;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Entries); ++Index)
    {
        const auto& Entry = Entries[Index];
        auto ChildName = [&](const TCHAR* Prefix) { return FName(FString(Prefix) + Entry.Id); };
        auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), ChildName(TEXT("Button_Material")));
        Button->SetStyle(Style);
        auto* Row = List->AddChildToVerticalBox(Button);
        FSlateChildSize Share(ESlateSizeRule::Fill);
        Share.Value = Entry.Weight;
        Row->SetSize(Share);
        Row->SetPadding(FMargin(0,0,0, Index + 1 < UE_ARRAY_COUNT(Entries) ? 5 : 0));
        auto* Content = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), ChildName(TEXT("Row_")));
        Content->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* Inner = CastChecked<UButtonSlot>(Button->AddChild(Content));
        Inner->SetHorizontalAlignment(HAlign_Fill);
        Inner->SetVerticalAlignment(VAlign_Center);
        Inner->SetPadding(FMargin(11,0,6,0));
        auto* Badge = Tree->ConstructWidget<UImage>(UImage::StaticClass(), ChildName(TEXT("Badge_")));
        Badge->SetBrushFromTexture(Entry.Icon);
        FSlateBrush BadgeBrush = Badge->GetBrush();
        BadgeBrush.SetImageSize(FVector2D(36,24));
        Badge->SetBrush(BadgeBrush);
        Content->AddChildToHorizontalBox(Badge)->SetVerticalAlignment(VAlign_Center);
        auto* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ChildName(TEXT("Caption_")));
        Text->SetFont(Font);
        Text->SetColorAndOpacity(FSlateColor(FLinearColor(.065f,.031f,.012f)));
        Text->SetText(FText::FromString(Entry.Caption));
        auto* CaptionSlot = Content->AddChildToHorizontalBox(Text);
        CaptionSlot->SetVerticalAlignment(VAlign_Center);
        CaptionSlot->SetPadding(FMargin(7,0,0,0));
        for (UWidget* Child : TArray<UWidget*>{Button, Content, Badge, Text}) BP->OnVariableAdded(Child->GetFName());
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 178;
}

// Bake the recessed channel into the same leather used by the bottom portion of the rail.
UTexture2D* MakeMaterialRailGroove(UTexture2D* Original)
{
    constexpr int32 W = 793, H = 1984, Start = 344;
    TArray64<uint8> Source;
    if (!Original || Original->Source.GetFormat() != TSF_BGRA8 || Original->Source.GetSizeX() != W ||
        Original->Source.GetSizeY() != H || !Original->Source.GetMipData(Source, 0)) return nullptr;
    // The existing lower frame maps UV rows 344..1984 to rail Y 110..713.
    // Signed distance in rail units gives the channel round ends at both DPI sizes.
    FColor* Pixels = reinterpret_cast<FColor*>(Source.GetData());
    for (int32 Y = Start; Y < H; ++Y)
    {
        const float RailY = 110.f + (Y - Start + .5f) * 603.f / (H - Start);
        for (int32 X = 0; X < W; ++X)
        {
            const float DX = -22.f + (X + .5f) * 312.f / W - 254.f;
            const float DY = RailY - FMath::Clamp(RailY, 134.f, 653.f);
            const float Distance = FMath::Sqrt(DX*DX + DY*DY);
            if (Distance >= 5.6f) continue;
            const float Lip = FMath::Clamp(5.6f - Distance, 0.f, 1.f);
            const float Recess = FMath::Clamp(4.8f - Distance, 0.f, 1.f);
            auto& P = Pixels[Y*W+X];
            const float Light = FMath::Clamp(.45f + .10f*(DX+DY), 0.f, 1.f);
            const FLinearColor Leather = FLinearColor::FromSRGBColor(P);
            const FLinearColor Edge = FMath::Lerp(Leather * .32f, Leather * 2.1f, Light);
            FLinearColor Final = FMath::Lerp(FMath::Lerp(Leather,Edge,Lip),Leather * .28f,Recess);
            Final.A = 1.f;
            P = Final.ToFColorSRGB();
        }
    }
    const FString Name(TEXT("T_ArchiveMaterialRail_LowerGroove"));
    UPackage* Package = CreatePackage(*(ArchiveArtDirectory / TEXT("Board") / Name));
    auto* Texture = NewObject<UTexture2D>(Package, *Name, RF_Public|RF_Standalone);
    Texture->Source.Init(W,H-Start,1,1,TSF_BGRA8,Source.GetData()+W*Start*4);
    Texture->SRGB = true;
    Texture->CompressionSettings = TC_EditorIcon;
    Texture->LODGroup = TEXTUREGROUP_UI;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->PostEditChange();
    FAssetRegistryModule::AssetCreated(Texture);
    return SaveArchiveAsset(Texture) ? Texture : nullptr;
}

int32 AddMaterialScrollGroove()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* List = Tree ? Cast<UVerticalBox>(Tree->FindWidget(TEXT("List_MaterialEntries"))) : nullptr;
    auto* Rail = List ? Cast<UCanvasPanel>(List->GetParent()) : nullptr;
    auto* Frame = Tree ? Cast<UImage>(Tree->FindWidget(TEXT("Image_MaterialFrameLower"))) : nullptr;
    if (!Rail || !Frame || !List->GetChildrenCount() || Tree->FindWidget(TEXT("Scroll_Materials"))) return 179;
    auto* Texture = MakeMaterialRailGroove(Cast<UTexture2D>(Frame->GetBrush().GetResourceObject()));
    if (!Texture) return 180;
    FSlateBrush BakedFrame;
    BakedFrame.SetResourceObject(Texture);
    Frame->SetBrush(BakedFrame);

    auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("Scale_MaterialViewport"));
    auto* Bounds = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_MaterialViewport"));
    auto* Scroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll_Materials"));
    for (UWidget* Widget : TArray<UWidget*>{Scale,Bounds,Scroll}) BP->OnVariableAdded(Widget->GetFName());
    Scale->SetStretch(EStretch::ScaleToFitY);
    Bounds->SetWidthOverride(243);
    Bounds->SetHeightOverride(527);
    auto* Fit = CastChecked<UScaleBoxSlot>(Scale->AddChild(Bounds));
    Fit->SetHorizontalAlignment(HAlign_Fill);
    Fit->SetVerticalAlignment(VAlign_Fill);
    Bounds->AddChild(Scroll);
    auto* Viewport = Rail->AddChildToCanvas(Scale);
    Viewport->SetAnchors(FAnchors(15.f/290.f,130.f/717.f,258.f/290.f,657.f/717.f));
    Viewport->SetOffsets(FMargin(0));

    const FSlateNoResource Nothing;
    FScrollBoxStyle BoxStyle = Scroll->GetWidgetStyle();
    BoxStyle.SetVerticalScrolledContentPadding(FMargin(0)).SetTopShadowBrush(Nothing).SetBottomShadowBrush(Nothing);
    Scroll->SetWidgetStyle(BoxStyle);
    auto Thumb = [](const FColor& Color)
    {
        return FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(Color),3.f,
            FLinearColor::FromSRGBColor(FColor(110,66,31)),.7f,FVector2f(6,6));
    };
    FScrollBarStyle Bar = Scroll->GetWidgetBarStyle();
    Bar.SetVerticalBackgroundImage(Nothing).SetVerticalTopSlotImage(Nothing).SetVerticalBottomSlotImage(Nothing);
    Bar.SetNormalThumbImage(Thumb(FColor(197,149,91))).SetHoveredThumbImage(Thumb(FColor(229,181,115)))
        .SetDraggedThumbImage(Thumb(FColor(185,130,73)));
    Scroll->SetWidgetBarStyle(Bar);
    Scroll->SetScrollbarThickness(FVector2D(6,6));
    Scroll->SetScrollbarPadding(FMargin(8,0,1,0));
    Scroll->SetAlwaysShowScrollbar(true);
    Scroll->SetAllowOverscroll(false);
    Scroll->SetAllowRightClickDragScrolling(false);
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);

    // Give rows intrinsic heights so additional materials can overflow instead of shrinking every card.
    const auto Buttons = List->GetAllChildren();
    for (auto* Button : Buttons)
    {
        const auto* OldSlot = CastChecked<UVerticalBoxSlot>(Button->Slot);
        const float Height = FMath::RoundToFloat(58.f * OldSlot->GetSize().Value);
        const FMargin Padding = OldSlot->GetPadding();
        Button->RemoveFromParent();
        auto* Row = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(FString(TEXT("Height_"))+Button->GetName()));
        BP->OnVariableAdded(Row->GetFName());
        Row->SetHeightOverride(Height);
        Row->AddChild(Button);
        List->AddChildToVerticalBox(Row)->SetPadding(Padding);
    }
    List->RemoveFromParent();
    CastChecked<UScrollBoxSlot>(Scroll->AddChild(List))->SetHorizontalAlignment(HAlign_Fill);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 181;
}

// Assemble the selection insert in slot coordinates. Only sample the opaque paper interior.
int32 FitMaterialFilterInsert()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* All = Tree ? Cast<UButton>(Tree->FindWidget(TEXT("Button_FilterAll"))) : nullptr;
    auto* Paper = LoadObject<UTexture2D>(nullptr, *(ArchiveArtDirectory / TEXT("Labels/T_ArchiveFilterSelected.T_ArchiveFilterSelected")));
    TArray64<uint8> Pixels;
    if (!All || !Paper || Paper->Source.GetFormat()!=TSF_BGRA8 || !Paper->Source.GetMipData(Pixels,0)) return 182;
    const int32 W = 280, H = 160;
    TArray<FColor> Face;
    Face.SetNumUninitialized(W*H);
    const int32 SourceW = Paper->Source.GetSizeX(), SourceH = Paper->Source.GetSizeY();
    for (int32 Y=0; Y<H; ++Y)
    {
        for (int32 X=0; X<W; ++X)
        {
            const int32 SX = (.14f+.72f*(X+.5f)/W)*SourceW;
            const int32 SY = (.13f+.74f*(Y+.5f)/H)*SourceH;
            FColor C = reinterpret_cast<const FColor*>(Pixels.GetData())[SY*SourceW+SX];
            // The well has 13 x 13 chamfers in the original 140 x 69 artwork.
            const float EdgeX = FMath::Min(X+.5f,W-X-.5f);
            const float EdgeY = FMath::Min(Y+.5f,H-Y-.5f);
            const float Coverage = FMath::Clamp((EdgeX/26.f+EdgeY/30.f-1.f)*20.f+.5f,0.f,1.f);
            C.A = FMath::RoundToInt(255*Coverage);
            Face[Y*W+X] = C;
        }
    }
    const FString Name(TEXT("T_ArchiveFilterSlotFace"));
    UPackage* Package = CreatePackage(*(ArchiveArtDirectory / TEXT("Labels") / Name));
    auto* Tex = FindObject<UTexture2D>(Package,*Name);
    if (!Tex) { Tex = NewObject<UTexture2D>(Package,*Name,RF_Public|RF_Standalone); FAssetRegistryModule::AssetCreated(Tex); }
    Tex->Source.Init(W,H,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Face.GetData()));
    Tex->SRGB = true;
    Tex->CompressionSettings = TC_EditorIcon;
    Tex->LODGroup = TEXTUREGROUP_UI;
    Tex->MipGenSettings = TMGS_NoMipmaps;
    Tex->PostEditChange();
    if (!SaveArchiveAsset(Tex)) return 183;
    auto Style = All->GetStyle();
    auto Insert = Style.Normal;
    Insert.SetResourceObject(Tex);
    Style.SetNormal(Insert).SetHovered(Insert).SetPressed(Insert);
    All->SetStyle(Style);
    const TCHAR* Names[] = {TEXT("All"), TEXT("Fact"), TEXT("Event"), TEXT("Object")};
    for (int32 I=0; I<4; ++I)
    {
        auto* B = CastChecked<UButton>(Tree->FindWidget(FName(FString(TEXT("Button_Filter"))+Names[I])));
        auto* Slot = CastChecked<UCanvasPanelSlot>(B->Slot);
        // Register against the texture pixel corners with a half-unit bleed on each edge.
        const float Left = -22.f + (94+155*I)*312.f/793.f - .5f;
        Slot->SetAnchors(FAnchors(Left/290.f,77.5f/717.f,(Left+57.f)/290.f,110.5f/717.f));
        Slot->SetOffsets(FMargin(0));
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status!=BS_Error && SaveArchiveAsset(BP) ? 0 : 184;
}

int32 AddMainlineDesignerLayout()
{
    using namespace ArchiveBoardLayout;
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* Host = Tree ? Tree->FindWidget(TEXT("Host_EvidenceBoard")) : nullptr;
    auto* Parent = Host ? Cast<UCanvasPanel>(Host->GetParent()) : nullptr;
    auto* HostSlot = Host ? Cast<UCanvasPanelSlot>(Host->Slot) : nullptr;
    if (!Parent || !HostSlot || Tree->FindWidget(TEXT("Scale_MainlineLayout"))) return 185;

    auto Import = [](const TCHAR* Filename, const FString& Name) -> UTexture2D*
    {
        const FString Folder = ArchiveArtDirectory / TEXT("Board");
        const FString ObjectPath = (Folder / Name) + TEXT(".") + Name;
        if (auto* Existing = LoadObject<UTexture2D>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
            return Existing;

        auto* Task = NewObject<UAssetImportTask>();
        Task->Filename = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Editor/Slate/ArchiveCompilation") / Filename);
        Task->DestinationPath = Folder;
        Task->DestinationName = Name;
        Task->bAutomated = true;
        FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().ImportAssetTasks({Task});
        auto* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath);
        if (!Texture) return nullptr;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->MipGenSettings = TMGS_NoMipmaps;
        Texture->PostEditChange();
        return SaveArchiveAsset(Texture) ? Texture : nullptr;
    };
    auto* FactArt = Import(TEXT("BoardFact.png"), TEXT("T_ArchiveMainlineFact"));
    auto* FrameArt = Import(TEXT("BoardSlot.png"), TEXT("T_ArchiveMainlineSlot"));
    if (!FactArt || !FrameArt) return 186;

    auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("Scale_MainlineLayout"));
    auto* Bounds = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_MainlineLayout"));
    auto* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_MainlineLayout"));
    for (auto* Widget : {static_cast<UWidget*>(Scale), static_cast<UWidget*>(Bounds), static_cast<UWidget*>(Canvas)})
        BP->OnVariableAdded(Widget->GetFName());

    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetStretchDirection(EStretchDirection::DownOnly);
    Scale->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* DesignerSlot = Parent->AddChildToCanvas(Scale);
    DesignerSlot->SetLayout(HostSlot->GetLayout());
    DesignerSlot->SetZOrder(HostSlot->GetZOrder() + 1);
    Scale->AddChild(Bounds);
    Bounds->SetWidthOverride(Size.X);
    Bounds->SetHeightOverride(Size.Y);
    Bounds->AddChild(Canvas);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        auto* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass(), FName(Names[Index]));
        BP->OnVariableAdded(Image->GetFName());
        Image->SetBrushFromTexture(Index == Start || Index == End ? FactArt : FrameArt);
        auto* Slot = Canvas->AddChildToCanvas(Image);
        const FBox2D Rect = DefaultRect(Index);
        Slot->SetPosition(Rect.Min);
        Slot->SetSize(Rect.GetSize());
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 187;
}

int32 ApplyMainlineReferenceLayout(int32 Item = INDEX_NONE)
{
    using namespace ArchiveBoardLayout;
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* Canvas = Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_MainlineLayout"))) : nullptr;
    if (!Canvas) return 188;

    UCanvasPanelSlot* Slots[Count];
    for (int32 Index = 0; Index < Count; ++Index)
    {
        auto* Widget = Tree->FindWidget(FName(Names[Index]));
        Slots[Index] = Widget && Widget->GetParent() == Canvas ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
        if (!Slots[Index]) return 189;
    }
    if (Item == Middle)
    {
        auto* MiddleSlot = Slots[Middle];
        const auto& Anchors = MiddleSlot->GetAnchors();
        if (Anchors.IsStretchedHorizontal() || Anchors.IsStretchedVertical() || MiddleSlot->GetAutoSize()) return 191;
        auto Origin = [](const UCanvasPanelSlot* Slot)
        {
            return Slot->GetPosition() + Slot->GetAnchors().Minimum * Size - Slot->GetAlignment() * Slot->GetSize();
        };
        const FVector2D LeftEdge = Origin(Slots[Start]) + Slots[Start]->GetSize() * FVector2D(1, .5);
        const FVector2D RightEdge = Origin(Slots[End]) + Slots[End]->GetSize() * FVector2D(0, .5);
        MiddleSlot->SetPosition((LeftEdge + RightEdge) * .5 - Anchors.Minimum * Size
            + (MiddleSlot->GetAlignment() - FVector2D(.5)) * MiddleSlot->GetSize());
    }
    else if (Item == Future)
    {
        auto* Slot = Slots[Future];
        const FAnchors Anchors = Slot->GetAnchors();
        if (Anchors.IsStretchedHorizontal() || Slot->GetAutoSize()) return 191;
        const double Width = Slot->GetSize().X;
        const double AnchorOffset = Anchors.Minimum.X * Size.X - Slot->GetAlignment().X * Width;
        FVector2D Position = Slot->GetPosition();
        Position.X = FMath::Min(DefaultRect(Future).Min.X, Size.X + RightClearance - Width - 8) - AnchorOffset;
        Slot->SetPosition(Position);
    }
    else
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FBox2D Rect = DefaultRect(Index);
            Slots[Index]->SetAnchors(FAnchors(0, 0));
            Slots[Index]->SetAlignment(FVector2D::ZeroVector);
            Slots[Index]->SetAutoSize(false);
            Slots[Index]->SetPosition(Rect.Min);
            Slots[Index]->SetSize(Rect.GetSize());
        }
    }
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 190;
}

int32 AddFourArchiveCards()
{
    auto* Card = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveEventCard.WBP_ArchiveEventCard")));
    auto* Desk = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveDesk.WBP_ArchiveDesk")));
    auto* List = Desk ? Cast<UVerticalBox>(Desk->WidgetTree->FindWidget(TEXT("List_EventPage"))) : nullptr;
    if (!Card || !List || List->GetChildrenCount()) return 101;
    TArray<UTexture2D*> Papers;
    for (int32 Index = 1; Index <= 4; ++Index)
    {
        const FString Name = FString::Printf(TEXT("T_ArchiveEventCard_Gold_%d"), Index);
        auto* Task = NewObject<UAssetImportTask>();
        Task->Filename = FString::Printf(TEXT("C:/Users/DULEOLK/OneDrive/桌面/新建文件夹 (2)/gold-card-%d.png"), Index);
        Task->DestinationPath = ArchiveArtDirectory / TEXT("Cards");
        Task->DestinationName = Name;
        Task->bAutomated = true;
        Task->bSave = false;
        FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().ImportAssetTasks({Task});
        auto* Texture = LoadObject<UTexture2D>(nullptr, *((Task->DestinationPath / Name) + TEXT(".") + Name));
        if (!Texture) return 102;
        Texture->CompressionSettings = TC_EditorIcon;
        Texture->LODGroup = TEXTUREGROUP_UI;
        Texture->SRGB = true;
        Texture->PostEditChange();
        if (!SaveArchiveAsset(Texture)) return 103;
        Papers.Add(Texture);
    }
    Card->ParentClass = UArchiveEventCardWidget::StaticClass();
    for (const TCHAR* Name : {TEXT("Text_EventTitle"), TEXT("Text_EventStatus")})
    {
        auto* Text = Cast<UTextBlock>(Card->WidgetTree->FindWidget(Name));
        if (!Text) return 104;
        Text->SetText(FText::GetEmpty());
    }
    auto* Button = Cast<UButton>(Card->WidgetTree->FindWidget(TEXT("Button_Event")));
    auto* Size = Cast<USizeBox>(Card->WidgetTree->RootWidget);
    if (!Button || !Size) return 105;
    Size->SetMinDesiredHeight(0.f);
    FButtonStyle Style = Button->GetStyle();
    for (FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled})
    {
        Brush->SetResourceObject(Papers[0]);
        Brush->DrawAs = ESlateBrushDrawType::Image;
        Brush->TintColor = FSlateColor(FLinearColor::White);
    }
    Button->SetStyle(Style);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Card);
    FKismetEditorUtilities::CompileBlueprint(Card);
    if (Card->Status == BS_Error) return 106;
    CastChecked<UArchiveEventCardWidget>(Card->GeneratedClass->GetDefaultObject())->CardTexture = Papers[0];
    if (!SaveArchiveAsset(Card)) return 107;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FName Name(*FString::Printf(TEXT("EventCard_%d"), Index + 1));
        auto* Instance = Desk->WidgetTree->ConstructWidget<UArchiveEventCardWidget>(TSubclassOf<UArchiveEventCardWidget>(Card->GeneratedClass.Get()), Name);
        Instance->CardTexture = Papers[Index];
        Desk->OnVariableAdded(Name);
        auto* Slot = List->AddChildToVerticalBox(Instance);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetHorizontalAlignment(HAlign_Fill);
        Slot->SetVerticalAlignment(VAlign_Fill);
        Slot->SetPadding(FMargin(0, 0, 0, Index == 3 ? 0 : 14));
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Desk);
    FKismetEditorUtilities::CompileBlueprint(Desk);
    return Desk->Status != BS_Error && SaveArchiveAsset(Desk) ? 0 : 108;
}

int32 VerifyFourArchiveCards()
{
    auto* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk.WBP_ArchiveDesk_C"));
    auto* Desk = Class ? NewObject<UUserWidget>(GetTransientPackage(), Class) : nullptr;
    if (!Desk || !Desk->Initialize()) return 110;
    Desk->TakeWidget();
    auto* List = Cast<UVerticalBox>(Desk->WidgetTree->FindWidget(TEXT("List_EventPage")));
    if (!List || List->GetChildrenCount() != 4) return 111;
    TSet<UTexture2D*> Unique;
    for (UWidget* Child : List->GetAllChildren())
    {
        auto* Card = Cast<UArchiveEventCardWidget>(Child);
        if (!Card || !Card->CardTexture) return 112;
        Card->TakeWidget();
        auto* Button = Cast<UButton>(Card->WidgetTree->FindWidget(TEXT("Button_Event")));
        if (!Button || Button->GetStyle().Normal.GetResourceObject() != Card->CardTexture) return 113;
        Unique.Add(Card->CardTexture);
        UE_LOG(LogTemp, Display, TEXT("ArchiveFourCards: runtime %s brush=%s"), *Card->GetName(), *Card->CardTexture->GetPathName());
    }
    UE_LOG(LogTemp, Display, TEXT("ArchiveFourCards: unique runtime backgrounds %d/4"), Unique.Num());
    return Unique.Num() == 4 ? 0 : 114;
}

int32 BuildArchiveEmptyState()
{
    auto* Empty = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveWorkspaceEmpty.WBP_ArchiveWorkspaceEmpty")));
    auto* Desk = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveDesk.WBP_ArchiveDesk")));
    auto* Root = Empty ? Cast<UCanvasPanel>(Empty->WidgetTree->RootWidget) : nullptr;
    auto* Host = Desk ? Cast<UCanvasPanel>(Desk->WidgetTree->FindWidget(TEXT("Canvas_WorkspaceContent"))) : nullptr;
    auto* Label = Empty ? Cast<UTextBlock>(Empty->WidgetTree->FindWidget(TEXT("Text_EmptyPrompt"))) : nullptr;
    if (!Root || !Host || !Label || Host->GetChildrenCount() || Empty->WidgetTree->FindWidget(TEXT("Image_EmptyArtwork"))) return 120;
    auto* Task = NewObject<UAssetImportTask>();
    Task->Filename = TEXT("C:/Users/DULEOLK/Downloads/ChatGPT 图像 2026年11月19日 16_17_17.png");
    Task->DestinationPath = ArchiveArtDirectory / TEXT("EmptyState");
    Task->DestinationName = TEXT("T_ArchiveEmpty_Quill");
    Task->bAutomated = true;
    FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().ImportAssetTasks({Task});
    auto* Texture = LoadObject<UTexture2D>(nullptr, *((Task->DestinationPath / Task->DestinationName) + TEXT(".") + Task->DestinationName));
    if (!Texture) return 121;
    Texture->CompressionSettings = TC_EditorIcon;
    Texture->LODGroup = TEXTUREGROUP_UI;
    Texture->SRGB = true;
    Texture->PostEditChange();
    if (!SaveArchiveAsset(Texture)) return 122;
    auto* Image = Empty->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_EmptyArtwork"));
    Empty->OnVariableAdded(Image->GetFName());
    Image->SetBrushFromTexture(Texture);
    Image->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* ImageSlot = Root->AddChildToCanvas(Image);
    ImageSlot->SetAnchors(FAnchors(.16f, .12f, .84f, .755f));
    ImageSlot->SetOffsets(FMargin(0));
    Label->SetText(FText::FromString(TEXT("选择一个事件")));
    FSlateFontInfo Font = Label->GetFont();
    Font.Size = 32;
    Font.LetterSpacing = 100;
    Label->SetFont(Font);
    Label->SetJustification(ETextJustify::Center);
    Label->SetColorAndOpacity(FSlateColor(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("E2BD86")))));
    auto* LabelSlot = CastChecked<UCanvasPanelSlot>(Label->Slot);
    LabelSlot->SetAnchors(FAnchors(.26f, .505f, .70f, .57f));
    LabelSlot->SetOffsets(FMargin(0));
    LabelSlot->SetZOrder(1);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Empty);
    FKismetEditorUtilities::CompileBlueprint(Empty);
    if (Empty->Status == BS_Error || !SaveArchiveAsset(Empty)) return 123;
    auto* Instance = Desk->WidgetTree->ConstructWidget<UUserWidget>(TSubclassOf<UUserWidget>(Empty->GeneratedClass.Get()), TEXT("Workspace_Empty"));
    Desk->OnVariableAdded(Instance->GetFName());
    auto* Slot = Host->AddChildToCanvas(Instance);
    Slot->SetAnchors(FAnchors(0, 0, 1, 1));
    Slot->SetOffsets(FMargin(0));
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Desk);
    FKismetEditorUtilities::CompileBlueprint(Desk);
    return Desk->Status != BS_Error && SaveArchiveAsset(Desk) ? 0 : 124;
}

void SetArchiveCardSize(UWidgetBlueprint* BP)
{
    auto* Tree = BP->WidgetTree.Get();
    auto* Content = Tree->RootWidget.Get();
    auto* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_EventCard"));
    BP->OnVariableAdded(Size->GetFName());
    Size->SetMinDesiredHeight(116.f);
    Size->SetContent(Content);
    Tree->RootWidget = Size;
}

int32 SetSavedArchiveCardSize()
{
    const FString Path = ArchiveWidgetDirectory / TEXT("WBP_ArchiveEventCard");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveEventCard")));
    if (!BP || !BP->WidgetTree || !Cast<UCanvasPanel>(BP->WidgetTree->RootWidget)) return 96;
    SetArchiveCardSize(BP);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 97;
}

int32 BuildArchiveParts()
{
    const TCHAR* Names[] = {
        TEXT("WBP_ArchiveEventCard"), TEXT("WBP_ArchiveWorkspaceEmpty"), TEXT("WBP_ArchiveWorkspaceOrganizing")
    };
    auto* Font = LoadObject<UFont>(nullptr, TEXT("/Game/Text/ZiXinFangAnHeiGeTeTi-2_Font.ZiXinFangAnHeiGeTeTi-2_Font"));
    const FString PaperName = TEXT("exec-76b53ac8-9073-4570-8d5a-abd5ed5b4825");
    auto* Paper = LoadObject<UTexture2D>(nullptr, *((ArchiveArtDirectory / TEXT("Labels") / PaperName) + TEXT(".") + PaperName));
    if (!Font || !Paper) return 80;
    for (const TCHAR* Name : Names)
    {
        if (FPackageName::DoesPackageExist(ArchiveWidgetDirectory / Name)) return 81;
    }

    const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("E2BD86")));
    const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("321C11")));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        const FString Path = ArchiveWidgetDirectory / Names[Index];
        auto* BP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(UUserWidget::StaticClass(),
            CreatePackage(*Path), Names[Index], BPTYPE_Normal, UWidgetBlueprint::StaticClass(),
            UWidgetBlueprintGeneratedClass::StaticClass()));
        if (!BP) return 82;
        auto* Tree = BP->WidgetTree.Get();
        auto* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_Root"));
        Tree->RootWidget = Root;
        BP->OnVariableAdded(Root->GetFName());

        auto Place = [BP](UCanvasPanel* Parent, UWidget* Widget, const FAnchors& Anchors)
        {
            BP->OnVariableAdded(Widget->GetFName());
            auto* Slot = Parent->AddChildToCanvas(Widget);
            Slot->SetAnchors(Anchors);
            Slot->SetOffsets(FMargin(0));
        };
        auto Label = [Tree, Font, &Place](UCanvasPanel* Parent, const TCHAR* Name, const TCHAR* Value,
            float Size, FLinearColor Color, const FAnchors& Anchors, bool bCentered)
        {
            auto* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
            Text->bIsVariable = true;
            Text->SetText(FText::FromString(Value));
            Text->SetFont(FSlateFontInfo(Font, Size));
            Text->SetColorAndOpacity(FSlateColor(Color));
            Text->SetJustification(bCentered ? ETextJustify::Center : ETextJustify::Left);
            Text->SetAutoWrapText(true);
            Text->SetVisibility(ESlateVisibility::HitTestInvisible);
            Place(Parent, Text, Anchors);
        };
        auto Panel = [Tree, &Place](UCanvasPanel* Parent, const TCHAR* Name, const FAnchors& Anchors)
        {
            auto* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
            Canvas->bIsVariable = true;
            Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
            Place(Parent, Canvas, Anchors);
            return Canvas;
        };

        if (Index == 0)
        {
            auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_Event"));
            Button->bIsVariable = true;
            FSlateBrush Background;
            Background.SetResourceObject(Paper);
            Background.DrawAs = ESlateBrushDrawType::Image;
            FSlateBrush Hovered = Background;
            Hovered.TintColor = FSlateColor(FLinearColor(1.f, .91f, .74f));
            FButtonStyle Style = Button->GetStyle();
            Style.SetNormal(Background).SetHovered(Hovered).SetPressed(Hovered);
            Style.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
            Button->SetStyle(Style);
            Place(Root, Button, FAnchors(0, 0, 1, 1));
            SetArchiveCardSize(BP);
            auto* Content = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas_CardContent"));
            BP->OnVariableAdded(Content->GetFName());
            Content->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* Slot = CastChecked<UButtonSlot>(Button->AddChild(Content));
            Slot->SetPadding(FMargin(0));
            Slot->SetHorizontalAlignment(HAlign_Fill);
            Slot->SetVerticalAlignment(VAlign_Fill);
            auto* Icon = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_EventIcon"));
            Icon->bIsVariable = true;
            Icon->SetVisibility(ESlateVisibility::Hidden);
            Place(Content, Icon, FAnchors(.10f, .18f, .32f, .82f));
            Label(Content, TEXT("Text_EventTitle"), TEXT("北境来的钟"), 22, Ink, FAnchors(.36f, .28f, .90f, .63f), false);
            Label(Content, TEXT("Text_EventStatus"), TEXT("待记录"), 16, Ink, FAnchors(.36f, .59f, .90f, .82f), false);
        }
        else if (Index == 1)
        {
            Label(Root, TEXT("Text_EmptyPrompt"), TEXT("先选一件今天的事"), 32, Gold,
                FAnchors(.22f, .46f, .78f, .58f), true);
        }
        else
        {
            Label(Root, TEXT("Text_CurrentEvent"), TEXT("北境来的钟"), 32, Gold,
                FAnchors(.10f, .07f, .90f, .19f), true);
            Panel(Root, TEXT("Canvas_EventOverview"), FAnchors(.06f, .22f, .38f, .90f));
            auto* Choices = Panel(Root, TEXT("Canvas_EvidenceChoices"), FAnchors(.44f, .22f, .94f, .90f));
            Label(Choices, TEXT("Text_ChoicePrompt"), TEXT("先记下哪条见闻？"), 24, Gold,
                FAnchors(0, 0, 1, .17f), true);
            Panel(Choices, TEXT("Canvas_ChoiceContent"), FAnchors(0, .20f, 1, 1));
        }

        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status == BS_Error || !BP->GeneratedClass || !SaveArchiveAsset(BP)) return 83;
        UE_LOG(LogTemp, Display, TEXT("ArchiveParts: created %s"), *Path);
    }
    return 0;
}

int32 MoveArchiveTextures(bool bOrganizingDeskArt = false)
{
    struct FTextureMove { const TCHAR* Name; const TCHAR* Folder; const TCHAR* NewName = nullptr; };
    const FTextureMove OriginalMoves[] = {
        {TEXT("01-botanical-paper"), TEXT("Decorations")}, {TEXT("02-hemp-rope"), TEXT("Decorations")},
        {TEXT("03-map-corner"), TEXT("Decorations")}, {TEXT("地图纸_横向"), TEXT("Decorations")},
        {TEXT("黑色玻璃墨水瓶_透明背景"), TEXT("Decorations")}, {TEXT("红线木线轴"), TEXT("Decorations")},
        {TEXT("融蜡烛台_透明背景"), TEXT("Decorations")},
        {TEXT("倾斜视角古旧皮革记录本"), TEXT("Book")},
        {TEXT("ChatGPT_图像_2026年11月16日_19_11_17"), TEXT("Board")},
        {TEXT("ChatGPT_图像_2026年11月17日_17_07_33"), TEXT("Labels")},
        {TEXT("exec-76b53ac8-9073-4570-8d5a-abd5ed5b4825"), TEXT("Labels")},
        {TEXT("ChatGPT_图像_2026年11月17日_17_07_44"), TEXT("Dividers")},
        {TEXT("exec-f0efdc5f-44f3-47c4-aae3-18c68b63031d"), TEXT("Dividers")}
    };
    const FTextureMove OrganizingMoves[] = {
        {TEXT("bottom-status-panel"), TEXT("Board"), TEXT("T_ArchiveFooter_StatusPanel")},
        {TEXT("ChatGPT_图像_2026年11月30日_13_28_29"), TEXT("Board"), TEXT("T_ArchivePanel_LeatherFrame")},
        {TEXT("ChatGPT_图像_2026年11月30日_15_11_09"), TEXT("Board"), TEXT("T_ArchivePanel_DarkInset")},
        {TEXT("copper-divider"), TEXT("Dividers"), TEXT("T_ArchiveDivider_Copper")},
        {TEXT("materials-box-clean-42"), TEXT("MaterialEntries"), TEXT("T_ArchiveMaterials_BoxIcon")},
        {TEXT("title-accent-clean-288"), TEXT("Labels"), TEXT("T_ArchiveHeading_Accent")}
    };
    const TArrayView<const FTextureMove> Moves = bOrganizingDeskArt
        ? MakeArrayView(OrganizingMoves) : MakeArrayView(OriginalMoves);

    IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    Registry.ScanPathsSynchronous({ArchiveWidgetDirectory}, true);
    TArray<FAssetRenameData> Renames;
    TArray<UTexture2D*> Textures;
    TSet<UWidgetBlueprint*> ReferencingWidgets;
    for (const auto& Move : Moves)
    {
        const FString OldPackage = ArchiveWidgetDirectory / Move.Name;
        const FString Destination = ArchiveArtDirectory / Move.Folder;
        const FString NewName = Move.NewName ? Move.NewName : Move.Name;
        const FString NewPackage = Destination / NewName;
        if (bOrganizingDeskArt && FPackageName::DoesPackageExist(NewPackage))
        {
            const auto Existing = Registry.GetAssetByObjectPath(FSoftObjectPath(NewPackage + TEXT(".") + NewName));
            if (Existing.AssetClassPath == UTexture2D::StaticClass()->GetClassPathName())
                continue;
        }
        auto* Texture = LoadObject<UTexture2D>(nullptr, *(OldPackage + TEXT(".") + Move.Name));
        if (!Texture || FPackageName::DoesPackageExist(NewPackage))
        {
            UE_LOG(LogTemp, Error, TEXT("ArchiveArt: could not move %s to %s"), *OldPackage, *NewPackage);
            return 90;
        }
        TArray<FName> Referencers;
        Registry.GetReferencers(FName(*OldPackage), Referencers);
        for (const FName Ref : Referencers)
        {
            const FString RefPath = Ref.ToString();
            if (!RefPath.StartsWith(ArchiveWidgetDirectory + TEXT("/")))
            {
                UE_LOG(LogTemp, Error, TEXT("ArchiveArt: unexpected referencer %s for %s"), *RefPath, *OldPackage);
                return 91;
            }
            auto* RefWidget = LoadObject<UWidgetBlueprint>(nullptr, *RefPath);
            if (!RefWidget) return 92;
            ReferencingWidgets.Add(RefWidget);
        }
        Textures.Add(Texture);
        Renames.Emplace(TWeakObjectPtr<UObject>(Texture), Destination, NewName);
    }

    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    if (!Renames.IsEmpty() && !AssetTools.RenameAssets(Renames)) return 93;
    for (UTexture2D* Texture : Textures)
    {
        if (!SaveArchiveAsset(Texture)) return 94;
        UE_LOG(LogTemp, Display, TEXT("ArchiveArt: moved %s"), *Texture->GetPathName());
    }
    for (UWidgetBlueprint* Widget : ReferencingWidgets)
    {
        FBlueprintEditorUtils::MarkBlueprintAsModified(Widget);
        FKismetEditorUtilities::CompileBlueprint(Widget);
        if (Widget->Status == BS_Error || !SaveArchiveAsset(Widget)) return 95;
    }
    TArray<UObjectRedirector*> Redirectors;
    for (const auto& Move : Moves)
    {
        const FString OldPackage = ArchiveWidgetDirectory / Move.Name;
        if (FPackageName::DoesPackageExist(OldPackage))
        {
            if (auto* Redirector = FindObject<UObjectRedirector>(nullptr, *(OldPackage + TEXT(".") + Move.Name)))
            {
                Redirectors.Add(Redirector);
            }
        }
    }
    if (!Redirectors.IsEmpty())
    {
        if (bOrganizingDeskArt)
            AssetTools.FixupReferencers(Redirectors, false, ERedirectFixupMode::LeaveFixedUpRedirectors);
        else
            AssetTools.FixupReferencers(Redirectors, false);
    }
    UE_LOG(LogTemp, Display, TEXT("ArchiveArt: %d textures, %d widget referencers"), Textures.Num(), ReferencingWidgets.Num());
    return 0;
}

int32 MatchDeskDividers()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    if (!BP || !BP->WidgetTree) return 70;
    auto* Tree = BP->WidgetTree.Get();
    auto* Header = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_EventHeading")));
    auto* Footer = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_PendingCount")));
    auto* HeaderBox = Tree->FindWidget(TEXT("Panel_EventHeader"));
    auto* Region = Tree->FindWidget(TEXT("Region_EventPages"));
    if (!Header || !Footer || !HeaderBox || !Region || Header->GetParent() != HeaderBox
        || HeaderBox->GetParent() != Region || Footer->GetParent() != Region)
    {
        return 71;
    }

    UImage* Upper = nullptr;
    UImage* Lower = nullptr;
    for (UWidget* Widget : Header->GetAllChildren())
    {
        auto* Image = Cast<UImage>(Widget);
        const UObject* Resource = Image ? Image->GetBrush().GetResourceObject() : nullptr;
        if (!Resource) continue;
        for (UWidget* LowerWidget : Footer->GetAllChildren())
        {
            auto* Candidate = Cast<UImage>(LowerWidget);
            if (Candidate && Candidate->GetBrush().GetResourceObject() == Resource)
            {
                if (Upper || Lower) return 72;
                Upper = Image;
                Lower = Candidate;
            }
        }
    }
    auto* UpperSlot = Upper ? Cast<UCanvasPanelSlot>(Upper->Slot) : nullptr;
    auto* LowerSlot = Lower ? Cast<UCanvasPanelSlot>(Lower->Slot) : nullptr;
    const auto* RegionSlot = Cast<UCanvasPanelSlot>(Region->Slot);
    const auto* HeaderSlot = Cast<UCanvasPanelSlot>(HeaderBox->Slot);
    const auto* FooterSlot = Cast<UCanvasPanelSlot>(Footer->Slot);
    auto IsRelative = [](const UCanvasPanelSlot* Slot)
    {
        return Slot && Slot->GetOffsets() == FMargin(0) && !Slot->GetAutoSize()
            && Slot->GetAnchors().IsStretchedVertical() && Slot->GetAnchors().IsStretchedHorizontal();
    };
    if (!UpperSlot || !LowerSlot || !IsRelative(RegionSlot) || !IsRelative(HeaderSlot) || !IsRelative(FooterSlot)
        || LowerSlot->GetAutoSize() || UpperSlot->GetAutoSize())
    {
        return 73;
    }

    const FAnchors Parent = RegionSlot->GetAnchors();
    const FAnchors Top = HeaderSlot->GetAnchors();
    const FAnchors Bottom = FooterSlot->GetAnchors();
    const FVector2D TopSpan = Top.Maximum - Top.Minimum;
    const FVector2D BottomSpan = Bottom.Maximum - Bottom.Minimum;
    const double RegionHeight = 1080.0 * (Parent.Maximum.Y - Parent.Minimum.Y);
    auto CenterY = [](const FAnchorData& Layout, double Height)
    {
        if (Layout.Anchors.IsStretchedVertical())
        {
            return .5 * (Height * (Layout.Anchors.Minimum.Y + Layout.Anchors.Maximum.Y)
                + Layout.Offsets.Top - Layout.Offsets.Bottom);
        }
        return Height * Layout.Anchors.Minimum.Y + Layout.Offsets.Top
            + (.5 - Layout.Alignment.Y) * Layout.Offsets.Bottom;
    };

    const double OldCenterY = CenterY(UpperSlot->GetLayout(), TopSpan.Y * RegionHeight)
        + Upper->GetRenderTransform().Translation.Y;
    FAnchorData Match = LowerSlot->GetLayout();
    Match.Anchors.Minimum = (Bottom.Minimum + Match.Anchors.Minimum * BottomSpan - Top.Minimum) / TopSpan;
    Match.Anchors.Maximum = (Bottom.Minimum + Match.Anchors.Maximum * BottomSpan - Top.Minimum) / TopSpan;
    const double NewCenterY = CenterY(Match, TopSpan.Y * RegionHeight)
        + Lower->GetRenderTransform().Translation.Y;
    const double Shift = (OldCenterY - NewCenterY) / (TopSpan.Y * RegionHeight);
    Match.Anchors.Minimum.Y += Shift;
    Match.Anchors.Maximum.Y += Shift;

    Upper->SetBrush(Lower->GetBrush());
    Upper->SetColorAndOpacity(Lower->GetColorAndOpacity());
    Upper->SetRenderTransform(Lower->GetRenderTransform());
    Upper->SetRenderTransformPivot(Lower->GetRenderTransformPivot());
    UpperSlot->SetLayout(Match);

    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass) return 74;

    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 75;
    UE_LOG(LogTemp, Display, TEXT("DeskDividers: %s matches %s, upper center Y=%.2f"),
        *Upper->GetName(), *Lower->GetName(), OldCenterY);
    return 0;
}

int32 ArrangeDeskLabels()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    if (!BP || !BP->WidgetTree) return 61;
    auto* Tree = BP->WidgetTree.Get();
    auto* Root = Cast<UCanvasPanel>(Tree->RootWidget);
    auto* Shadow = Tree->FindWidget(TEXT("Shadow_RecordBook"));
    auto* Events = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Region_EventPages")));
    auto* Header = Cast<UVerticalBox>(Tree->FindWidget(TEXT("Panel_EventHeader")));
    auto* Today = Cast<UTextBlock>(Tree->FindWidget(TEXT("TextBlock_0")));
    auto* Date = Cast<UTextBlock>(Tree->FindWidget(TEXT("TextBlock_1")));
    auto* Count = Cast<UTextBlock>(Tree->FindWidget(TEXT("TextBlock_2")));
    auto* HeaderRule = Cast<UImage>(Tree->FindWidget(TEXT("Image_12")));
    auto* HeaderPlate = Cast<UImage>(Tree->FindWidget(TEXT("Image_13")));
    auto* FooterRule = Cast<UImage>(Tree->FindWidget(TEXT("Image_14")));
    auto* DateRule = Cast<UImage>(Tree->FindWidget(TEXT("Image_15")));
    auto* FooterPlate = Cast<UImage>(Tree->FindWidget(TEXT("Image_16")));
    if (!Root || !Shadow || !Events || !Header || Header->GetChildrenCount() != 0
        || Tree->FindWidget(TEXT("Canvas_RecordDate")) || Tree->FindWidget(TEXT("Canvas_PendingCount"))) return 62;

    for (UWidget* Widget : TArray<UWidget*>{Today, Date, Count, HeaderRule, HeaderPlate, FooterRule, DateRule, FooterPlate})
    {
        if (!Widget || Widget->GetParent() != Shadow) return 63;
    }

    auto MakeCanvas = [BP, Tree](const TCHAR* Name)
    {
        auto* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
        BP->OnVariableAdded(Canvas->GetFName());
        Canvas->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Canvas;
    };
    auto Place = [](UCanvasPanel* Parent, UWidget* Widget, FAnchors Bounds, int32 Order)
    {
        Widget->RemoveFromParent();
        Widget->SetRenderTransform(FWidgetTransform());
        auto* Slot = Parent->AddChildToCanvas(Widget);
        Slot->SetAnchors(Bounds);
        Slot->SetOffsets(FMargin(0));
        Slot->SetZOrder(Order);
    };

    auto* HeaderCanvas = MakeCanvas(TEXT("Canvas_EventHeading"));
    Header->AddChildToVerticalBox(HeaderCanvas)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Footer = MakeCanvas(TEXT("Canvas_PendingCount"));
    Place(Events, Footer, FAnchors(0, .84f, 1, 1), 1);
    auto* DateCanvas = MakeCanvas(TEXT("Canvas_RecordDate"));
    Place(Root, DateCanvas, FAnchors(.245f, 0, .54f, .081f), 4);

    Place(HeaderCanvas, HeaderPlate, FAnchors(-.03f, -.08f, 1.03f, .97f), 0);
    Place(HeaderCanvas, HeaderRule, FAnchors(.05f, .51f, .95f, 1.39f), 0);
    Place(HeaderCanvas, Today, FAnchors(0, .20f, 1, .79f), 1);
    Place(Footer, FooterRule, FAnchors(.05f, -.36f, .95f, .43f), 0);
    Place(Footer, FooterPlate, FAnchors(-.01f, .06f, 1.01f, 1.13f), 0);
    Place(Footer, Count, FAnchors(0, .37f, 1, .88f), 1);
    Place(DateCanvas, DateRule, FAnchors(-.035f, -.47f, .91f, 1.50f), 0);
    Place(DateCanvas, Date, FAnchors(0, .12f, 1, .70f), 1);

    for (UTextBlock* Label : {Today, Count, Date})
    {
        FSlateFontInfo Font = Label->GetFont();
        const bool bDate = Label == Date;
        Font.Size = bDate ? 32.f : (Label == Today ? 27.f : 26.f);
        Font.LetterSpacing = bDate ? 110 : 35;
        Label->SetFont(Font);
        Label->SetJustification(bDate ? ETextJustify::Left : ETextJustify::Center);
        Label->SetMargin(FMargin(0));
    }
    Date->SetColorAndOpacity(FSlateColor(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("E2BD86")))));
    Date->SetShadowOffset(FVector2D(1, 2));
    Date->SetShadowColorAndOpacity(FLinearColor(.025f, .012f, .005f, .8f));
    Date->bIsVariable = true;
    Count->bIsVariable = true;

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass) return 64;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args) ? 0 : 65;
}

int32 RenderArchiveDesk(const FString& Suffix, bool bVerifyCardInteraction = false)
{
    auto* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk.WBP_ArchiveDesk_C"));
    auto* Desk = Class ? NewObject<UUserWidget>(GetTransientPackage(), Class) : nullptr;
    if (!Desk || !Desk->Initialize() || !FSlateApplication::IsInitialized()) return 66;

    const FVector2D Size(1920, 1080);
    const auto Window = SNew(SVirtualWindow).Size(Size);
    Window->SetContent(Desk->TakeWidget());
    FHittestGrid HitGrid;
    FWidgetRenderer Renderer(true);
    // Slate already applies display gamma. Store those bytes directly for the color comparison.
    auto* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, true);
    if (!Target) return 67;
    FAssetCompilingManager::Get().FinishAllCompilation();
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    ON_SCOPE_EXIT { FSlateApplication::Get().UnregisterVirtualWindow(Window); };
    auto Draw = [&](float Delta = .016f)
    {
        Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Size, Delta);
        FlushRenderingCommands();
    };
    auto Capture = [&](const FString& Name, TArray<FColor>* Copy = nullptr)
    {
        Draw();
        TArray<FColor> Pixels;
        const FString Filename = FPaths::ProjectLogDir() / (Name + TEXT(".bmp"));
        if (!Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)
            || !FFileHelper::CreateBitmap(*Filename, 1920, 1080, Pixels.GetData())) return false;
        if (Copy) *Copy = MoveTemp(Pixels);
        return true;
    };
    Draw();
    if (!bVerifyCardInteraction) return Capture(TEXT("ArchiveDeskLabels-") + Suffix) ? 0 : 68;
    TArray<FColor> RestPixels;
    if (!Capture(TEXT("ArchiveCard-Rest"), &RestPixels)) return 68;
    auto* List = Cast<UVerticalBox>(Desk->WidgetTree->FindWidget(TEXT("List_EventPage")));
    if (!List || List->GetChildrenCount() != 4) return 140;
    auto Advance = [&](int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
            Draw(.08f);
    };
    FVector2D CardSize = FVector2D::ZeroVector;
    auto Height = [](const TSharedRef<SWidget>& Surface)
    {
        return Surface->GetChildren()->GetChildAt(0)->GetRenderTransform()
            .Get(FSlateRenderTransform()).GetTranslation().Y;
    };
    for (int32 Index = 0; Index < 4; ++Index)
    {
        auto* Card = CastChecked<UArchiveEventCardWidget>(List->GetChildAt(Index));
        auto* Button = CastChecked<UButton>(Card->WidgetTree->FindWidget(TEXT("Button_Event")));
        const auto SlateButton = StaticCastSharedRef<SButton>(Button->TakeWidget());
        const auto Surface = SlateButton->GetChildren()->GetChildAt(0);
        const FGeometry Geometry = SlateButton->GetCachedGeometry();
        if (Index == 0) CardSize = Geometry.GetLocalSize();
        if (!Geometry.GetLocalSize().Equals(CardSize, .05f)) return 150;
        const FVector2D Point = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
        FWidgetPath Path(HitGrid.GetBubblePath(Point, 0.f, false));
        if (!Path.ContainsWidget(&SlateButton.Get())) return 141;
        const FPointerEvent Up(0, Point, Point, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
        SlateButton->OnMouseEnter(Geometry, Up);
        Draw();
        if (Height(Surface) >= 0 || Height(Surface) <= -1.f) return 147;

        Advance(10);
        if (Height(Surface) > -2.4f) return 142;
        if (Index == 0)
        {
            TArray<FColor> HoverPixels;
            if (!Capture(TEXT("ArchiveCard-Hover"), &HoverPixels)) return 68;
            const auto Bounds = Geometry.GetRenderBoundingRect();
            int32 Darkened = 0;
            for (int32 Y = FMath::CeilToInt(Bounds.Bottom); Y < Bounds.Bottom + 6; ++Y)
                for (int32 X = FMath::CeilToInt(Bounds.Left + 12); X < Bounds.Right - 12; ++X)
                {
                    const int32 Pixel = Y * 1920 + X;
                    if (HoverPixels.IsValidIndex(Pixel) && HoverPixels[Pixel].R + 2 < RestPixels[Pixel].R) ++Darkened;
                }
            UE_LOG(LogTemp, Display, TEXT("Archive card lower shadow: %d darker board pixels below hit bounds"), Darkened);
            if (Darkened < 32) return 148;
        }
        const FPointerEvent Down(0, Point, Point, {EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
        FSlateApplication::Get().RoutePointerDownEvent(Path, Down);
        Advance(5);
        if (Height(Surface) < -.6f) return 143;
        if (Index == 0 && !Capture(TEXT("ArchiveCard-Pressed"))) return 68;
        FSlateApplication::Get().RoutePointerUpEvent(Path, Up);
        float ReleaseHeight = Height(Surface);
        for (int32 Frame = 0; Frame < 20; ++Frame)
        {
            Draw();
            const float NextHeight = Height(Surface);
            if (NextHeight > ReleaseHeight + .001f || NextHeight < -2.501f) return 154;
            ReleaseHeight = NextHeight;
        }
        Advance(18);
        if (!SlateButton->IsHovered() || Height(Surface) > -2.4f) return 144;
        SlateButton->OnMouseLeave(Up);
        Advance(18);
        if (!FMath::IsNearlyZero(Height(Surface), .02f)) return 156;
        SlateButton->OnMouseEnter(Geometry, Up);
        Advance(10);
        if (Height(Surface) > -2.4f) return 145;
        SlateButton->OnMouseLeave(Up);
        Advance(18);
        if (!Geometry.GetAbsolutePosition().Equals(SlateButton->GetCachedGeometry().GetAbsolutePosition(), .01f))
            return 146;
        UE_LOG(LogTemp, Display, TEXT("Archive card %d: %.2f x %.2f, release rebound and pointer exit verified"),
            Index + 1, CardSize.X, CardSize.Y);
    }
    return Capture(TEXT("ArchiveCard-ReturnedToRest")) ? 0 : 68;
}

int32 InspectDeskLabels()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk.WBP_ArchiveDesk"));
    if (!BP || !BP->WidgetTree) return 60;
    BP->WidgetTree->ForEachWidget([](UWidget* Widget)
    {
        if (Widget->GetName().StartsWith(TEXT("Shadow_"))) return;
        const auto* Image = Cast<UImage>(Widget);
        const auto* Text = Cast<UTextBlock>(Widget);
        const auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
        const FString Value = Text ? Text->GetText().ToString() :
            (Image ? GetNameSafe(Image->GetBrush().GetResourceObject()) : FString());
        const FMargin O = Slot ? Slot->GetOffsets() : FMargin(0);
        UE_LOG(LogTemp, Display, TEXT("DeskLabel: %s %s parent=%s value=%s size=%.1f font=%s offset=(%.1f,%.1f,%.1f,%.1f) anchors=%s:%s"),
            *Widget->GetName(), *Widget->GetClass()->GetName(), *GetNameSafe(Widget->GetParent()), *Value,
            Text ? Text->GetFont().Size : 0, Text ? *GetNameSafe(Text->GetFont().FontObject) : TEXT("-"),
            O.Left, O.Top, O.Right, O.Bottom,
            Slot ? *Slot->GetAnchors().Minimum.ToString() : TEXT("-"), Slot ? *Slot->GetAnchors().Maximum.ToString() : TEXT("-"));
    });
    return 0;
}

int32 AddDeskShadows()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    if (!BP || !BP->WidgetTree) return 50;
    auto* Tree = BP->WidgetTree.Get();
    auto* Root = Cast<UCanvasPanel>(Tree->RootWidget);
    auto* WorkArea = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Layer_WorkArea")));
    auto* BookButton = Cast<UButton>(Tree->FindWidget(TEXT("Button_OpenRecordBook")));
    auto* Book = BookButton ? Cast<UImage>(BookButton->GetContent()) : nullptr;
    auto* BookSlot = BookButton ? Cast<UCanvasPanelSlot>(BookButton->Slot) : nullptr;
    auto* Board = WorkArea && WorkArea->GetChildrenCount() == 1 ? Cast<UImage>(WorkArea->GetChildAt(0)) : nullptr;
    auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
    if (!Root || !BookSlot || !Book || !BoardSlot || BookButton->GetParent() != Root
        || !Book->GetBrush().GetResourceObject() || !Board->GetBrush().GetResourceObject()
        || Tree->FindWidget(TEXT("Shadow_WorkBoard")) || Tree->FindWidget(TEXT("Shadow_RecordBook")))
    {
        return 51;
    }

    auto AddShadow = [BP, Tree](UCanvasPanel* Parent, const UImage* Image, const UCanvasPanelSlot* OriginalSlot,
        const TCHAR* Name, float Radius, float Drop)
    {
        auto* Group = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
        BP->OnVariableAdded(Group->GetFName());
        Group->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* GroupSlot = Parent->AddChildToCanvas(Group);
        GroupSlot->SetAnchors(FAnchors(0, 0, 1, 1));
        GroupSlot->SetOffsets(FMargin(0));
        GroupSlot->SetZOrder(OriginalSlot->GetZOrder() - 1);

        // Two concentric rings sample the existing sprite alpha, including the tilted book edges.
        for (int32 Sample = 0; Sample < 17; ++Sample)
        {
            const bool bInner = Sample < 8;
            const bool bCenter = Sample == 16;
            const float Angle = static_cast<float>(Sample % 8) * UE_PI / 4.0f;
            const float Distance = bCenter ? 0.0f : Radius * (bInner ? 0.52f : 1.0f);
            const FVector2D Offset(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance + Drop);
            const FName SampleName(*FString::Printf(TEXT("%s_%02d"), Name, Sample));
            auto* Shadow = Tree->ConstructWidget<UImage>(UImage::StaticClass(), SampleName);
            BP->OnVariableAdded(SampleName);
            Shadow->SetBrush(Image->GetBrush());
            Shadow->SetColorAndOpacity(FLinearColor(0.015f, 0.007f, 0.003f, bCenter ? .24f : (bInner ? .095f : .05f)));
            Shadow->SetRenderTransformPivot(Image->GetRenderTransformPivot());
            FWidgetTransform Transform = Image->GetRenderTransform();
            Transform.Translation += Offset;
            Shadow->SetRenderTransform(Transform);
            auto* Slot = Group->AddChildToCanvas(Shadow);
            Slot->SetLayout(OriginalSlot->GetLayout());
            Slot->SetAutoSize(OriginalSlot->GetAutoSize());
        }
    };
    AddShadow(WorkArea, Board, BoardSlot, TEXT("Shadow_WorkBoard"), 19.0f, 7.0f);
    AddShadow(Root, Book, BookSlot, TEXT("Shadow_RecordBook"), 15.0f, 5.0f);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass) return 52;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 53;
    UE_LOG(LogTemp, Display, TEXT("ArchiveDesk: added board and record book contour shadows"));
    return 0;
}

int32 RefineDeskBookPlacement()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(ArchiveWidgetDirectory / TEXT("WBP_ArchiveDesk.WBP_ArchiveDesk")));
    auto* Tree = BP ? BP->WidgetTree.Get() : nullptr;
    auto* Button = Tree ? Tree->FindWidget(TEXT("Button_OpenRecordBook")) : nullptr;
    auto* BookSlot = Button ? Cast<UCanvasPanelSlot>(Button->Slot) : nullptr;
    auto* Shadow = Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Shadow_RecordBook"))) : nullptr;
    if (!BookSlot || BookSlot->GetAutoSize() || !Shadow) return 192;

    TArray<UCanvasPanelSlot*> Slots{BookSlot};
    for (UWidget* Child : Shadow->GetAllChildren())
    {
        if (!Child->GetName().StartsWith(TEXT("Shadow_RecordBook_"))) continue;
        auto* Slot = Cast<UCanvasPanelSlot>(Child->Slot);
        if (!Slot || Slot->GetAutoSize()) return 193;
        Slots.Add(Slot);
    }
    if (Slots.Num() == 1) return 194;

    for (auto* Slot : Slots)
    {
        auto Layout = Slot->GetLayout();
        const bool bStretchX = Layout.Anchors.IsStretchedHorizontal();
        const bool bStretchY = Layout.Anchors.IsStretchedVertical();
        auto& O = Layout.Offsets;
        const FVector2D Span = (Layout.Anchors.Maximum - Layout.Anchors.Minimum) * FVector2D(1920, 1080);
        const double ShrinkX = .15 * (bStretchX ? Span.X - O.Left - O.Right : O.Right);
        const double ShrinkY = .15 * (bStretchY ? Span.Y - O.Top - O.Bottom : O.Bottom);
        O.Left += ShrinkX * (1 - (bStretchX ? 0 : Layout.Alignment.X)) + 14;
        O.Top -= (bStretchY ? 0 : Layout.Alignment.Y) * ShrinkY + 10;
        O.Right -= bStretchX ? 14 : ShrinkX;
        O.Bottom += bStretchY ? ShrinkY + 10 : -ShrinkY;
        Slot->SetLayout(Layout);
    }

    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error && SaveArchiveAsset(BP) ? 0 : 195;
}

int32 SetDeskBookButton()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    if (!BP || !BP->WidgetTree || BP->WidgetTree->FindWidget(TEXT("Button_OpenRecordBook")))
    {
        return 40;
    }
    auto* Tree = BP->WidgetTree.Get();
    auto* Root = Cast<UCanvasPanel>(Tree->RootWidget);
    auto* Background = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Layer_DeskBackground")));
    if (!Root || !Background) return 41;

    UImage* Paper = nullptr;
    UImage* Book = nullptr;
    Tree->ForEachWidget([&](UWidget* Widget)
    {
        auto* Image = Cast<UImage>(Widget);
        const UObject* Texture = Image ? Image->GetBrush().GetResourceObject() : nullptr;
        if (Texture && Texture->GetName() == TEXT("地图纸_横向")) Paper = Image;
        if (Texture && Texture->GetName() == TEXT("倾斜视角古旧皮革记录本")) Book = Image;
    });
    if (!Paper || !Book) return 42;

    // Moving between full-screen layers preserves canvas coordinates.
    auto HasRootCoordinates = [Root](UImage* Image)
    {
        auto* Parent = Image->GetParent();
        if (Parent == Root) return true;
        const auto* Slot = Parent && Parent->GetParent() == Root ? Cast<UCanvasPanelSlot>(Parent->Slot) : nullptr;
        return Slot && Slot->GetAnchors().Minimum == FVector2D::ZeroVector
            && Slot->GetAnchors().Maximum == FVector2D(1, 1) && Slot->GetOffsets() == FMargin(0);
    };
    auto* PaperSlot = Cast<UCanvasPanelSlot>(Paper->Slot);
    auto* BookSlot = Cast<UCanvasPanelSlot>(Book->Slot);
    if (!PaperSlot || !BookSlot || !HasRootCoordinates(Paper) || !HasRootCoordinates(Book)) return 43;

    const FAnchorData PaperLayout = PaperSlot->GetLayout();
    const bool bPaperAutoSize = PaperSlot->GetAutoSize();
    Paper->RemoveFromParent();
    auto* NewPaperSlot = Background->AddChildToCanvas(Paper);
    NewPaperSlot->SetLayout(PaperLayout);
    NewPaperSlot->SetAutoSize(bPaperAutoSize);
    NewPaperSlot->SetZOrder(1);

    const FAnchorData BookLayout = BookSlot->GetLayout();
    const bool bBookAutoSize = BookSlot->GetAutoSize();
    Book->RemoveFromParent();
    auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_OpenRecordBook"));
    BP->OnVariableAdded(Button->GetFName());

    FSlateBrush NoBackground;
    NoBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
    FButtonStyle Style = Button->GetStyle();
    Style.SetNormal(NoBackground).SetHovered(NoBackground).SetPressed(NoBackground).SetDisabled(NoBackground);
    Style.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    Style.SetHoveredSound(FSlateSound()).SetPressedSound(FSlateSound());
    Button->SetStyle(Style);
    Book->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* ChildSlot = CastChecked<UButtonSlot>(Button->AddChild(Book));
    ChildSlot->SetPadding(FMargin(0));
    ChildSlot->SetHorizontalAlignment(HAlign_Fill);
    ChildSlot->SetVerticalAlignment(VAlign_Fill);
    auto* NewBookSlot = Root->AddChildToCanvas(Button);
    NewBookSlot->SetLayout(BookLayout);
    NewBookSlot->SetAutoSize(bBookAutoSize);
    NewBookSlot->SetZOrder(4);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass) return 44;

    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 45;
    UE_LOG(LogTemp, Display, TEXT("ArchiveDesk: lower-left paper behind board; Button_OpenRecordBook at root"));
    return 0;
}

int32 MoveDeskPaperBehindBoard()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    if (!BP || !BP->WidgetTree)
    {
        return 30;
    }
    auto* Background = Cast<UCanvasPanel>(BP->WidgetTree->FindWidget(TEXT("Layer_DeskBackground")));
    auto* Decorations = Cast<UCanvasPanel>(BP->WidgetTree->FindWidget(TEXT("Layer_Decorations")));
    auto* Board = BP->WidgetTree->FindWidget(TEXT("Layer_WorkArea"));
    auto* BackgroundSlot = Background ? Cast<UCanvasPanelSlot>(Background->Slot) : nullptr;
    auto* BoardSlot = Board ? Cast<UCanvasPanelSlot>(Board->Slot) : nullptr;
    if (!BackgroundSlot || !BoardSlot || !Decorations || BackgroundSlot->GetZOrder() >= BoardSlot->GetZOrder())
    {
        return 31;
    }

    TArray<UImage*> Papers;
    for (UWidget* Widget : Decorations->GetAllChildren())
    {
        auto* Image = Cast<UImage>(Widget);
        const UObject* Texture = Image ? Image->GetBrush().GetResourceObject() : nullptr;
        if (Texture && (Texture->GetName() == TEXT("01-botanical-paper") || Texture->GetName() == TEXT("03-map-corner")))
        {
            if (!Cast<UCanvasPanelSlot>(Image->Slot)) return 32;
            Papers.Add(Image);
        }
    }
    if (Papers.Num() != 2) return 33;

    for (UImage* Paper : Papers)
    {
        const FAnchorData Layout = CastChecked<UCanvasPanelSlot>(Paper->Slot)->GetLayout();
        Paper->RemoveFromParent();
        auto* Slot = Background->AddChildToCanvas(Paper);
        Slot->SetLayout(Layout);
        Slot->SetZOrder(1);
        UE_LOG(LogTemp, Display, TEXT("ArchiveDesk: paper below board: %s"), *Paper->GetBrush().GetResourceObject()->GetName());
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass) return 34;

    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args) ? 0 : 35;
}

int32 AddDeskRegions()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    auto* Root = BP && BP->WidgetTree ? Cast<UCanvasPanel>(BP->WidgetTree->RootWidget) : nullptr;
    if (!Root || !BP->WidgetTree->FindWidget(TEXT("Layer_WorkArea"))
        || BP->WidgetTree->FindWidget(TEXT("Region_EventPages"))
        || BP->WidgetTree->FindWidget(TEXT("Region_Workspace")))
    {
        return 20;
    }

    auto Add = [BP](UCanvasPanel* Parent, UClass* Class, FName Name, FAnchors Anchors, int32 ZOrder)
    {
        auto* Widget = BP->WidgetTree->ConstructWidget<UWidget>(Class, Name);
        BP->OnVariableAdded(Name);
        auto* Slot = Parent->AddChildToCanvas(Widget);
        Slot->SetAnchors(Anchors);
        Slot->SetOffsets(FMargin(0));
        Slot->SetZOrder(ZOrder);
        return Widget;
    };

    // Relative bounds follow the inside edges of the existing desk frames.
    auto* Events = CastChecked<UCanvasPanel>(Add(Root, UCanvasPanel::StaticClass(),
        TEXT("Region_EventPages"), FAnchors(.067f, .122f, .216f, .833f), 3));
    Events->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Add(Events, UVerticalBox::StaticClass(), TEXT("Panel_EventHeader"), FAnchors(0, 0, 1, .14f), 0);
    Add(Events, UVerticalBox::StaticClass(), TEXT("List_EventPage"), FAnchors(0, .17f, 1, .84f), 0);
    Add(Events, UHorizontalBox::StaticClass(), TEXT("Bar_EventPagination"), FAnchors(0, .87f, 1, 1), 0);

    auto* Workspace = CastChecked<UCanvasPanel>(Add(Root, UCanvasPanel::StaticClass(),
        TEXT("Region_Workspace"), FAnchors(.251f, .125f, .933f, .833f), 3));
    Workspace->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* Viewport = CastChecked<UCanvasPanel>(Add(Workspace, UCanvasPanel::StaticClass(),
        TEXT("Viewport_Workspace"), FAnchors(0, 0, 1, 1), 0));
    Viewport->SetClipping(EWidgetClipping::ClipToBoundsAlways);
    Viewport->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Add(Viewport, UCanvasPanel::StaticClass(), TEXT("Canvas_WorkspaceContent"), FAnchors(0, 0, 1, 1), 0)
        ->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Add(Workspace, UCanvasPanel::StaticClass(), TEXT("Canvas_WorkspaceControls"), FAnchors(0, 0, 1, 1), 1)
        ->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass)
    {
        return 21;
    }
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args) ? 0 : 22;
}

int32 OrganizeDesk()
{
    const FString Path = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveDesk");
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_ArchiveDesk")));
    auto* Root = BP && BP->WidgetTree ? Cast<UCanvasPanel>(BP->WidgetTree->RootWidget) : nullptr;
    if (!Root || Root->GetChildrenCount() != 6)
    {
        return 10;
    }

    struct FLayer
    {
        UImage* Image;
        FAnchorData Layout;
        int32 Group;
        int32 ZOrder;
    };
    TArray<FLayer> Layers;
    int32 Counts[3] = {};
    for (UWidget* Widget : Root->GetAllChildren())
    {
        auto* Image = Cast<UImage>(Widget);
        auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
        const UObject* Resource = Image ? Image->GetBrush().GetResourceObject() : nullptr;
        if (!Resource || !Slot || Slot->GetAutoSize())
        {
            return 11;
        }
        const FString Texture = Resource->GetName();
        const bool bDecoration = Texture.Contains(TEXT("botanical-paper")) || Texture.Contains(TEXT("hemp-rope"))
            || Texture.Contains(TEXT("map-corner")) || Texture.Contains(TEXT("broken-wax-seal"));
        const FAnchorData Layout = Slot->GetLayout();
        const bool bBackground = Image->GetName() == TEXT("Image_0") && Texture.StartsWith(TEXT("ChatGPT"));
        const int32 Group = bBackground ? 0 : (bDecoration ? 2 : 1);
        ++Counts[Group];
        Layers.Add({Image, Layout, Group, Slot->GetZOrder()});
        UE_LOG(LogTemp, Display, TEXT("ArchiveDesk: %s %s group=%d anchors=%s:%s offsets=(%f,%f,%f,%f) z=%d"),
            *Image->GetName(), *Texture, Group, *Layout.Anchors.Minimum.ToString(),
            *Layout.Anchors.Maximum.ToString(), Layout.Offsets.Left, Layout.Offsets.Top, Layout.Offsets.Right, Layout.Offsets.Bottom, Slot->GetZOrder());
    }
    if (Counts[0] != 1 || Counts[2] != 4 || Counts[1] != 1)
    {
        return 12;
    }

    const TCHAR* GroupNames[] = {TEXT("Layer_DeskBackground"), TEXT("Layer_WorkArea"), TEXT("Layer_Decorations")};
    UCanvasPanel* Groups[3];
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Groups[Index] = BP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GroupNames[Index]);
        BP->OnVariableAdded(Groups[Index]->GetFName());
        Groups[Index]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        auto* Slot = Root->AddChildToCanvas(Groups[Index]);
        Slot->SetAnchors(FAnchors(0, 0, 1, 1));
        Slot->SetOffsets(FMargin(0));
        Slot->SetZOrder(Index);
    }

    // The supplied 1280 x 720 Designer preview uses a 2/3 DPI scale.
    const FVector2D Reference(1920, 1080);
    for (const FLayer& Layer : Layers)
    {
        Layer.Image->RemoveFromParent();
        auto* Slot = Groups[Layer.Group]->AddChildToCanvas(Layer.Image);
        Slot->SetZOrder(Layer.ZOrder);
        Slot->SetAlignment(FVector2D::ZeroVector);
        Slot->SetOffsets(FMargin(0));
        if (Layer.Group == 0)
        {
            Slot->SetAnchors(FAnchors(0, 0, 1, 1));
            continue;
        }
        const FAnchorData& Old = Layer.Layout;
        const bool bStretchX = Old.Anchors.IsStretchedHorizontal();
        const bool bStretchY = Old.Anchors.IsStretchedVertical();
        const FVector2D Size(
            bStretchX ? Reference.X * (Old.Anchors.Maximum.X - Old.Anchors.Minimum.X) - Old.Offsets.Left - Old.Offsets.Right : Old.Offsets.Right,
            bStretchY ? Reference.Y * (Old.Anchors.Maximum.Y - Old.Anchors.Minimum.Y) - Old.Offsets.Top - Old.Offsets.Bottom : Old.Offsets.Bottom);
        const FVector2D Start = Old.Anchors.Minimum * Reference + FVector2D(Old.Offsets.Left, Old.Offsets.Top)
            - Size * FVector2D(bStretchX ? 0 : Old.Alignment.X, bStretchY ? 0 : Old.Alignment.Y);
        const FVector2D Min = Start / Reference;
        const FVector2D Max = (Start + Size) / Reference;
        Slot->SetAnchors(FAnchors(Min.X, Min.Y, Max.X, Max.Y));
    }

    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error || !BP->GeneratedClass)
    {
        return 13;
    }
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args) ? 0 : 14;
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArchiveCardInteractionTest, "Dispatch.Widget.Archive.EventCardInteraction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArchiveCardInteractionTest::RunTest(const FString&)
{
    return TestEqual(TEXT("Four rendered event cards respond to real pointer input"), RenderArchiveDesk(TEXT(""), true), 0);
}
#endif

int32 UArchiveCompilationSkeletonCommandlet::Main(const FString& Params)
{
    const FString Directory = TEXT("/Game/BluePrints/Widget/ArchiveCompilation/");
    const TCHAR* Names[] = {TEXT("WBP_ArchiveDesk"), TEXT("WBP_ArchiveWritingBook")};
    const TCHAR* PartNames[] = {
        TEXT("WBP_ArchiveDesk"), TEXT("WBP_ArchiveWritingBook"), TEXT("WBP_ArchiveEventCard"),
        TEXT("WBP_ArchiveWorkspaceEmpty"), TEXT("WBP_ArchiveWorkspaceOrganizing")
    };
    if (FParse::Param(*Params, TEXT("CenterMainlineMiddle"))) return ApplyMainlineReferenceLayout(ArchiveBoardLayout::Middle);
    if (FParse::Param(*Params, TEXT("MoveMainlineFuture"))) return ApplyMainlineReferenceLayout(ArchiveBoardLayout::Future);
    if (FParse::Param(*Params, TEXT("ApplyMainlineReferenceLayout"))) return ApplyMainlineReferenceLayout();
    if (FParse::Param(*Params, TEXT("AddMainlineDesignerLayout"))) return AddMainlineDesignerLayout();
    if (FParse::Param(*Params, TEXT("MigrateOrganizingMock"))) return MigrateOrganizingMock();
    if (FParse::Param(*Params, TEXT("FitMaterialFilterInsert"))) return FitMaterialFilterInsert();
    if (FParse::Param(*Params, TEXT("AddMaterialScrollGroove"))) return AddMaterialScrollGroove();
    if (FParse::Param(*Params, TEXT("AddBellMaterialButtons"))) return AddBellMaterialButtons();
    if (FParse::Param(*Params, TEXT("AlignMaterialRailArtwork"))) return AlignMaterialRailArtwork();

    if (FParse::Param(*Params, TEXT("LayOutMaterialFilters"))) return LayOutMaterialFilters();
    if (FParse::Param(*Params, TEXT("AddFourArchiveCards"))) return AddFourArchiveCards();
    if (FParse::Param(*Params, TEXT("VerifyFourArchiveCards"))) return VerifyFourArchiveCards();
    if (FParse::Param(*Params, TEXT("BuildArchiveEmptyState"))) return BuildArchiveEmptyState();
    if (FParse::Param(*Params, TEXT("SetSavedArchiveCardSize"))) return SetSavedArchiveCardSize();
    if (FParse::Param(*Params, TEXT("BuildArchiveParts"))) return BuildArchiveParts();
    if (FParse::Param(*Params, TEXT("MoveArchiveTextures"))) return MoveArchiveTextures();
    if (FParse::Param(*Params, TEXT("OrganizeArchiveDeskArt"))) return MoveArchiveTextures(true);
    if (FParse::Param(*Params, TEXT("MatchDeskDividers")))
    {
        return MatchDeskDividers();
    }
    if (FParse::Param(*Params, TEXT("ArrangeDeskLabels")))
    {
        return ArrangeDeskLabels();
    }
    if (FParse::Param(*Params, TEXT("RenderDeskLabels")))
    {
        return RenderArchiveDesk(FParse::Param(*Params, TEXT("Before")) ? TEXT("Before") : TEXT("After"));
    }
    if (FParse::Param(*Params, TEXT("InspectDeskLabels")))
    {
        return InspectDeskLabels();
    }
    if (FParse::Param(*Params, TEXT("AddDeskShadows")))
    {
        return AddDeskShadows();
    }
    if (FParse::Param(*Params, TEXT("RefineDeskBookPlacement"))) return RefineDeskBookPlacement();
    if (FParse::Param(*Params, TEXT("SetDeskBookButton")))
    {
        return SetDeskBookButton();
    }
    if (FParse::Param(*Params, TEXT("MoveDeskPaperBehindBoard")))
    {
        return MoveDeskPaperBehindBoard();
    }
    if (FParse::Param(*Params, TEXT("AddDeskRegions")))
    {
        return AddDeskRegions();
    }
    if (FParse::Param(*Params, TEXT("OrganizeDesk")))
    {
        return OrganizeDesk();
    }
    const bool bCreate = FParse::Param(*Params, TEXT("Create"));
    // Preflight every target before making anything: never overwrite authored work.
    if (bCreate)
    {
        for (const TCHAR* Name : Names)
        {
            const FString Path = Directory + Name;
            if (FPackageName::DoesPackageExist(Path))
            {
                UE_LOG(LogTemp, Error, TEXT("ArchiveSkeleton: refusing overwrite %s"), *Path);
                return 1;
            }
        }
    }
    const TArrayView<const TCHAR* const> Targets = FParse::Param(*Params, TEXT("VerifyArchiveParts")) && !bCreate
        ? MakeArrayView(static_cast<const TCHAR* const*>(PartNames), UE_ARRAY_COUNT(PartNames))
        : MakeArrayView(static_cast<const TCHAR* const*>(Names), UE_ARRAY_COUNT(Names));
    TArray<UWidgetBlueprint*> Assets;
    for (int32 Index = 0; Index < Targets.Num(); ++Index)
    {
        const FString Path = Directory + Targets[Index];
        UWidgetBlueprint* BP = nullptr;
        if (bCreate)
        {
            BP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
                UUserWidget::StaticClass(), CreatePackage(*Path), FName(Targets[Index]),
                BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
            if (!BP) return 2;
            BP->WidgetTree->RootWidget = BP->WidgetTree->ConstructWidget<UCanvasPanel>(
                UCanvasPanel::StaticClass(), TEXT("Canvas_Root"));
            FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        }
        else BP = LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".") + Targets[Index]));
        if (!BP || !BP->WidgetTree || !BP->WidgetTree->RootWidget) return 3;
        FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status == BS_Error || !BP->GeneratedClass) return 4;
        if (bCreate)
        {
            const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 5;
        }
        Assets.Add(BP);
        UE_LOG(LogTemp, Display, TEXT("ArchiveSkeleton: %s %s"), bCreate ? TEXT("CREATED") : TEXT("VERIFIED"), *Path);
    }
    UE_LOG(LogTemp, Display, TEXT("ArchiveSkeleton: SUCCESS %d/%d"), Assets.Num(), Targets.Num());
    return 0;
}

