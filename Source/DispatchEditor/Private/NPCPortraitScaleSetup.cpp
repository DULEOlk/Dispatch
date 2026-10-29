#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 ScaleNPCPortraits()
{
    const TCHAR* Pages[] = {
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation.WBP_DispatchPage_Preparation"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress.WBP_DispatchPage_InProgress"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed.WBP_DispatchPage_Completed")};
    const float Scale = 1.20f;
    for (const TCHAR* PagePath : Pages)
    {
        auto* BP = LoadObject<UWidgetBlueprint>(nullptr, PagePath);
        auto* Image = BP && BP->WidgetTree ? Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_NPCPortrait"))) : nullptr;
        auto* Slot = Image ? Cast<UCanvasPanelSlot>(Image->Slot) : nullptr;
        if (!BP || !Image || !Slot) return 1;
        const FString File = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), TEXT(".uasset"));
        const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
            (TEXT("NPCPortraitScale_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) /
            FPaths::GetCleanFilename(File);
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
        if (IFileManager::Get().Copy(*Backup, *File, false) != COPY_OK) return 1;
        BP->Modify(); Image->Modify(); Slot->Modify();
        const FVector2D OldSize = Slot->GetSize();
        if (OldSize.X <= 0.f || OldSize.Y <= 0.f) return 1;
        const FVector2D OldPosition = Slot->GetPosition();
        const FVector2D Alignment = Slot->GetAlignment();
        const FVector2D Center = OldPosition + OldSize * Alignment;
        const FVector2D NewSize = OldSize * Scale;
        Slot->SetSize(NewSize);
        Slot->SetPosition(Center - NewSize * Alignment);
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status == BS_Error) return 1;
        FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
        if (!UPackage::SavePackage(BP->GetOutermost(), BP, *File, Args)) return 1;
        UE_LOG(LogTemp, Display, TEXT("NPCPortraitScale: %s %.2fx%.2f -> %.2fx%.2f at %s; backup=%s"),
            *GetNameSafe(BP), OldSize.X, OldSize.Y, NewSize.X, NewSize.Y, *Slot->GetPosition().ToString(), *Backup);
    }
    return 0;
}
