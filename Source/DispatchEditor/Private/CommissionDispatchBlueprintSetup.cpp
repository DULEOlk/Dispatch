#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

namespace
{
struct FDispatchWidgetMove
{
    const TCHAR* Old;
    const TCHAR* Name;
    int32 Group;
    bool bBound = false;
};
// Mapping verified against the authored asset; no guessing from widget enumeration order.
const FDispatchWidgetMove Moves[] = {
    {TEXT("Image_0"), TEXT("Image_BackgroundDesk"), 0},
    {TEXT("Image_1"), TEXT("Image_BackgroundDossier"), 0},
    {TEXT("Image_27"), TEXT("Image_DecorCommissionHeadingFrame"), 0},
    {TEXT("Image_50"), TEXT("Image_DecorReactionFrame"), 0},
    {TEXT("Image_54"), TEXT("Image_DecorPreparationHeadingBanner"), 0},
    {TEXT("TextBlock_83"), TEXT("Text_CommissionTitle"), 1, true},
    {TEXT("Image_3"), TEXT("Image_Commission"), 1, true},
    {TEXT("TextBlock_168"), TEXT("Text_CommissionDescription"), 1, true},
    {TEXT("TextBlock_441"), TEXT("Text_SpecialRequirements"), 1, true},
    {TEXT("TextBlock_329"), TEXT("Text_LabelSpecialRequirements"), 1},
    {TEXT("TextBlock_509"), TEXT("Text_NPCName"), 2, true},
    {TEXT("Image_20"), TEXT("Image_NPCPortrait"), 2, true},
    {TEXT("TextBlock_615"), TEXT("Text_NPCDescription"), 2, true},
    {TEXT("TextBlock_688"), TEXT("Text_NPCStatus"), 2, true},
    {TEXT("TextBlock_748"), TEXT("Text_NPCReaction"), 2, true},
    {TEXT("TextBlock_2"), TEXT("Text_LabelExecutor"), 2},
    {TEXT("TextBlock_872"), TEXT("Text_LabelPreparation"), 3},
    {TEXT("Image_17"), TEXT("Image_PreparationSlot1Frame"), 3},
    {TEXT("Image"), TEXT("Image_PreparationSlot2Frame"), 3},
    {TEXT("Image_2"), TEXT("Image_PreparationSlot3Frame"), 3},
    {TEXT("Image_19"), TEXT("Image_PreparationSlot1Plus"), 3},
    {TEXT("Image_5"), TEXT("Image_PreparationSlot2Plus"), 3},
    {TEXT("Image_6"), TEXT("Image_PreparationSlot3Plus"), 3},
    {TEXT("TextBlock_1158"), TEXT("Text_PreparationSlot1Placeholder"), 3},
    {TEXT("TextBlock_1"), TEXT("Text_PreparationSlot2Placeholder"), 3},
    {TEXT("TextBlock"), TEXT("Text_PreparationSlot3Placeholder"), 3},
    {TEXT("Image_14"), TEXT("Image_DispatchActionArtwork"), 4},
    {TEXT("Image_15"), TEXT("Image_CancelActionArtwork"), 4},
    {TEXT("Image_22"), TEXT("Image_DecorWaxSeal"), 5},
    {TEXT("Image_18"), TEXT("Image_DecorTitleRight"), 5},
    {TEXT("Image_23"), TEXT("Image_DecorTitleLeft"), 5},
    {TEXT("Image_26"), TEXT("Image_DecorPreparationFrame"), 5},
    {TEXT("Image_29"), TEXT("Image_DecorRequirementMarker"), 5},
    {TEXT("Image_31"), TEXT("Image_DecorRequirementUnderline"), 5},
    {TEXT("Image_33"), TEXT("Image_DecorCommissionImageDivider"), 5},
    {TEXT("Image_42"), TEXT("Image_DecorRequirementTextDivider"), 5},
    {TEXT("Image_45"), TEXT("Image_DecorCommissionDescriptionDivider"), 5},
    {TEXT("Image_47"), TEXT("Image_DecorNPCNameDivider"), 5},
    {TEXT("Image_48"), TEXT("Image_DecorNPCDescriptionDivider"), 5},
    {TEXT("Image_49"), TEXT("Image_DecorNPCStatusIcons"), 5},
    {TEXT("Image_51"), TEXT("Image_DecorExecutorEmblem"), 5},
    {TEXT("Image_52"), TEXT("Image_DecorExecutorDivider"), 5},
    {TEXT("Image_53"), TEXT("Image_DecorNPCStatusOrnament"), 5}
};
}

int32 OrganizeCommissionDispatchBlueprint()
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    if (!BP || !BP->WidgetTree || BP->ParentClass != UUserWidget::StaticClass()) return 1;
    auto* Root = Cast<UCanvasPanel>(BP->WidgetTree->RootWidget);
    if (!Root || BP->Animations.Num() || BP->Bindings.Num() || Root->GetChildrenCount() != UE_ARRAY_COUNT(Moves))
    {
        UE_LOG(LogTemp, Error, TEXT("DispatchSetup: unexpected structure, refusing mutation"));
        return 1;
    }
    for (const auto& Move : Moves)
    {
        UWidget* W = BP->WidgetTree->FindWidget(Move.Old);
        if (!W || W->GetParent() != Root || !Cast<UCanvasPanelSlot>(W->Slot) || BP->WidgetTree->FindWidget(Move.Name)) return 1;
        if (FString(Move.Name).StartsWith(TEXT("Text_")) ? !W->IsA<UTextBlock>() : !W->IsA<UImage>()) return 1;
    }
    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("DispatchOrganize_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_CommissionDispatch.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    BP->WidgetTree->Modify();
    auto Rename = [BP](UWidget* W, const TCHAR* Name)
    {
        const FName Old = W->GetFName();
        W->Modify();
        BP->OnVariableRenamed(Old, FName(Name));
        FBlueprintEditorUtils::ReplaceVariableReferences(BP, Old, FName(Name));
        W->SetDisplayLabel(Name);
        return W->Rename(Name, nullptr, REN_DontCreateRedirectors);
    };
    if (!Rename(Root, TEXT("Canvas_Root"))) return 1;
    const TCHAR* GroupNames[] = {TEXT("Canvas_Decorations_Background"), TEXT("Canvas_CommissionInfo"), TEXT("Canvas_NPCInfo"),
        TEXT("Canvas_PreparationPlaceholders"), TEXT("Canvas_ActionArtwork"), TEXT("Canvas_Decorations_Foreground")};
    TArray<UCanvasPanel*> Groups;
    for (int32 I = 0; I < UE_ARRAY_COUNT(GroupNames); ++I)
    {
        auto* Group = BP->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GroupNames[I]);
        BP->OnVariableAdded(Group->GetFName());
        Group->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        Group->SetClipping(EWidgetClipping::Inherit);
        auto* Slot = Root->AddChildToCanvas(Group);
        Slot->SetAnchors(FAnchors(0, 0, 1, 1));
        Slot->SetOffsets(FMargin(0));
        Slot->SetAlignment(FVector2D::ZeroVector);
        Slot->SetZOrder(I * 10);
        Groups.Add(Group);
    }
    // Full-stretch, zero-offset groups preserve the original coordinate space and DPI behavior.
    for (const auto& Move : Moves)
    {
        UWidget* W = BP->WidgetTree->FindWidget(Move.Old);
        auto* OldSlot = CastChecked<UCanvasPanelSlot>(W->Slot);
        const FAnchorData Layout = OldSlot->GetLayout();
        const bool bAutoSize = OldSlot->GetAutoSize();
        const int32 Z = OldSlot->GetZOrder();
        if (!Rename(W, Move.Name)) return 1;
        if (Move.bBound) W->bIsVariable = true;
        W->RemoveFromParent();
        auto* NewSlot = Groups[Move.Group]->AddChildToCanvas(W);
        NewSlot->SetLayout(Layout);
        NewSlot->SetAutoSize(bAutoSize);
        NewSlot->SetZOrder(Z);
        const FAnchorData Actual = NewSlot->GetLayout();
        if (Actual.Offsets != Layout.Offsets || Actual.Anchors != Layout.Anchors || Actual.Alignment != Layout.Alignment || NewSlot->GetAutoSize() != bAutoSize) return 1;
        UE_LOG(LogTemp, Display, TEXT("DispatchSetup %s -> %s/%s; slot preserved"), Move.Old, GroupNames[Move.Group], Move.Name);
    }
    BP->ParentClass = UCommissionDispatchUIBase::StaticClass();
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("DispatchSetup SAVED %d widgets in %d groups; backup=%s"), UE_ARRAY_COUNT(Moves), Groups.Num(), *Backup);
    return 0;
}
