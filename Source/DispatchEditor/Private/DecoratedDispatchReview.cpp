#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/ScrollBox.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

int32 AuditDecoratedDispatchPages()
{
    for(const TCHAR* Suffix:{TEXT("Preparation"),TEXT("InProgress"),TEXT("Completed")})
    {
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,*(FString(TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_"))+Suffix));
        if(!BP || !BP->WidgetTree) return 1;
        BP->WidgetTree->ForEachWidget([Suffix](UWidget* W)
        {
            auto* Text=Cast<UTextBlock>(W);auto* Image=Cast<UImage>(W);auto* Layout=Cast<UCanvasPanelSlot>(W->Slot);
            UE_LOG(LogTemp,Display,TEXT("DecorAudit: %s %s parent=%s text=[%s] brush=%s vis=%d pos=%s size=%s z=%d"),Suffix,*W->GetName(),*GetNameSafe(W->GetParent()),Text ? *Text->GetText().ToString().Replace(TEXT("\n"),TEXT(" / ")) : TEXT(""),Image ? *GetPathNameSafe(Image->GetBrush().GetResourceObject()) : TEXT(""),int32(W->GetVisibility()),Layout ? *Layout->GetPosition().ToString():TEXT("-"),Layout ? *Layout->GetSize().ToString():TEXT("-"),Layout ? Layout->GetZOrder():0);
        });
    }
    return 0;
}

int32 TunePreparationBannerInk()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation"));
    auto* Text=BP && BP->WidgetTree?Cast<UTextBlock>(BP->WidgetTree->FindWidget(TEXT("Text_LabelPreparation"))):nullptr;
    if(!Text)return 1;
    const auto File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
    const auto Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("PreparationBannerInk_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")))/TEXT("WBP_DispatchPage_Preparation.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup),true);if(IFileManager::Get().Copy(*Backup,*File,false)!=COPY_OK)return 1;
    BP->Modify();Text->Modify();Text->SetColorAndOpacity(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("EAD7AF"))));
    FBlueprintEditorUtils::MarkBlueprintAsModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
    FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    UE_LOG(LogTemp,Display,TEXT("PreparationBannerInk: Text_LabelPreparation=#EAD7AF; font/layout retained; backup=%s"),*Backup);return 0;
}

namespace {
bool RenderDecoratedDesk(UCommissionDispatchUIBase* Desk,const FString& Name)
{
    const FVector2D Size(1920,1080);auto Slate=Desk->TakeWidget();auto Window=SNew(SVirtualWindow).Size(Size);Window->SetContent(Slate);
    FHittestGrid HitGrid;FWidgetRenderer Renderer(true);auto* Target=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,true);
    if(!Target) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();FSlateApplication::Get().RegisterVirtualWindow(Window);
    for(int32 I=0;I<4;++I)
    {
        auto* Page=Desk->GetPage(Desk->GetPageMode());
        if(Page) if(auto Cached=Page->GetCachedWidget();Cached.IsValid()) Cached->Tick(Page->GetCachedGeometry(),I*.016,.016f);
        Renderer.DrawWindow(Target,HitGrid,Window,1.f,Size,.016f);
    }
    FlushRenderingCommands();TArray<FColor> Pixels;bool bOk=Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Automation/DecoratedDispatch");IFileManager::Get().MakeDirectory(*Folder,true);
    bOk=bOk && FFileHelper::CreateBitmap(*(Folder/(Name+TEXT(".bmp"))),1920,1080,Pixels.GetData());
    auto* Page=Desk->GetPage(Desk->GetPageMode());
    if(auto* Scroll=Cast<UScrollBox>(Page->FindPageWidget(TEXT("Scroll_RelatedObservations"))))
        UE_LOG(LogTemp,Display,TEXT("DecorPreview: %s view=%s overflow=%.2f empty=%d"),*Name,*Scroll->GetCachedGeometry().GetLocalSize().ToString(),Scroll->GetScrollOffsetOfEnd(),int32(Page->FindPageWidget(TEXT("Canvas_ObservationEmptyState"))->GetVisibility()));
    FSlateApplication::Get().UnregisterVirtualWindow(Window);
    UE_LOG(LogTemp,Display,TEXT("DecorPreview: %s saved=%d"),*Name,bOk);return bOk;
}
void SetPageText(UCommissionDispatchPageBase* Page,const TCHAR* Name,const TCHAR* Value)
{if(auto* Text=Cast<UTextBlock>(Page->FindPageWidget(Name))) Text->SetText(FText::FromString(Value));}

void PreviewDecoratedDispatch()
{
    IConsoleManager::Get().ProcessUserConsoleInput(TEXT("Dispatch.PreviewExistingData"),*GLog,nullptr);
}
}
static FAutoConsoleCommand DecoratedPreviewCommand(TEXT("Dispatch.PreviewDecoratedPages"),TEXT("Render current authored pages with coherent isolated visual sample data."),FConsoleCommandDelegate::CreateStatic(&PreviewDecoratedDispatch));

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Blueprint/WidgetNavigation.h"
#include "Animation/WidgetAnimation.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

int32 OrganizeDecoratedDispatchPages()
{
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("DecoratedReview_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    const TPair<FString,FString> DecorNames[]={
        {TEXT("01_斜向批注"),TEXT("Image_DecorDiagonalNotes")},{TEXT("02_横向批注"),TEXT("Image_DecorHorizontalNotes")},
        {TEXT("03_左下墨痕"),TEXT("Image_DecorLowerLeftInk")},{TEXT("04_竖向墨点"),TEXT("Image_DecorVerticalInk")},
        {TEXT("01_散点墨斑"),TEXT("Image_DecorInkSpots")},{TEXT("02_斜向滴痕"),TEXT("Image_DecorDiagonalDrips")},
        {TEXT("04_稀疏飞溅"),TEXT("Image_DecorSparseSplatters")},{TEXT("物品栏_右侧墨痕批注"),TEXT("Image_DecorCarriedNotes")},
        {TEXT("报告下缘_横向批注"),TEXT("Image_DecorReportNotes")},{TEXT("见闻区_污渍批注细框"),TEXT("Image_DecorObservationFrame")},
        {TEXT("卡片小污渍_01"),TEXT("Image_DecorSmallStain01")},{TEXT("卡片小污渍_06"),TEXT("Image_DecorSmallStain06")},
        {TEXT("UI_Wax_Seal_Broken_Transparent"),TEXT("Image_DecorBrokenSeal")}};
    const TCHAR* Paths[]={TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Preparation"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed")};
    for(int32 Index=0;Index<4;++Index)
    {
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,Paths[Index]);if(!BP || !BP->WidgetTree)return 1;
        auto* Tree=BP->WidgetTree.Get();const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
        if(IFileManager::Get().Copy(*(Backup/(BP->GetName()+TEXT(".uasset"))),*File,false)!=COPY_OK)return 1;
        BP->Modify();Tree->Modify();
        TArray<UWidget*> Widgets;Tree->GetAllWidgets(Widgets);
        for(auto* W:Widgets)
            if(auto* Image=Cast<UImage>(W))
            {
                auto* Resource=Image->GetBrush().GetResourceObject();if(!Resource)continue;
                FString NewName;
                for(const auto& Pair:DecorNames)if(Resource->GetName()==Pair.Key){NewName=Pair.Value;break;}
                if(NewName.IsEmpty())continue;
                // Artwork must not intercept the real list/slot/button underneath its transparent bounds.
                Image->SetVisibility(ESlateVisibility::HitTestInvisible);
                if(W->GetName()!=NewName && (!Tree->FindWidget(FName(*NewName)) || !W->GetName().StartsWith(TEXT("Image_Decor"))))
                {
                    const FName Old=W->GetFName();const FName New=Tree->FindWidget(FName(*NewName))
                        ? MakeUniqueObjectName(Tree,W->GetClass(),FName(*NewName)) : FName(*NewName);
                    BP->OnVariableRenamed(Old,New);W->Rename(*New.ToString());W->SetDisplayLabel(New.ToString());
                    for(auto& Binding:BP->Bindings)if(Binding.ObjectName==Old.ToString())Binding.ObjectName=New.ToString();
                    for(const auto& Animation:BP->Animations)for(auto& Binding:Animation->AnimationBindings)if(Binding.WidgetName==Old)Binding.WidgetName=New;
                    Tree->ForEachWidget([Old,New](UWidget* Other){if(Other->Navigation)Other->Navigation->TryToRenameBinding(Old,New);});
                    FBlueprintEditorUtils::ReplaceVariableReferences(BP,Old,New);
                    UE_LOG(LogTemp,Display,TEXT("DecorOrganize: %s %s -> %s"),*BP->GetName(),*Old.ToString(),*New.ToString());
                }
            }
        auto Fit=[Tree](const TCHAR* Name,FVector2D Position,FVector2D Size,int32 FontSize,bool bWrap,float LineHeight=1.f)
        {
            auto* Text=Cast<UTextBlock>(Tree->FindWidget(Name));if(!Text)return;
            auto* Layout=Cast<UCanvasPanelSlot>(Text->Slot);if(!Layout)return;
            Layout->SetAutoSize(false);Layout->SetPosition(Position);Layout->SetSize(Size);
            auto Font=Text->GetFont();Font.Size=FontSize;Text->SetFont(Font);Text->SetAutoWrapText(bWrap);Text->SetLineHeightPercentage(LineHeight);
            Text->SetClipping(EWidgetClipping::ClipToBounds);if(!bWrap)Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        };
        if(Index==0)
        {
            // Keep the artist's current shared description layout, including the expanded text area.
            Fit(TEXT("Text_SpecialRequirements"),FVector2D(384.379f,773.136f),FVector2D(330.f,72.f),18,true);
        }
        else if(Index==1)
        {
            Fit(TEXT("Text_NPCName"),FVector2D(303.223f,38.234f),FVector2D(375.f,42.f),22,false);
            Fit(TEXT("Text_NPCDescription"),FVector2D(303.223f,96.012f),FVector2D(335.f,88.f),16,true);
            Fit(TEXT("Text_NPCStatus"),FVector2D(352.064f,206.406f),FVector2D(255.f,124.f),18,false,1.1f);
            Fit(TEXT("Text_NPCReaction"),FVector2D(126.f,352.f),FVector2D(500.f,110.f),20,true);
            if(auto* Reply=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_NPCReaction"))))Reply->SetJustification(ETextJustify::Center);
        }
        else
        {
            Fit(TEXT("Text_NPCStatus"),FVector2D(300.f,148.f),FVector2D(210.f,125.f),20,false,1.04f);
            if(auto* Icons=Tree->FindWidget(TEXT("Image_NPCStatusIcons")))
                if(auto* Layout=Cast<UCanvasPanelSlot>(Icons->Slot))
                {auto Position=Layout->GetPosition();Position.X=204.f;Layout->SetPosition(Position);}
            if(Index==3)
                if(auto* Notes=Tree->FindWidget(TEXT("Image_DecorReportNotes")))
                    if(auto* Layout=Cast<UCanvasPanelSlot>(Notes->Slot)){auto Position=Layout->GetPosition();Position.Y=805.f;Layout->SetPosition(Position);}
        }
        Tree->ForEachWidget([BP](UWidget* W){if(!BP->WidgetVariableNameToGuidMap.Contains(W->GetFName()))BP->OnVariableAdded(W->GetFName());});
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("DecorOrganize: saved parent and three pages; original textures/layout artwork retained; backup=%s"),*Backup);return 0;
}

int32 AuditExistingDispatchData()
{
    for(const TCHAR* Path:{TEXT("/Game/BluePrints/DataTable/Text/NPC/DA_TestNPC_01"),TEXT("/Game/Developers/StoryDataFoundationSample/NPC/DA_NPC_FoundationScout"),TEXT("/Game/Developers/StoryDataFoundationSample/NPC/DA_NPC_FoundationDiplomat")})
        if(auto* NPC=LoadObject<UNPCDefinition>(nullptr,Path))
            UE_LOG(LogTemp,Display,TEXT("ExistingNPC: %s name=%s profession=%s body=%d activity=%d trust=%d status=[%s] portrait=%s"),Path,*NPC->DisplayName.ToString(),*NPC->Profession.ToString(),int32(NPC->InitialBodyState),int32(NPC->InitialCurrentState),int32(NPC->InitialTrustLevel),*NPC->DispatchStatusText.ToString().Replace(TEXT("\r"),TEXT("")).Replace(TEXT("\n"),TEXT(" / ")),*NPC->Portrait.ToString());
    for(int32 I=1;I<=3;++I)
    {
        const FString Path=FString::Printf(TEXT("/Game/BluePrints/DataTable/Text/Quest/DA_TestCommission_%02d"),I);
        if(auto* Definition=LoadObject<UCommissionDefinition>(nullptr,*Path))
        {
            const auto Display=Definition->GetResolvedPresentation();
            UE_LOG(LogTemp,Display,TEXT("ExistingCommission: %s title=%s days=%d description=[%s] requirements=[%s] image=%s"),*Path,*Display.Title.ToString(),Definition->ExecutionDays,*Display.Description.ToString(),*Definition->SpecialRequirements.ToString(),*Display.DetailImage.ToString());
            for(const auto& Branch:Definition->Branches)UE_LOG(LogTemp,Display,TEXT("ExistingOutcome: %s summary=[%s] consumed=%d granted=%d dialogue=%s"),*Branch.OutcomeID.ToString(),*Branch.Outcome.ResultSummary.ToString(),Branch.Outcome.ConsumedItems.Num(),Branch.Outcome.GrantedItems.Num(),*Branch.Outcome.ReturnDialogueReference.ToString());
        }
    }
    return 0;
}

static void PreviewExistingDispatchData(const TArray<FString>& Args)
{
    auto* Definition=LoadObject<UCommissionDefinition>(nullptr,Args.Num()>0 ? *Args[0] : TEXT("/Game/BluePrints/DataTable/Text/Quest/DA_TestCommission_01"));
    auto* NPC=LoadObject<UNPCDefinition>(nullptr,Args.Num()>1 ? *Args[1] : TEXT("/Game/BluePrints/DataTable/Text/NPC/DA_TestNPC_01"));
    auto* Class=LoadClass<UCommissionDispatchUIBase>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if(!Definition || !NPC || !Class || !FSlateApplication::IsInitialized())return;
    auto* Desk=NewObject<UCommissionDispatchUIBase>(GetTransientPackage(),Class);Desk->Initialize();auto Slate=Desk->TakeWidget();
    Desk->InitializeFromDefinitions(Definition,NPC);auto Data=Desk->Presentation;
    // Isolated preview calendar only. Matches ConfirmDraft's DueDay = DispatchDay + ExecutionDays.
    Data.CurrentDay=1;Data.ReturnedDay=1+Definition->ExecutionDays;Desk->ApplyPresentation(Data);
    // Authored display text is retained as compatibility input. No invented wounds or mental state.
    Desk->SetPageMode(ECommissionDispatchPageMode::Preparation);RenderDecoratedDesk(Desk,TEXT("Existing_01_Preparation"));
    Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);auto* Progress=Desk->GetPage(ECommissionDispatchPageMode::InProgress);
    RenderDecoratedDesk(Desk,TEXT("Existing_02_InProgress"));
    for(const auto& Branch:Definition->Branches)if(Branch.OutcomeID==Definition->DefaultOutcomeID){Data.ReportText=Branch.Outcome.ResultSummary;break;}
    Desk->ApplyPresentation(Data);Desk->SetPageMode(ECommissionDispatchPageMode::Completed);
    RenderDecoratedDesk(Desk,TEXT("Existing_03_Completed"));
    UE_LOG(LogTemp,Display,TEXT("ExistingPreview: sourced from %s / %s; no simulated outcome/unknown item dispositions"),*Definition->GetPathName(),*NPC->GetPathName());
}
static FAutoConsoleCommand ExistingPreviewCommand(TEXT("Dispatch.PreviewExistingData"),TEXT("Preview existing Commission/NPC assets read-only; optional commission path and NPC path."),FConsoleCommandWithArgsDelegate::CreateStatic(&PreviewExistingDispatchData));

int32 TuneDispatchDescriptionLayout()
{
    const FString Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("DescriptionLayout_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    const TCHAR* Paths[]={TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch"),
        TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_InProgress")};
    for(int32 I=0;I<2;++I)
    {
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,Paths[I]);auto* Tree=BP?BP->WidgetTree.Get():nullptr;if(!Tree)return 1;
        const FString File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
        if(IFileManager::Get().Copy(*(Backup/(BP->GetName()+TEXT(".uasset"))),*File,false)!=COPY_OK)return 1;
        BP->Modify();Tree->Modify();
        if(I==0)
        {
            auto* Image=Cast<UImage>(Tree->FindWidget(TEXT("Image_Commission")));
            auto* Text=Cast<UTextBlock>(Tree->FindWidget(TEXT("Text_CommissionDescription")));
            auto* ImageSlot=Image?Cast<UCanvasPanelSlot>(Image->Slot):nullptr;
            auto* TextSlot=Text?Cast<UCanvasPanelSlot>(Text->Slot):nullptr;if(!ImageSlot || !TextSlot)return 1;
            if(TextSlot->GetSize().Y<150.f)
            {
                const auto OldSize=ImageSlot->GetSize();const auto OldPosition=ImageSlot->GetPosition();
                const auto TextPosition=TextSlot->GetPosition();const float Gain=80.f;
                ImageSlot->SetSize(OldSize*.8f);ImageSlot->SetPosition(OldPosition+FVector2D(OldSize.X*.1f,0.f));
                TextSlot->SetPosition(TextPosition-FVector2D(0,Gain));TextSlot->SetSize(TextSlot->GetSize()+FVector2D(0,Gain));
            }
            // This divider lives on the separate foreground canvas and has transparent vertical margins.
            if(auto* Divider=Tree->FindWidget(TEXT("Image_DecorCommissionImageDivider")))
                if(auto* Layout=Cast<UCanvasPanelSlot>(Divider->Slot))
                    if(Layout->GetPosition().Y>TextSlot->GetPosition().Y-50.f)
                    {auto P=Layout->GetPosition();P.Y-=80.f;Layout->SetPosition(P);UE_LOG(LogTemp,Display,TEXT("DescriptionLayout: image divider moved to %s"),*P.ToString());}
            Text->SetAutoWrapText(true);Text->SetClipping(EWidgetClipping::ClipToBounds);
            UE_LOG(LogTemp,Display,TEXT("DescriptionLayout: image=%s/%s text=%s/%s"),*ImageSlot->GetPosition().ToString(),*ImageSlot->GetSize().ToString(),*TextSlot->GetPosition().ToString(),*TextSlot->GetSize().ToString());
        }
        else if(auto* Hint=Tree->FindWidget(TEXT("Text_ObservationEmptyHint")))
        {
            BP->OnVariableRemoved(Hint->GetFName());Tree->RemoveWidget(Hint);
            Hint->Rename(*MakeUniqueObjectName(GetTransientPackage(),Hint->GetClass(),Hint->GetFName()).ToString(),GetTransientPackage(),REN_DontCreateRedirectors);
        }
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error)return 1;
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
        if(!UPackage::SavePackage(BP->GetOutermost(),BP,*File,Args))return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("DescriptionLayout: saved two widgets; backup=%s"),*Backup);return 0;
}

static void PreviewDispatchLongDescription()
{
    auto* Class=LoadClass<UCommissionDispatchUIBase>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if(!Class)return;auto* Desk=NewObject<UCommissionDispatchUIBase>(GetTransientPackage(),Class);Desk->Initialize();auto Slate=Desk->TakeWidget();
    auto* Commission=LoadObject<UCommissionDefinition>(nullptr,TEXT("/Game/BluePrints/DataTable/Text/Quest/DA_TestCommission_01"));
    auto* NPC=LoadObject<UNPCDefinition>(nullptr,TEXT("/Game/BluePrints/DataTable/Text/NPC/DA_TestNPC_01"));
    if(!Desk->InitializeFromDefinitions(Commission,NPC))return;
    auto Data=Desk->Presentation;
    Data.CommissionDescription=FText::FromString(TEXT("两名村民离家后没有返回，同行者对最后一次见面的地点说法不一。\n调查队正在核对路径与目击时间。请找出失踪者最后出现的位置，并记录沿途发现的线索。"));
    Data.SpecialRequirements=FText::FromString(TEXT("保留现场痕迹，核对目击时间。"));Data.CurrentDay=1;
    Desk->ApplyPresentation(Data);Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);
    RenderDecoratedDesk(Desk,TEXT("Description_LongText"));
    auto* Description=Cast<UTextBlock>(Desk->GetWidgetFromName(TEXT("Text_CommissionDescription")));
    UE_LOG(LogTemp,Display,TEXT("DescriptionLayout: rendered text desired=%s available=%s"),*Description->GetDesiredSize().ToString(),*Description->GetCachedGeometry().GetLocalSize().ToString());
}
static FAutoConsoleCommand DescriptionPreviewCommand(TEXT("Dispatch.PreviewLongDescription"),TEXT("Render a long-description layout fixture without editing authored content."),FConsoleCommandDelegate::CreateStatic(&PreviewDispatchLongDescription));



static void FitReferenceItemArtwork(UCommissionDispatchPageBase* Page,bool bCompleted)
{
    for(int32 I=1;I<=3;++I)
    {
        auto* Image=Cast<UImage>(Page->FindPageWidget(FName(*FString::Printf(TEXT("Image_CarriedItem_%d"),I))));
        auto* Frame=Page->FindPageWidget(FName(*FString::Printf(TEXT("Scale_CarriedItem_%d"),I)));
        auto* Texture=Image ? Cast<UTexture2D>(Image->GetBrush().GetResourceObject()) : nullptr;
        if(!Texture || !Frame)continue;
        TArray64<uint8> Bytes;if(Texture->Source.GetFormat()!=TSF_BGRA8 || !Texture->Source.GetMipData(Bytes,0))continue;
        const int32 W=Texture->Source.GetSizeX(),H=Texture->Source.GetSizeY();int32 L=W,T=H,R=-1,B=-1;
        for(int32 Y=0;Y<H;++Y)for(int32 X=0;X<W;++X)if(Bytes[(int64(Y)*W+X)*4+3]>8){L=FMath::Min(L,X);T=FMath::Min(T,Y);R=FMath::Max(R,X);B=FMath::Max(B,Y);}
        if(R<L || B<T)continue;
        L=FMath::Max(0,L-1);T=FMath::Max(0,T-1);R=FMath::Min(W-1,R+1);B=FMath::Min(H-1,B+1);
        auto Brush=Image->GetBrush();Brush.ImageSize=FVector2D(R-L+1,B-T+1);Brush.SetUVRegion(FBox2f(FVector2f(float(L)/W,float(T)/H),FVector2f(float(R+1)/W,float(B+1)/H)));Image->SetBrush(Brush);
        if(auto* Slot=Cast<UCanvasPanelSlot>(Frame->Slot)){Slot->SetSize(FVector2D(112.f,bCompleted ? 78.f : 96.f));Slot->SetPosition(FVector2D(0.f,bCompleted ? -37.f : -14.f));}
    }
}

static void PreviewDispatchReferenceAssets()
{
    if(!FSlateApplication::IsInitialized())return;
    auto* Class=LoadClass<UCommissionDispatchUIBase>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));if(!Class)return;
    auto* Desk=NewObject<UCommissionDispatchUIBase>(GetTransientPackage(),Class);Desk->Initialize();auto Slate=Desk->TakeWidget();auto* Progress=Desk->GetPage(ECommissionDispatchPageMode::InProgress);
    auto Load=[](const TCHAR* Name){return LoadObject<UTexture2D>(nullptr,*(FString(TEXT("/Game/UI/Commission/Dispatch/ReferenceAssets/"))+Name));};
    FCommissionDispatchPresentation Data;
    Data.CommissionTitle=FText::FromString(TEXT("没有心脏的鹿"));Data.CommissionDescription=FText::FromString(TEXT("北方森林出现了没有心脏的鹿，\n请调查它的死因，并记录现场。"));Data.SpecialRequirements=FText::FromString(TEXT("尽量保持尸体完整。"));
    Data.NPCName=FText::FromString(TEXT("艾德温 · 猎人"));Data.NPCHealth=FText::FromString(TEXT("良好"));Data.NPCBody=FText::FromString(TEXT("正常"));Data.NPCState=FText::FromString(TEXT("执行中"));Data.NPCTrust=FText::FromString(TEXT("普通"));
    if(auto* Portrait=Cast<UImage>(Progress->FindPageWidget(TEXT("Image_NPCPortrait"))))Data.NPCPortrait=Cast<UTexture2D>(Portrait->GetBrush().GetResourceObject());
    if(auto* Picture=Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_Commission"))))Data.CommissionImage=Cast<UTexture2D>(Picture->GetBrush().GetResourceObject());
    Data.CurrentDay=3;Data.ReturnedDay=5;Data.ExpectedDurationDays=3;
    const TCHAR* Sources[]={TEXT("第3日 · 猎人消息"),TEXT("第2日 · 村民传闻"),TEXT("第1日 · 王国告示")};
    const TCHAR* Bodies[]={TEXT("在林地边缘发现<mark>异常的鹿蹄印</>，\n似乎只朝着一个方向延伸。"),TEXT("有村民声称<mark>夜间听到鹿群的叫声</>，\n但附近猎户很久没见过活鹿。"),TEXT("北部林地近期发生<mark>异常事件</>，\n巡逻队已加强戒备。")};
    const TCHAR* Pictures[]={TEXT("T_Observation_ForestTracks"),TEXT("T_Observation_ForestSign"),TEXT("T_Observation_VillageNotice")};
    for(int32 I=0;I<3;++I){auto& Row=Data.RelatedObservations.AddDefaulted_GetRef();Row.SourceLine=FText::FromString(Sources[I]);Row.BodyText=FText::FromString(Bodies[I]);Row.Illustration=Load(Pictures[I]);if(!Row.Illustration)return;}
    const TCHAR* Items[]={TEXT("伤药"),TEXT("旧地图"),TEXT("麻绳")};const TCHAR* Icons[]={TEXT("T_Carried_Medicine"),TEXT("T_Carried_OldMap"),TEXT("T_Carried_Rope")};
    for(int32 I=0;I<3;++I){auto& Item=Data.CarriedItems.AddDefaulted_GetRef();Item.Preparation.ContentID=FName(*FString::Printf(TEXT("ReferenceArt.Item%d"),I));Item.DisplayName=FText::FromString(Items[I]);Item.Icon=Load(Icons[I]);if(!Item.Icon)return;}
    Desk->ApplyPresentation(Data);Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);FitReferenceItemArtwork(Progress,false);
    if(auto* Entries=Cast<UVerticalBox>(Progress->FindPageWidget(TEXT("Box_RelatedObservationEntries"))))
        for(auto* Child:Entries->GetAllChildren())if(auto* Row=Cast<UUserWidget>(Child))
            if(auto* Body=Cast<UObservationRichTextBlock>(Row->GetWidgetFromName(TEXT("Text_Body"))))
            {auto Text=Body->GetText();Body->MarkColor=FLinearColor(.95f,.82f,.12f,.5f);Body->SetText(FText::GetEmpty());Body->SetText(Text);}
    RenderDecoratedDesk(Desk,TEXT("Reference_01_InProgress"));
    Data.NPCHealth=FText::FromString(TEXT("轻伤"));Data.NPCBody=FText::FromString(TEXT("左臂擦裂"));Data.NPCState=FText::FromString(TEXT("不安"));Data.NPCTrust=FText::FromString(TEXT("戒备"));
    Data.CarriedItemResults={ECommissionCarriedItemResult::Used,ECommissionCarriedItemResult::Lost,ECommissionCarriedItemResult::Returned};
    Data.ReportText=FText::FromString(TEXT("我在北方林地找到了那头鹿。<red>胸腔没有明显血迹</>，心脏确实不在。附近<red>树干上有陌生符号</>。\n\n我<red>只带回一枚断裂的鹿角</>。更深处还有拖拽痕迹，具体原因仍不清楚。"));
    auto* Completed=Desk->GetPage(ECommissionDispatchPageMode::Completed);
    if(auto* Report=Cast<UObservationRichTextBlock>(Completed->FindPageWidget(TEXT("Text_ExecutionReport"))))
    {auto Style=Report->GetCurrentDefaultTextStyle();Style.Font.Size=14;Report->SetDefaultTextStyle(Style);Report->RedUnderlineColor=FLinearColor(.12f,.006f,.003f);}
    Desk->ApplyPresentation(Data);Desk->SetPageMode(ECommissionDispatchPageMode::Completed);FitReferenceItemArtwork(Completed,true);RenderDecoratedDesk(Desk,TEXT("Reference_02_Completed"));
    UE_LOG(LogTemp,Display,TEXT("ReferencePreview: six supplied textures, red-underlined short report; isolated visual sample, no DA writes"));
}
static FAutoConsoleCommand ReferenceAssetsPreviewCommand(TEXT("Dispatch.PreviewReferenceAssets"),TEXT("Render supplied art in an isolated reference-layout sample; existing-data preview remains separate."),FConsoleCommandDelegate::CreateStatic(&PreviewDispatchReferenceAssets));
