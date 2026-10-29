#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

/** Adds editable empty-state artwork without changing the authored slot geometry. */
int32 AddCarriedEmptyPatterns()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* Grid=Tree ? Cast<UUniformGridPanel>(Tree->FindWidget(TEXT("Grid_CarriedItemSlots"))) : nullptr;
    auto* Texture=LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/ChatGPT_图像_2026年10月24日_14_33_49"));
    if (!Grid || Grid->GetChildrenCount()!=3 || !Texture) return 1;
    TArray<UImage*> Papers;
    for(int32 I=0;I<3;++I)
    {
        auto* Paper=Cast<UImage>(Grid->GetChildAt(I));
        if (!Paper || Tree->FindWidget(FName(*FString::Printf(TEXT("Image_CarriedEmpty_%d"),I+1)))) return 1;
        Papers.Add(Paper);
    }
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("CarriedEmpty_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    Grid->ClearChildren();
    for(int32 I=0;I<3;++I)
    {
        auto* Layers=Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),
            FName(*FString::Printf(TEXT("Overlay_CarriedSlot_%d"),I+1)));
        Layers->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* GridSlot=Grid->AddChildToUniformGrid(Layers,0,I);
        GridSlot->SetHorizontalAlignment(HAlign_Fill); GridSlot->SetVerticalAlignment(VAlign_Fill);
        auto* PaperSlot=Layers->AddChildToOverlay(Papers[I]);
        PaperSlot->SetHorizontalAlignment(HAlign_Fill); PaperSlot->SetVerticalAlignment(VAlign_Fill);
        auto* Scale=Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(),
            FName(*FString::Printf(TEXT("Scale_CarriedEmpty_%d"),I+1)));
        Scale->SetStretch(EStretch::ScaleToFit);
        Scale->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* ScaleSlot=Layers->AddChildToOverlay(Scale);
        ScaleSlot->SetHorizontalAlignment(HAlign_Fill); ScaleSlot->SetVerticalAlignment(VAlign_Fill);
        auto* Image=Tree->ConstructWidget<UImage>(UImage::StaticClass(),
            FName(*FString::Printf(TEXT("Image_CarriedEmpty_%d"),I+1)));
        Image->bIsVariable=true;
        Image->SetBrushFromTexture(Texture,true);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        Scale->AddChild(Image);
    }
    Tree->ForEachWidget([BP](UWidget* Widget)
    {
        if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName())) BP->OnVariableAdded(Widget->GetFName());
    });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("CarriedEmpty: saved 3 independent empty pattern images; geometry retained; backup=%s"),*Backup);
    return 0;
}

/** Display-only sizing; leaves the grid, paper brushes and source texture untouched. */
int32 ScaleCarriedEmptyPatterns(float PatternScale)
{
    if (PatternScale<1.f || PatternScale>2.f) return 1;
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    TArray<UImage*> Images;
    for (int32 I=1;I<=3;++I)
    {
        auto* Image=Tree ? Cast<UImage>(Tree->FindWidget(FName(*FString::Printf(TEXT("Image_CarriedEmpty_%d"),I)))) : nullptr;
        if (!Image || !Cast<UScaleBox>(Image->GetParent())) return 1;
        Images.Add(Image);
    }
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("CarriedEmptyScale_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    for (auto* Image : Images)
    {
        Image->SetRenderTransformPivot(FVector2D(.5f,.5f));
        Image->SetRenderScale(FVector2D(PatternScale,PatternScale));
        Image->GetParent()->SetClipping(EWidgetClipping::ClipToBounds);
    }
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("CarriedEmptyScale: saved scale%.2f; backup=%s"),PatternScale,*Backup);
    return 0;
}

int32 SquareDispatchCarriedItemSlots()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress.WBP_DispatchPage_InProgress"));
    auto* Grid = BP && BP->WidgetTree ? Cast<UUniformGridPanel>(BP->WidgetTree->FindWidget(TEXT("Grid_CarriedItemSlots"))) : nullptr;
    auto* Slot = Grid ? Cast<UCanvasPanelSlot>(Grid->Slot) : nullptr;
    if (!Slot || Grid->GetChildrenCount()!=3 || Slot->GetAnchors().Minimum != Slot->GetAnchors().Maximum) return 1;
    const FVector2D OldPosition=Slot->GetPosition(), OldSize=Slot->GetSize();
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("CarriedSquares_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify();
    // Three 160px squares, 32px gaps; keep the artist's current row center and top edge.
    Grid->SetSlotPadding(FMargin(16.f,0.f));
    Slot->SetSize(FVector2D(576.f,160.f));
    Slot->SetPosition(FVector2D(OldPosition.X+(OldSize.X-576.f)*.5f,OldPosition.Y));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (BP->Status==BS_Error || !UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("CarriedSquares: saved 160x160 / 32px gaps; old row=%s; new row=%s; backup=%s"),*OldSize.ToString(),*Slot->GetSize().ToString(),*Backup);
    return 0;
}

/** Reversible layout spike. Uses the artist's existing artwork; adds no gameplay/sample content. */
int32 ArrangeDispatchInProgressLayout(bool bInspectOnly)
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress.WBP_DispatchPage_InProgress"));
    if (!BP || !BP->WidgetTree) return 1;
    auto* Tree = BP->WidgetTree.Get();
    UTextBlock* ObservationsHeading = nullptr;
    UTextBlock* ItemsHeading = nullptr;
    TArray<UImage*> PaperCandidates;
    TArray<UTextBlock*> Texts;
    Tree->ForEachWidget([&](UWidget* Widget)
    {
        auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
        auto* Text = Cast<UTextBlock>(Widget);
        auto* Image = Cast<UImage>(Widget);
        UE_LOG(LogTemp, Display, TEXT("InProgressLayoutAudit: %s parent=%s pos=%s size=%s text=[%s] texture=%s"),
            *Widget->GetName(), *GetNameSafe(Widget->GetParent()), Slot ? *Slot->GetPosition().ToString() : TEXT("nested"),
            Slot ? *Slot->GetSize().ToString() : TEXT("nested"), Text ? *Text->GetText().ToString() : TEXT(""),
            Image ? *GetPathNameSafe(Image->GetBrush().GetResourceObject()) : TEXT("-"));
        if (Text)
        {
            Texts.Add(Text);
            if (Text->GetText().ToString().TrimStartAndEnd() == TEXT("相关见闻")) ObservationsHeading = Text;
            if (Text->GetText().ToString().TrimStartAndEnd() == TEXT("携带物品")) ItemsHeading = Text;
        }
        if (Image && Slot && Slot->GetPosition().Y > 580.f && Slot->GetPosition().X < 240.f
            && Slot->GetSize().X > 100.f && Slot->GetSize().X < 280.f
            && Slot->GetSize().Y > 90.f && Slot->GetSize().Y < 260.f)
            PaperCandidates.Add(Image);
    });
    if (bInspectOnly) return 0;
    if (Tree->FindWidget(TEXT("Grid_CarriedItemSlots")))
    {
        // Migrate only the first spike's pale ink; subsequent artist colors remain untouched.
        TArray<UTextBlock*> PaleInk;
        for (auto* Text : Texts)
        {
            const auto Color = Text->GetColorAndOpacity();
            if (Color.IsColorSpecified())
            {
                const auto C = Color.GetSpecifiedColor();
                if (FMath::IsNearlyEqual(C.R,.12f) && FMath::IsNearlyEqual(C.G,.07f) && FMath::IsNearlyEqual(C.B,.035f)) PaleInk.Add(Text);
            }
        }
        if (PaleInk.IsEmpty())
        {
            UE_LOG(LogTemp, Display, TEXT("InProgressLayout: already arranged; preserving subsequent artist edits"));
            return 0;
        }
        const FString File = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
        const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("InProgressInk_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_DispatchPage_InProgress.uasset");
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
        if (IFileManager::Get().Copy(*Backup,*File,false) != COPY_OK) return 1;
        for (auto* Text : PaleInk) Text->SetColorAndOpacity(FSlateColor(FLinearColor(.025f,.012f,.005f,Text->GetColorAndOpacity().GetSpecifiedColor().A)));
        FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
        if (BP->Status == BS_Error || !UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
        UE_LOG(LogTemp,Display,TEXT("InProgressLayout: saved darker parchment ink; layout preserved; backup=%s"),*Backup);
        return 0;
    }
    auto* Content = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_Content")));
    auto* ObservationSlot = ObservationsHeading ? Cast<UCanvasPanelSlot>(ObservationsHeading->Slot) : nullptr;
    auto* ItemsSlot = ItemsHeading ? Cast<UCanvasPanelSlot>(ItemsHeading->Slot) : nullptr;
    if (!Content || !ObservationSlot || !ItemsSlot || PaperCandidates.Num() != 1
        || Tree->FindWidget(TEXT("Scroll_RelatedObservations")) || Tree->FindWidget(TEXT("Box_RelatedObservationEntries")))
    {
        UE_LOG(LogTemp, Error, TEXT("InProgressLayout: unexpected authored layout; no assets saved"));
        return 1;
    }
    auto* Paper = PaperCandidates[0];
    auto* PaperCanvas = Cast<UCanvasPanel>(Paper->GetParent());
    auto* PaperSlot = CastChecked<UCanvasPanelSlot>(Paper->Slot);
    // The supplied paper contains substantial transparent margins; lay out its visible paper, not that padding.
    FSlateBrush PaperBrush = Paper->GetBrush();
    auto* PaperTexture = Cast<UTexture2D>(PaperBrush.GetResourceObject());
    TArray64<uint8> SourcePixels;
    if (!PaperTexture || PaperTexture->Source.GetFormat() != TSF_BGRA8 || !PaperTexture->Source.GetMipData(SourcePixels,0)) return 1;
    const int32 W = PaperTexture->Source.GetSizeX(), H = PaperTexture->Source.GetSizeY();
    if (SourcePixels.Num() < int64(W)*H*int64(sizeof(FColor))) return 1;
    const FBox2f ExistingUV(PaperBrush.GetUVRegion());
    const FVector2f UVMin = ExistingUV.bIsValid ? ExistingUV.Min : FVector2f(0.f);
    const FVector2f UVMax = ExistingUV.bIsValid ? ExistingUV.Max : FVector2f(1.f);
    const auto* Pixels = reinterpret_cast<const FColor*>(SourcePixels.GetData());
    int32 MinX=W, MinY=H, MaxX=-1, MaxY=-1;
    for (int32 Y=FMath::Max(0,FMath::FloorToInt(UVMin.Y*H)); Y<FMath::Min(H,FMath::CeilToInt(UVMax.Y*H)); ++Y)
        for (int32 X=FMath::Max(0,FMath::FloorToInt(UVMin.X*W)); X<FMath::Min(W,FMath::CeilToInt(UVMax.X*W)); ++X)
            if (Pixels[Y*W+X].A > 16)
            {
                MinX=FMath::Min(MinX,X); MaxX=FMath::Max(MaxX,X);
                MinY=FMath::Min(MinY,Y); MaxY=FMath::Max(MaxY,Y);
            }
    if (MaxX<MinX || MaxY<MinY) return 1;
    const FVector2f TrimMin(FMath::Max(0,MinX-1)/float(W),FMath::Max(0,MinY-1)/float(H));
    const FVector2f TrimMax(FMath::Min(W,MaxX+2)/float(W),FMath::Min(H,MaxY+2)/float(H));
    const FVector2D PaperPosition = PaperSlot->GetPosition() + PaperSlot->GetSize()
        * FVector2D((TrimMin-UVMin)/(UVMax-UVMin));
    PaperBrush.SetUVRegion(FBox2f(TrimMin,TrimMax));
    UE_LOG(LogTemp, Display, TEXT("InProgressLayout: paper visible origin=%s; cropped transparent padding only"),*PaperPosition.ToString());
    const int32 PaperZ = PaperSlot->GetZOrder();
    const float ListTop = ObservationSlot->GetPosition().Y + 55.f;
    const float ListHeight = ItemsSlot->GetPosition().Y - 24.f - ListTop;
    if (!PaperCanvas || ListHeight < 80.f || PaperPosition.Y + 170.f > 930.f) return 1;
    const FString File = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("InProgressLayout_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup, *File, false) != COPY_OK) return 1;
    BP->Modify();
    // Neutral default white is hard to judge on the dark Designer. Match parchment ink on the real background.
    for (auto* Text : Texts)
    {
        const auto Color = Text->GetColorAndOpacity();
        if (Color.IsColorSpecified())
        {
            const auto Ink = Color.GetSpecifiedColor();
            if (Ink.R > .95f && Ink.G > .95f && Ink.B > .95f)
                Text->SetColorAndOpacity(FSlateColor(FLinearColor(.025f,.012f,.005f,Ink.A)));
        }
    }
    auto* Grid = Tree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(),TEXT("Grid_CarriedItemSlots"));
    Grid->bIsVariable = true; BP->OnVariableAdded(Grid->GetFName());
    Grid->SetSlotPadding(FMargin(9.f,0.f));
    Grid->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* GridSlot = PaperCanvas->AddChildToCanvas(Grid);
    GridSlot->SetPosition(PaperPosition - FVector2D(9.f,0.f));
    GridSlot->SetSize(FVector2D(678.f,170.f)); GridSlot->SetZOrder(PaperZ);
    const FLinearColor PaperTint = Paper->GetColorAndOpacity();
    const float PaperOpacity = Paper->GetRenderOpacity();
    Paper->RemoveFromParent();
    for (int32 I = 0; I < 3; ++I)
    {
        auto* ItemPaper = I == 0 ? Paper : Tree->ConstructWidget<UImage>(UImage::StaticClass(),
            FName(*FString::Printf(TEXT("Image_CarriedPaper_%d"),I+1)));
        if (I > 0) BP->OnVariableAdded(ItemPaper->GetFName());
        ItemPaper->SetBrush(PaperBrush); ItemPaper->SetColorAndOpacity(PaperTint);
        ItemPaper->SetRenderOpacity(PaperOpacity);
        ItemPaper->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* ChildSlot = Grid->AddChildToUniformGrid(ItemPaper,0,I);
        ChildSlot->SetHorizontalAlignment(HAlign_Fill); ChildSlot->SetVerticalAlignment(VAlign_Fill);
    }
    auto* Scroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),TEXT("Scroll_RelatedObservations"));
    Scroll->bIsVariable = true; BP->OnVariableAdded(Scroll->GetFName());
    Scroll->SetOrientation(Orient_Vertical);
    Scroll->SetClipping(EWidgetClipping::ClipToBounds);
    Scroll->SetScrollbarThickness(FVector2D(6.f,6.f));
    Scroll->SetScrollBarVisibility(ESlateVisibility::Visible);
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
    auto* ScrollSlot = Content->AddChildToCanvas(Scroll);
    ScrollSlot->SetPosition(FVector2D(PaperPosition.X,ListTop));
    ScrollSlot->SetSize(FVector2D(660.f,ListHeight));
    auto* Entries = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("Box_RelatedObservationEntries"));
    Entries->bIsVariable = true; BP->OnVariableAdded(Entries->GetFName());
    Scroll->AddChild(Entries);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("InProgressLayout: saved three 208x170 papers / 18px gaps; empty scroll 660x%.1f; backup=%s"), ListHeight,*Backup);
    return 0;
}
