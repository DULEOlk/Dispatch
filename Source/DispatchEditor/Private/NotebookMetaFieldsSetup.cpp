#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/CanvasPanel.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 AuditNotebookMetaLayout()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"));if(!BP || !BP->WidgetTree)return 1;
    BP->WidgetTree->ForEachWidget([](UWidget* W)
    {
        if(auto* Text=Cast<UTextBlock>(W))
        {
            const auto Value=Text->GetText().ToString();
            if(W->GetName().Contains(TEXT("Meta")) || Value.Contains(TEXT("委托人")) || Value.Contains(TEXT("报酬")))
            {
                auto* Slot=Cast<UCanvasPanelSlot>(W->Slot);
                UE_LOG(LogTemp,Display,TEXT("NotebookMetaAudit: %s parent=%s text=[%s] pos=%s size=%s font=%.1f anchor=%s/%s align=%s z=%d"),*W->GetName(),*GetNameSafe(W->GetParent()),*Value.Replace(TEXT("\n"),TEXT(" / ")),
                    Slot?*Slot->GetPosition().ToString():TEXT("-"),Slot?*Slot->GetSize().ToString():TEXT("-"),Text->GetFont().Size,
                    Slot?*Slot->GetAnchors().Minimum.ToString():TEXT("-"),Slot?*Slot->GetAnchors().Maximum.ToString():TEXT("-"),Slot?*Slot->GetAlignment().ToString():TEXT("-"),Slot?Slot->GetZOrder():0);
            }
        }
    });return 0;
}

int32 SplitNotebookMetaFields()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"));
    auto* Tree=BP?BP->WidgetTree.Get():nullptr;if(!Tree)return 1;
    auto* Parent=Cast<UCanvasPanel>(Tree->FindWidget(TEXT("Panel_QuestDetailContent")));if(!Parent)return 1;
    auto* OldValue=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_Meta")));
    auto* OldLabel=Cast<UTextBlock>(Tree->FindWidget(TEXT("TextBlock_73")));
    auto* ValueStyle=OldValue?OldValue:Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_QuestRequester")));
    auto* LabelStyle=OldLabel?OldLabel:Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_QuestRequesterLabel")));
    if(!ValueStyle || !LabelStyle)return 1;
    const auto ValueFont=ValueStyle->GetFont(),LabelFont=LabelStyle->GetFont();
    const auto ValueInk=ValueStyle->GetColorAndOpacity(),LabelInk=LabelStyle->GetColorAndOpacity();
    const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("NotebookMeta_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    if(IFileManager::Get().Copy(*(Backup/TEXT("WBP_PlayerNotebook.uasset")),*File,false)!=COPY_OK)return 1;
    BP->Modify();Tree->Modify();
    const TCHAR* Names[]={TEXT("Text_QuestRequester"),TEXT("Text_QuestLocation"),TEXT("Text_QuestReward")};
    const TCHAR* Labels[]={TEXT("委托人"),TEXT("地点"),TEXT("报酬")};
    for(int32 I=0;I<3;++I)
    {
        for(int32 J=0;J<2;++J)
        {
            const bool bLabel=J==0;
            const FName Name(bLabel?FString(Names[I])+TEXT("Label"):FString(Names[I]));
            auto* Text=Cast<UTextBlock>(Tree->FindWidget(Name));
            if(!Text){Text=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);Parent->AddChildToCanvas(Text);BP->OnVariableAdded(Name);}
            Text->SetText(FText::FromString(bLabel?Labels[I]:TEXT("—")));
            Text->SetFont(bLabel?LabelFont:ValueFont);Text->SetColorAndOpacity(bLabel?LabelInk:ValueInk);
            Text->SetAutoWrapText(false);Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
            Text->SetClipping(EWidgetClipping::ClipToBounds);Text->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* Slot=CastChecked<UCanvasPanelSlot>(Text->Slot);
            Slot->SetAnchors(FAnchors(0,0));Slot->SetAlignment(FVector2D::ZeroVector);Slot->SetAutoSize(false);
            Slot->SetPosition(FVector2D(bLabel?64.f:132.f,676.f+24.f*I));
            Slot->SetSize(FVector2D(bLabel?64.f:350.f,24.f));Slot->SetZOrder(0);
        }
    }
    for(auto* Old:{OldValue,OldLabel})if(Old)
    {
        BP->OnVariableRemoved(Old->GetFName());Tree->RemoveWidget(Old);
        Old->Rename(*MakeUniqueObjectName(GetTransientPackage(),Old->GetClass()).ToString(),GetTransientPackage(),REN_DontCreateRedirectors|REN_NonTransactional);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);
    if(BP->Status==BS_Error)return 1;
    FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;
    if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    UE_LOG(LogTemp,Display,TEXT("NotebookMeta: saved three independent label/value rows; backup=%s"),*Backup);
    return 0;
}

