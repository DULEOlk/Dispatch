#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 CleanupDispatchDataWidgets()
{
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("DispatchDataCleanup_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    auto* Prep=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation"));
    auto* BlackTemplate=Prep ? Cast<UTextBlock>(Prep->WidgetTree->FindWidget(TEXT("Text_NPCName"))) : nullptr;if(!BlackTemplate)return 1;
    const auto Black=BlackTemplate->GetColorAndOpacity();
    const TCHAR* Paths[]={TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch"),TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation"),TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"),TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed"),TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_RelatedObservationRow")};
    FSlateBrush ResultBrushes[3];
    auto* Complete=LoadObject<UWidgetBlueprint>(nullptr,Paths[3]);if(!Complete)return 1;
    for(int32 I=0;I<3;++I)
    {
        auto* Border=Cast<UBorder>(Complete->WidgetTree->FindWidget(FName(*FString::Printf(TEXT("Border_CarriedItemResult_%d"),I+1))));
        if(!Border)return 1;ResultBrushes[I]=Border->Background;
    }
    for(int32 Page=0;Page<5;++Page)
    {
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,Paths[Page]);if(!BP || !BP->WidgetTree)return 1;auto* Tree=BP->WidgetTree.Get();
        const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
        if(IFileManager::Get().Copy(*(Backup/(BP->GetName()+TEXT(".uasset"))),*File,false)!=COPY_OK)return 1;
        BP->Modify();Tree->Modify();
        Tree->ForEachWidget([Black](UWidget* W)
        {
            if(auto* Text=Cast<UTextBlock>(W))
                if(W->GetFName()!=TEXT("Text_LabelPreparation") && !W->GetName().StartsWith(TEXT("Text_InProgress")) && !W->GetName().StartsWith(TEXT("Text_Returned")))Text->SetColorAndOpacity(Black);
            if(auto* Rich=Cast<UObservationRichTextBlock>(W)){auto Style=Rich->GetCurrentDefaultTextStyle();Style.ColorAndOpacity=Black;Rich->SetDefaultTextStyle(Style);}
        });
        auto Remove=[BP,Tree](UWidget* W)
        {if(W){BP->OnVariableRemoved(W->GetFName());Tree->RemoveWidget(W);W->Rename(*MakeUniqueObjectName(GetTransientPackage(),W->GetClass(),W->GetFName()).ToString(),GetTransientPackage(),REN_DontCreateRedirectors);}};
        if(Page>=1 && Page<=3)
        {
            auto* Old=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_NPCStatus")));
            if(!Old)return 1;auto* Layout=Cast<UCanvasPanelSlot>(Old->Slot);auto* Parent=Cast<UCanvasPanel>(Old->GetParent());if(!Layout || !Parent)return 1;
            const auto Position=Layout->GetPosition();const auto Font=Old->GetFont();TArray<FString> Lines;Old->GetText().ToString().ParseIntoArrayLines(Lines);
            const TCHAR* Fields[]={TEXT("Health"),TEXT("Body"),TEXT("State"),TEXT("Trust")};
            const TCHAR* Labels[]={TEXT("健康"),TEXT("身体"),TEXT("状态"),TEXT("信任")};
            for(int32 I=0;I<4;++I)
            {
                FString Value=TEXT("—");for(auto Line:Lines){Line.ReplaceInline(TEXT(":"),TEXT("："));FString Key,V;if(Line.Split(TEXT("："),&Key,&V) && Key.TrimStartAndEnd()==Labels[I])Value=V.TrimStartAndEnd();}
                for(int32 Part=0;Part<2;++Part)
                {
                    const FName Name(*FString::Printf(TEXT("Text_NPC%s%s"),Fields[I],Part==0 ? TEXT("Label") : TEXT("")));
                    auto* Text=Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);Text->SetFont(Font);Text->SetColorAndOpacity(Black);Text->bIsVariable=Part==1;
                    Text->SetText(FText::FromString(Part==0 ? FString(Labels[I])+TEXT("：") : Value));Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);Text->SetClipping(EWidgetClipping::ClipToBounds);
                    auto* Slot=Parent->AddChildToCanvas(Text);Slot->SetPosition(Position+FVector2D(Part==0 ? 0.f : 80.f,I*28.f));Slot->SetSize(FVector2D(Part==0 ? 80.f : 132.f,32.f));
                }
            }
            Remove(Old);
        }
        if(Page==3)
        {
            Remove(Tree->FindWidget(TEXT("Text_ReturnedStamp")));
            for(int32 I=1;I<=3;++I)
            {
                auto* Old=Cast<UBorder>(Tree->FindWidget(FName(*FString::Printf(TEXT("Border_CarriedItemResult_%d"),I))));if(!Old)return 1;
                auto* Parent=Cast<UCanvasPanel>(Old->GetParent());auto* Layout=Cast<UCanvasPanelSlot>(Old->Slot);if(!Parent || !Layout)return 1;
                auto* Switcher=Tree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(),FName(*FString::Printf(TEXT("Switcher_CarriedItemResult_%d"),I)));Switcher->bIsVariable=true;
                auto* Slot=Parent->AddChildToCanvas(Switcher);Slot->SetLayout(Layout->GetLayout());Slot->SetSize(FVector2D(128.f,34.f));Switcher->SetVisibility(ESlateVisibility::Collapsed);
                const TCHAR* Types[]={TEXT("Used"),TEXT("Lost"),TEXT("Returned")};
                for(int32 State=0;State<3;++State)
                {auto* Image=Tree->ConstructWidget<UImage>(UImage::StaticClass(),FName(*FString::Printf(TEXT("Image_CarriedResult%s_%d"),Types[State],I)));Image->SetBrush(ResultBrushes[State]);Image->SetVisibility(ESlateVisibility::HitTestInvisible);Switcher->AddChild(Image);}
                if(auto* Label=Old->GetContent()){Old->SetContent(nullptr);Remove(Label);}Remove(Old);
            }
            if(auto* Report=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_ExecutionReport"))))
            {Report->SetText(FText::FromString(TEXT("　　暂无执行报告。")));Report->SetLineHeightPercentage(1.35f);}
        }
        Tree->ForEachWidget([BP](UWidget* W){if(!BP->WidgetVariableNameToGuidMap.Contains(W->GetFName()))BP->OnVariableAdded(W->GetFName());});
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("DispatchDataCleanup: saved; independent four status values, three outcomes in each slot, black content text; backup=%s"),*Backup);return 0;
}

