#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 MoveVerticalInkBehindPageText()
{
    const TCHAR* Path=TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch");
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,Path);if(!BP||!BP->WidgetTree)return 1;
    auto* Ink=Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_DecorVerticalInk")));
    auto* Background=Cast<UCanvasPanel>(BP->WidgetTree->FindWidget(TEXT("Canvas_Decorations_Background")));
    auto* OldSlot=Ink?Cast<UCanvasPanelSlot>(Ink->Slot):nullptr;
    if(!Ink||!Background||!OldSlot)return 1;
    if(Ink->GetParent()==Background)
    {
        UE_LOG(LogTemp,Display,TEXT("VerticalInkLayerFix: already behind page text"));return 0;
    }
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("VerticalInkLayerFix_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_CommissionDispatch.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);if(IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK)return 1;
    const FAnchorData Layout=OldSlot->GetLayout();const bool bAutoSize=OldSlot->GetAutoSize();
    BP->Modify();BP->WidgetTree->Modify();Ink->Modify();Ink->RemoveFromParent();
    auto* NewSlot=Background->AddChildToCanvas(Ink);NewSlot->SetLayout(Layout);NewSlot->SetAutoSize(bAutoSize);NewSlot->SetZOrder(0);
    Ink->SetVisibility(ESlateVisibility::HitTestInvisible);
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
    FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    UE_LOG(LogTemp,Display,TEXT("VerticalInkLayerFix SAVED: Image_DecorVerticalInk moved to Canvas_Decorations_Background; layout preserved; backup=%s"),*Backup);
    return 0;
}
