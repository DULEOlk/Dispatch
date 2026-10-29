#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 AuditNotebookReadingSpace()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"));if(!BP || !BP->WidgetTree)return 1;
    BP->WidgetTree->ForEachWidget([](UWidget* W)
    {
        auto* S=Cast<UCanvasPanelSlot>(W->Slot);if(!S)return;
        if(GetNameSafe(W->GetParent())==TEXT("Panel_QuestDetailContent") || W->GetName().Contains(TEXT("Divider")))
            UE_LOG(LogTemp,Display,TEXT("NotebookReadingAudit: %s type=%s parent=%s pos=%s size=%s anchors=%s/%s align=%s"),*W->GetName(),*W->GetClass()->GetName(),*GetNameSafe(W->GetParent()),*S->GetPosition().ToString(),*S->GetSize().ToString(),*S->GetAnchors().Minimum.ToString(),*S->GetAnchors().Maximum.ToString(),*S->GetAlignment().ToString());
    });return 0;
}
int32 ApplyNotebookReadingSpace()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"));auto* Tree=BP?BP->WidgetTree.Get():nullptr;if(!Tree)return 1;
    auto Slot=[&](const TCHAR* Name){auto* W=Tree->FindWidget(Name);return W?Cast<UCanvasPanelSlot>(W->Slot):nullptr;};
    auto* Image=Slot(TEXT("QuestDetailImage"));auto* Description=Slot(TEXT("Text_Description"));
    auto* Divider=Slot(TEXT("Image_25"));auto* LowerLine=Slot(TEXT("Image_32"));
    auto* Left=Slot(TEXT("Image_34"));auto* Right=Slot(TEXT("Image_40"));
    if(!Image||!Description||!Divider||!LowerLine||!Left||!Right||!Slot(TEXT("TextBlock_1"))||!Slot(TEXT("Image_35"))||!Slot(TEXT("Image_36")))return 1;
    if(FMath::IsNearlyEqual(Image->GetSize().Y,310.859f,1.f))
    {UE_LOG(LogTemp,Display,TEXT("NotebookReadingSpace: compact layout already applied; no write"));return 0;}
    if(!FMath::IsNearlyEqual(Image->GetSize().Y,414.479f,1.f) || !FMath::IsNearlyEqual(Description->GetSize().Y,94.613f,1.f))
    {UE_LOG(LogTemp,Error,TEXT("NotebookReadingSpace: layout differs from audited baseline; audit before editing"));return 1;}
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("NotebookReadingSpace_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    if(IFileManager::Get().Copy(*(Backup/TEXT("WBP_PlayerNotebook.uasset")),*File,false)!=COPY_OK)return 1;
    BP->Modify();Tree->Modify();const auto OldSize=Image->GetSize();const float Delta=OldSize.Y*.25f;
    Image->SetPosition(Image->GetPosition()+FVector2D(OldSize.X*.125f,0));Image->SetSize(OldSize*.75f);
    Divider->SetPosition(Divider->GetPosition()-FVector2D(0,Delta));
    Left->SetPosition(Left->GetPosition()+FVector2D(OldSize.X*.125f,0));Left->SetSize(Left->GetSize()*.75f);
    Right->SetPosition(Right->GetPosition()-FVector2D(OldSize.X*.125f,0));Right->SetSize(Right->GetSize()*.75f);
    // Compress the lower ornament group toward its existing requirement text, reclaiming 32 units for prose.
    LowerLine->SetPosition(LowerLine->GetPosition()+FVector2D(0,32));
    for(const TCHAR* Name:{TEXT("TextBlock_1"),TEXT("Image_35"),TEXT("Image_36")})
    {auto* S=Slot(Name);S->SetPosition(S->GetPosition()+FVector2D(0,8));}
    Description->SetPosition(Description->GetPosition()-FVector2D(0,Delta));
    Description->SetSize(Description->GetSize()+FVector2D(0,Delta+32));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
    FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    UE_LOG(LogTemp,Display,TEXT("NotebookReadingSpace: image=%s prose=%s divider up=%.2f lower decoration compact=32; backup=%s"),*Image->GetSize().ToString(),*Description->GetSize().ToString(),Delta,*Backup);
    return 0;
}

int32 RestoreNotebookCornerImage()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"));
    auto* Tree=BP?BP->WidgetTree.Get():nullptr;
    auto* Canvas=Tree?Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Panel_QuestDetailContent"))):nullptr;
    if(!Canvas)return 1;
    if(Tree->FindWidget(TEXT("QuestMapImage")) && BP->WidgetVariableNameToGuidMap.Contains(TEXT("QuestMapImage")))
    {UE_LOG(LogTemp,Display,TEXT("NotebookCornerImage: already exists, no write"));return 0;}
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("NotebookCornerImage_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    if(IFileManager::Get().Copy(*(Backup/TEXT("WBP_PlayerNotebook.uasset")),*File,false)!=COPY_OK)return 1;
    BP->Modify();Tree->Modify();Canvas->Modify();
    auto* Image=Cast<UImage>(Tree->FindWidget(TEXT("QuestMapImage")));
    if(!Image)Image=Tree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("QuestMapImage"));
    Image->bIsVariable=true;
    Image->SetVisibility(ESlateVisibility::Hidden);
    auto* Slot=Cast<UCanvasPanelSlot>(Image->Slot);
    if(!Slot)Slot=Canvas->AddChildToCanvas(Image);
    Slot->SetAnchors(FAnchors(.5f,.5f));Slot->SetAlignment(FVector2D::ZeroVector);
    // Original authored slot, recorded in NotebookReadingAudit before its accidental deletion.
    Slot->SetPosition(FVector2D(111.927f,175.928f));Slot->SetSize(FVector2D(288.709f,306.186f));Slot->SetZOrder(0);
    BP->OnVariableAdded(Image->GetFName());
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
    FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;
    if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    UE_LOG(LogTemp,Display,TEXT("NotebookCornerImage: restored QuestMapImage parent=%s pos=%s size=%s backup=%s"),*Canvas->GetName(),*Slot->GetPosition().ToString(),*Slot->GetSize().ToString(),*Backup);
    return 0;
}
