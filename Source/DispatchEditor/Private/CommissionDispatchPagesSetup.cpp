#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

namespace
{
constexpr TCHAR PageFolder[] = TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/");
const FVector2D PageOrigin(852.f, 80.f);
const FVector2D PageSize(740.f, 960.f);

void GatherOwnWidgets(UWidget* Widget, TArray<UWidget*>& Widgets)
{
    Widgets.Add(Widget);
    if (auto* Panel = Cast<UPanelWidget>(Widget))
        for (auto* Child : Panel->GetAllChildren()) GatherOwnWidgets(Child, Widgets);
}

UCanvasPanel* AddCanvas(UWidgetTree* Tree, UCanvasPanel* Parent, FName Name, int32 Z)
{
    auto* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
    Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (Parent)
    {
        auto* Slot = Parent->AddChildToCanvas(Canvas);
        Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        Slot->SetOffsets(FMargin(0.f));
        Slot->SetZOrder(Z);
    }
    return Canvas;
}

bool Compile(UWidgetBlueprint* BP)
{
    // UE 5.6 tracks GUIDs for all source widgets, including non-variable canvases/images.
    BP->WidgetTree->ForEachWidget([BP](UWidget* Widget)
    {
        if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
            BP->OnVariableAdded(Widget->GetFName());
    });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP->Status != BS_Error;
}
}

/** One-time migration. Re-running only checks the split and preserves all authored page layouts. */
int32 SplitCommissionDispatchPages()
{
    auto* Parent = LoadObject<UWidgetBlueprint>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch"));
    if (!Parent || !Parent->WidgetTree || Parent->Animations.Num() != 0) return 1;
    auto* Tree = Parent->WidgetTree.Get();
    const TCHAR* Suffixes[] = {TEXT("Preparation"), TEXT("InProgress"), TEXT("Completed")};
    const TCHAR* Instances[] = {TEXT("Page_Preparation"), TEXT("Page_InProgress"), TEXT("Page_Completed")};
    if (auto* Existing = Cast<UWidgetSwitcher>(Tree->FindWidget(TEXT("Switcher_DispatchPages"))))
    {
        if (Existing->GetChildrenCount() != 3) return 1;
        for (int32 I = 0; I < 3; ++I)
        {
            const FString Path = FString(PageFolder) + TEXT("WBP_DispatchPage_") + Suffixes[I];
            auto* BP = LoadObject<UWidgetBlueprint>(nullptr, *Path);
            auto* Child = Cast<UCommissionDispatchPageBase>(Existing->GetChildAt(I));
            if (!BP || !Child || Child->GetFName() != FName(Instances[I]) || Child->GetClass() != BP->GeneratedClass) return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("DispatchPages: already split; preserving all authored layouts"));
        return 0;
    }
    auto* Root = Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Canvas_Root")));
    if (!Root) return 1;
    const TCHAR* Groups[] = {TEXT("Canvas_NPCInfo"), TEXT("Canvas_PreparationPlaceholders"), TEXT("Canvas_ActionArtwork")};
    const TCHAR* Extras[] = {
        TEXT("Image_DecorReactionFrame"), TEXT("Image_DecorPreparationHeadingBanner"),
        TEXT("Image_DecorNPCNameDivider"), TEXT("Image_DecorNPCDescriptionDivider"),
        TEXT("Image_DecorNPCStatusIcons"), TEXT("Image_DecorExecutorEmblem"),
        TEXT("Image_DecorExecutorDivider"), TEXT("Image_DecorNPCStatusOrnament")};
    TArray<UWidget*> MoveGroups, MoveExtras, MoveWidgets;
    for (const TCHAR* Name : Groups)
    {
        auto* Widget = Cast<UCanvasPanel>(Tree->FindWidget(Name));
        if (!Widget || Widget->GetParent() != Root) return 1;
        auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
        if (!Slot || Slot->GetAnchors().Minimum != FVector2D::ZeroVector
            || Slot->GetAnchors().Maximum != FVector2D(1.f) || !Slot->GetPosition().IsNearlyZero()) return 1;
        MoveGroups.Add(Widget);
        GatherOwnWidgets(Widget, MoveWidgets);
    }
    for (const TCHAR* Name : Extras)
    {
        auto* Widget = Tree->FindWidget(Name);
        auto* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
        if (!Slot || Slot->GetPosition().X < PageOrigin.X || !Widget->GetParent()) return 1;
        MoveExtras.Add(Widget);
        MoveWidgets.Add(Widget);
    }
    for (const TCHAR* Suffix : Suffixes)
        if (FPackageName::DoesPackageExist(FString(PageFolder) + TEXT("WBP_DispatchPage_") + Suffix)) return 1;

    const FString Filename = FPackageName::LongPackageNameToFilename(Parent->GetOutermost()->GetName(), TEXT(".uasset"));
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
        (TEXT("DispatchPages_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup, true);
    if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_CommissionDispatch.uasset")), *Filename, false) != COPY_OK) return 1;

    TArray<UWidgetBlueprint*> Pages;
    for (const TCHAR* Suffix : Suffixes)
    {
        const FString Name = FString(TEXT("WBP_DispatchPage_")) + Suffix;
        auto* BP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
            UCommissionDispatchPageBase::StaticClass(), CreatePackage(*(FString(PageFolder) + Name)), FName(*Name), BPTYPE_Normal,
            UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
        if (!BP || !BP->WidgetTree) return 1;
        BP->WidgetTree->RootWidget = AddCanvas(BP->WidgetTree, nullptr, TEXT("Canvas_Root"), 0);
        BP->WidgetTree->RootWidget->SetClipping(EWidgetClipping::Inherit);
        Pages.Add(BP);
    }
    auto* PrepTree = Pages[0]->WidgetTree.Get();
    auto* PrepRoot = CastChecked<UCanvasPanel>(PrepTree->RootWidget);
    auto* Back = AddCanvas(PrepTree, PrepRoot, TEXT("Canvas_Decorations_Background"), 0);
    auto* Front = AddCanvas(PrepTree, PrepRoot, TEXT("Canvas_Decorations_Foreground"), 50);
    // Keep original group transforms (foreground is shifted -4px).
    for (auto* Canvas : {Back, Front})
    {
        auto* Original = Tree->FindWidget(Canvas->GetFName());
        auto* OriginalSlot = Original ? Cast<UCanvasPanelSlot>(Original->Slot) : nullptr;
        if (!OriginalSlot) return 1;
        CastChecked<UCanvasPanelSlot>(Canvas->Slot)->SetLayout(OriginalSlot->GetLayout());
    }
    // Rename every widget owned by this tree, never the private tree of a nested user widget.
    for (auto* Widget : MoveWidgets)
    {
        auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
        auto* Image = Cast<UImage>(Widget);
        auto* Text = Cast<UTextBlock>(Widget);
        UE_LOG(LogTemp, Display, TEXT("DispatchPagesAudit: %s parent=%s pos=%s size=%s resource=%s text=[%s]"),
            *Widget->GetName(), *GetNameSafe(Widget->GetParent()), Slot ? *Slot->GetPosition().ToString() : TEXT("nested"),
            Slot ? *Slot->GetSize().ToString() : TEXT("nested"), Image ? *GetPathNameSafe(Image->GetBrush().GetResourceObject()) : TEXT("-"),
            Text ? *Text->GetText().ToString().Replace(TEXT("\n"), TEXT(" / ")) : TEXT(""));
        if (!Tree->TryMoveWidgetToNewTree(Widget, PrepTree)) return 1;
        Parent->OnVariableRemoved(Widget->GetFName());
        if (Widget->bIsVariable) Pages[0]->OnVariableAdded(Widget->GetFName());
    }
    for (auto* Group : MoveGroups)
    {
        const FAnchorData Layout = CastChecked<UCanvasPanelSlot>(Group->Slot)->GetLayout();
        const int32 Z = CastChecked<UCanvasPanelSlot>(Group->Slot)->GetZOrder();
        Group->RemoveFromParent();
        auto* Slot = PrepRoot->AddChildToCanvas(Group);
        Slot->SetLayout(Layout); Slot->SetZOrder(Z);
        for (auto* Child : CastChecked<UCanvasPanel>(Group)->GetAllChildren())
        {
            auto* ChildSlot = CastChecked<UCanvasPanelSlot>(Child->Slot);
            ChildSlot->SetPosition(ChildSlot->GetPosition() - PageOrigin);
        }
    }
    for (auto* Extra : MoveExtras)
    {
        auto* Slot = CastChecked<UCanvasPanelSlot>(Extra->Slot);
        const FAnchorData Layout = Slot->GetLayout();
        const bool bAutoSize = Slot->GetAutoSize();
        const int32 Z = Slot->GetZOrder();
        auto* Destination = Extra->GetParent()->GetFName() == Back->GetFName() ? Back : Front;
        Extra->RemoveFromParent();
        Slot = Destination->AddChildToCanvas(Extra);
        Slot->SetLayout(Layout); Slot->SetAutoSize(bAutoSize); Slot->SetZOrder(Z);
        Slot->SetPosition(Slot->GetPosition() - PageOrigin);
    }
    for (int32 I = 1; I < 3; ++I)
    {
        auto* PageTree = Pages[I]->WidgetTree.Get();
        auto* PageRoot = CastChecked<UCanvasPanel>(PageTree->RootWidget);
        AddCanvas(PageTree, PageRoot, TEXT("Canvas_NPCInfo"), 0);
        AddCanvas(PageTree, PageRoot, TEXT("Canvas_Content"), 10);
        AddCanvas(PageTree, PageRoot, TEXT("Canvas_Actions"), 20);
    }
    for (auto* Page : Pages)
    {
        if (!Compile(Page)) return 1;
        auto* Default = Page->GeneratedClass->GetDefaultObject<UUserWidget>();
        Default->DesignSizeMode = EDesignPreviewSizeMode::Custom;
        Default->DesignTimeSize = PageSize;
    }
    auto* Switcher = Tree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Switcher_DispatchPages"));
    Switcher->bIsVariable = true;
    Parent->OnVariableAdded(Switcher->GetFName());
    Switcher->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* SwitchSlot = Root->AddChildToCanvas(Switcher);
    SwitchSlot->SetPosition(PageOrigin); SwitchSlot->SetSize(PageSize); SwitchSlot->SetZOrder(20);
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Page = Tree->ConstructWidget<UCommissionDispatchPageBase>(Pages[I]->GeneratedClass.Get(), FName(Instances[I]));
        Page->bIsVariable = true;
        Page->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        Parent->OnVariableAdded(Page->GetFName());
        Switcher->AddChild(Page);
    }
    Switcher->SetActiveWidgetIndex(0);
    if (!Compile(Parent)) return 1;
    FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
    Pages.Add(Parent);
    for (auto* BP : Pages)
    {
        FAssetRegistryModule::AssetCreated(BP);
        const FString Target = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
        if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Target, Args)) return 1;
        UE_LOG(LogTemp, Display, TEXT("DispatchPages: saved %s"), *Target);
    }
    UE_LOG(LogTemp, Display, TEXT("DispatchPages: complete; original backup=%s"), *Backup);
    return 0;
}

