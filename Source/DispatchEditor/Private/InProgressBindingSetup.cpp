#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetNavigation.h"
#include "Animation/WidgetAnimation.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

/** Restore presentation bindings while retaining the artist's layout and style. */
int32 OrganizeInProgressBindings()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"));
    auto* Tree=BP ? BP->WidgetTree.Get() : nullptr;
    auto* NPC=Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_NPCInfo"))) : nullptr;
    auto* Content=Tree ? Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_Content"))) : nullptr;
    if (!NPC || !Content) return 1;
    struct FMapping { const TCHAR* Old; const TCHAR* Name; UCanvasPanel* Parent; };
    const FMapping Mappings[]={
        {TEXT("TextBlock_0"),TEXT("Text_NPCName"),NPC},
        {TEXT("TextBlock_1"),TEXT("Text_ExecutorHeading"),NPC},
        {TEXT("TextBlock_2"),TEXT("Text_NPCStatus"),NPC},
        {TEXT("Image_0"),TEXT("Image_NPCPortrait"),NPC},
        {TEXT("Image_1"),TEXT("Image_ExecutorEmblem"),NPC},
        {TEXT("Image_2"),TEXT("Image_NPCStatusIcons"),NPC},
        {TEXT("Image_3"),TEXT("Image_ExecutorHeaderRule"),NPC},
        {TEXT("TextBlock_3"),TEXT("Text_ObservationsHeading"),Content},
        {TEXT("TextBlock_4"),TEXT("Text_CarriedItemsHeading"),Content},
        {TEXT("Image_4"),TEXT("Image_ObservationsEmblem"),Content},
        {TEXT("Image_5"),TEXT("Image_CarriedItemsEmblem"),Content},
        {TEXT("Image"),TEXT("Image_ObservationsHeaderRule"),Content},
        {TEXT("Image_6"),TEXT("Image_CarriedItemsHeaderRule"),Content},
        {TEXT("Image_8"),TEXT("Image_ObservationsSubtleRule"),Content},
        {TEXT("Image_9"),TEXT("Image_CarriedItemsSubtleRule"),Content},
        {TEXT("Image_7"),TEXT("Image_CarriedPaper_1"),nullptr}
    };
    for (const auto& M:Mappings)
        if (!Tree->FindWidget(M.Old) && !Tree->FindWidget(M.Name)) return 1;
    for (int32 I=1;I<=3;++I)
        if (!Cast<UOverlay>(Tree->FindWidget(FName(*FString::Printf(TEXT("Overlay_CarriedSlot_%d"),I))))) return 1;
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/
        (TEXT("InProgressBindings_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_InProgress.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);
    if (IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK) return 1;
    BP->Modify(); Tree->Modify();
    for (const auto& M:Mappings)
    {
        auto* Widget=Tree->FindWidget(M.Old);
        if (!Widget) Widget=Tree->FindWidget(M.Name);
        const FName Old=Widget->GetFName(),New=M.Name;
        if (Old!=New)
        {
            BP->OnVariableRenamed(Old,New);
            Widget->SetDisplayLabel(New.ToString()); Widget->Rename(M.Name);
            for (auto& Binding:BP->Bindings) if (Binding.ObjectName==Old.ToString()) Binding.ObjectName=New.ToString();
            for (const auto& Animation:BP->Animations)
                for (auto& Binding:Animation->AnimationBindings) if (Binding.WidgetName==Old) Binding.WidgetName=New;
            Tree->ForEachWidget([Old,New](UWidget* Other){ if (Other->Navigation) Other->Navigation->TryToRenameBinding(Old,New); });
            FBlueprintEditorUtils::ReplaceVariableReferences(BP,Old,New);
        }
        Widget->bIsVariable=true;
        if (M.Parent && Widget->GetParent()!=M.Parent)
        {
            auto* OldSlot=Cast<UCanvasPanelSlot>(Widget->Slot); if (!OldSlot) return 1;
            const auto Layout=OldSlot->GetLayout(); const bool bAutoSize=OldSlot->GetAutoSize(); const int32 Z=OldSlot->GetZOrder();
            Widget->RemoveFromParent(); auto* NewSlot=M.Parent->AddChildToCanvas(Widget);
            NewSlot->SetLayout(Layout); NewSlot->SetAutoSize(bAutoSize); NewSlot->SetZOrder(Z);
        }
        UE_LOG(LogTemp,Display,TEXT("InProgressBindings: %s -> %s parent=%s"),M.Old,M.Name,*GetNameSafe(Widget->GetParent()));
    }
    if (auto* Grid=Tree->FindWidget(TEXT("Grid_CarriedItemSlots")); Grid && Grid->GetParent()!=Content)
    {
        auto* OldSlot=Cast<UCanvasPanelSlot>(Grid->Slot); if (!OldSlot) return 1;
        const auto Layout=OldSlot->GetLayout(); const int32 Z=OldSlot->GetZOrder();
        Grid->RemoveFromParent(); auto* NewSlot=Content->AddChildToCanvas(Grid); NewSlot->SetLayout(Layout); NewSlot->SetZOrder(Z);
    }
    const auto FontTemplate=CastChecked<UTextBlock>(Tree->FindWidget(TEXT("Text_NPCName")))->GetFont();
    const auto Ink=CastChecked<UTextBlock>(Tree->FindWidget(TEXT("Text_NPCName")))->GetColorAndOpacity();
    for (int32 I=1;I<=3;++I)
    {
        const FName IconName(*FString::Printf(TEXT("Image_CarriedItem_%d"),I));
        if (Tree->FindWidget(IconName)) continue;
        auto* Layers=CastChecked<UOverlay>(Tree->FindWidget(FName(*FString::Printf(TEXT("Overlay_CarriedSlot_%d"),I))));
        auto* Canvas=Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
            FName(*FString::Printf(TEXT("Canvas_CarriedItemData_%d"),I)));
        Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        auto* OverlaySlot=Layers->AddChildToOverlay(Canvas);
        OverlaySlot->SetHorizontalAlignment(HAlign_Fill); OverlaySlot->SetVerticalAlignment(VAlign_Fill);
        auto* Scale=Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(),
            FName(*FString::Printf(TEXT("Scale_CarriedItem_%d"),I)));
        Scale->SetStretch(EStretch::ScaleToFit); Scale->SetVisibility(ESlateVisibility::HitTestInvisible);
        auto* IconSlot=Canvas->AddChildToCanvas(Scale); IconSlot->SetAnchors(FAnchors(.5f,.5f));
        IconSlot->SetAlignment(FVector2D(.5f,.5f)); IconSlot->SetPosition(FVector2D(0.f,-12.f)); IconSlot->SetSize(FVector2D(84.f,84.f));
        auto* Icon=Tree->ConstructWidget<UImage>(UImage::StaticClass(),IconName); Icon->bIsVariable=true;
        Icon->SetVisibility(ESlateVisibility::Hidden); Scale->AddChild(Icon);
        auto* Name=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),
            FName(*FString::Printf(TEXT("Text_CarriedItemName_%d"),I))); Name->bIsVariable=true;
        auto Font=FontTemplate; Font.Size=14; Name->SetFont(Font); Name->SetColorAndOpacity(Ink);
        Name->SetJustification(ETextJustify::Center); Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Name->SetVisibility(ESlateVisibility::Hidden);
        auto* NameSlot=Canvas->AddChildToCanvas(Name); NameSlot->SetPosition(FVector2D(8.f,123.f)); NameSlot->SetSize(FVector2D(144.f,28.f));
    }
    Tree->ForEachWidget([BP](UWidget* Widget)
    { if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName())) BP->OnVariableAdded(Widget->GetFName()); });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status==BS_Error) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args)) return 1;
    UE_LOG(LogTemp,Display,TEXT("InProgressBindings: organized and saved, existing canvas slot layouts retained; backup=%s"),*Backup);
    return 0;
}
