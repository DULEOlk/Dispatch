#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Engine/Texture2D.h"
#include "Factories/TextureFactory.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetCompilingManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

int32 AuditNotebookOrnamentLayout()
{
    auto* BP=LoadObject<UWidgetBlueprint>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"));if(!BP || !BP->WidgetTree)return 1;
    BP->WidgetTree->ForEachWidget([](UWidget* W)
    {
        auto* S=Cast<UCanvasPanelSlot>(W->Slot);if(!S)return;
        auto* Text=Cast<UTextBlock>(W);
        if(Cast<UCanvasPanel>(W) || W->GetName().Contains(TEXT("Rosette")) || (Text && (Text->GetText().ToString()==TEXT("委托记录") || Text->GetText().ToString()==TEXT("委托详情"))) || (Cast<UImage>(W) && S->GetSize().X>600 && S->GetSize().Y>500))
            UE_LOG(LogTemp,Display,TEXT("OrnamentLayout: %s parent=%s text=%s pos=%s size=%s anchor=%s/%s align=%s"),*W->GetName(),*GetNameSafe(W->GetParent()),Text?*Text->GetText().ToString():TEXT(""),*S->GetPosition().ToString(),*S->GetSize().ToString(),*S->GetAnchors().Minimum.ToString(),*S->GetAnchors().Maximum.ToString(),*S->GetAlignment().ToString());
    });return 0;
}

int32 AddNotebookOrnaments()
{
    if(!FSlateApplication::IsInitialized())
    {
        UE_LOG(LogTemp,Error,TEXT("NotebookOrnaments: font measurement requires an editor Slate session; use Dispatch.ApplyNotebookOrnaments."));
        return 1;
    }
    auto Save=[](UObject* Object)
    {FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;const auto File=FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(),TEXT(".uasset"));return UPackage::SavePackage(Object->GetOutermost(),Object,*File,Args);};
    UTexture2D* Textures[2]={};const TCHAR* Names[]={TEXT("T_NotebookPageRosette"),TEXT("T_ReportSymmetricScrollwork")};
    for(int32 I=0;I<2;++I)
    {
        const FString Path=FString(TEXT("/Game/UI/Notebook/Decorations/"))+Names[I];
        auto* Texture=FPackageName::DoesPackageExist(Path)?LoadObject<UTexture2D>(nullptr,*Path):nullptr;
        if(!Texture)
        {
            TArray<uint8> Bytes;const auto File=FPaths::ProjectContentDir()/TEXT("UI/Notebook/Decorations/SourcePNG")/(FString(Names[I])+TEXT(".png"));
            if(!FFileHelper::LoadFileToArray(Bytes,*File))return 1;const uint8* Begin=Bytes.GetData();auto* Factory=NewObject<UTextureFactory>();
            Texture=Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(),CreatePackage(*Path),FName(Names[I]),RF_Public|RF_Standalone,nullptr,TEXT("png"),Begin,Begin+Bytes.Num(),GWarn));
            if(!Texture)return 1;FAssetRegistryModule::AssetCreated(Texture);
        }
        Texture->LODGroup=TEXTUREGROUP_UI;Texture->CompressionSettings=TC_EditorIcon;Texture->SRGB=true;Texture->NeverStream=true;
        Texture->PowerOfTwoMode=ETexturePowerOfTwoSetting::None;Texture->MipGenSettings=TMGS_NoMipmaps;Texture->Filter=TF_Bilinear;Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;
        Texture->PostEditChange();FAssetCompilingManager::Get().FinishAllCompilation();if(!Save(Texture))return 1;Textures[I]=Texture;
    }
    const auto Backup=FPaths::ProjectSavedDir()/TEXT("CodexBackups")/(TEXT("NotebookOrnaments_")+FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*Backup,true);
    const TCHAR* Paths[]={TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook"),TEXT("/Game/BluePrints/Widget/Menu/Quest/DispatchPages/WBP_DispatchPage_Completed")};
    for(int32 I=0;I<2;++I)
    {
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,Paths[I]);auto* Tree=BP?BP->WidgetTree.Get():nullptr;if(!Tree)return 1;
        const auto File=FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),TEXT(".uasset"));
        if(IFileManager::Get().Copy(*(Backup/(BP->GetName()+TEXT(".uasset"))),*File,false)!=COPY_OK)return 1;
        BP->Modify();Tree->Modify();
        auto Add=[&](UCanvasPanel* Parent,const TCHAR* Name,UTexture2D* Texture,FVector2D Position,FVector2D Size,int32 Z,float Opacity,FAnchors Anchors,FVector2D Alignment)
        {
            auto* Image=Cast<UImage>(Tree->FindWidget(Name));
            if(!Image){Image=Tree->ConstructWidget<UImage>(UImage::StaticClass(),Name);Parent->AddChildToCanvas(Image);BP->OnVariableAdded(Image->GetFName());}
            Image->SetBrushFromTexture(Texture,false);Image->SetColorAndOpacity(FLinearColor::White);Image->SetRenderOpacity(Opacity);Image->SetVisibility(ESlateVisibility::HitTestInvisible);
            auto* Layout=CastChecked<UCanvasPanelSlot>(Image->Slot);Layout->SetAnchors(Anchors);Layout->SetAlignment(Alignment);Layout->SetPosition(Position);Layout->SetSize(Size);Layout->SetZOrder(Z);
            return Image;
        };
        if(I==0)
        {
            for(const TCHAR* Side:{TEXT("LeftPage"),TEXT("RightPage")})
            {
                auto* Page=Cast<UCanvasPanel>(Tree->FindWidget(Side));if(!Page)return 1;
                const bool bLeft=FString(Side)==TEXT("LeftPage");
                const FVector2D Size(390,390.f*Textures[0]->Source.GetSizeY()/Textures[0]->Source.GetSizeX());
                auto* Heading=Tree->FindWidget(bLeft?TEXT("Text_Title_CurrentQuest"):TEXT("TextBlock_131"));
                auto* HeadingSlot=Heading?Cast<UCanvasPanelSlot>(Heading->Slot):nullptr;
                auto* PageSlot=Cast<UCanvasPanelSlot>(Page->Slot);if(!HeadingSlot || !PageSlot || Heading->GetParent()!=Page)return 1;
                const auto* HeadingText=Cast<UTextBlock>(Heading);if(!HeadingText)return 1;
                const float InkWidth=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(HeadingText->GetText(),HeadingText->GetFont()).X;
                const float BoxWidth=HeadingSlot->GetSize().X;
                const auto* JustificationProperty=FindFProperty<FByteProperty>(HeadingText->GetClass(),TEXT("Justification"));if(!JustificationProperty)return 1;
                const uint8 Justification=JustificationProperty->GetPropertyValue_InContainer(HeadingText);
                const float InkCenter=Justification==ETextJustify::Left?InkWidth*.5f
                    :Justification==ETextJustify::Right?BoxWidth-InkWidth*.5f:BoxWidth*.5f;
                const float CenterX=HeadingSlot->GetAnchors().Minimum.X*PageSlot->GetSize().X+HeadingSlot->GetPosition().X
                    -HeadingSlot->GetAlignment().X*BoxWidth+InkCenter;
                // Optical correction to the visible paper frame rather than the larger page canvas.
                const FVector2D Offset(CenterX-PageSlot->GetSize().X*.5f,-24.f);
                auto* Image=Add(Page,bLeft?TEXT("Image_DecorPageRosetteLeft"):TEXT("Image_DecorPageRosetteRight"),Textures[0],Offset,Size,-1,1.f,FAnchors(.5f,.5f),FVector2D(.5f,.5f));
                Image->SetRenderScale(FVector2D(bLeft?-1.f:1.f,1));Image->SetRenderTransformPivot(FVector2D(.5f,.5f));
                UE_LOG(LogTemp,Display,TEXT("NotebookOrnaments: %s rosette heading-aligned offset=%s size=%s"),Side,*Offset.ToString(),*Size.ToString());
            }
        }
        else
        {
            auto* Paper=Tree->FindWidget(TEXT("Image_ReportPaper"));auto* PaperSlot=Paper?Cast<UCanvasPanelSlot>(Paper->Slot):nullptr;auto* Parent=Paper?Cast<UCanvasPanel>(Paper->GetParent()):nullptr;
            if(!Parent || !PaperSlot)return 1;
            const float Width=PaperSlot->GetSize().X*.55f;const FVector2D Size(Width,Width*Textures[1]->Source.GetSizeY()/Textures[1]->Source.GetSizeX());
            const FVector2D Center=PaperSlot->GetPosition()+PaperSlot->GetSize()*.5f;
            Add(Parent,TEXT("Image_DecorReportScrollwork"),Textures[1],Center-Size*.5f,Size,PaperSlot->GetZOrder()+1,1.f,PaperSlot->GetAnchors(),FVector2D::ZeroVector);
            if(auto* Report=Tree->FindWidget(TEXT("Text_ExecutionReport")))if(auto* Layout=Cast<UCanvasPanelSlot>(Report->Slot))Layout->SetZOrder(FMath::Max(Layout->GetZOrder(),PaperSlot->GetZOrder()+2));
            UE_LOG(LogTemp,Display,TEXT("NotebookOrnaments: report pos=%s size=%s"),*Center.ToString(),*Size.ToString());
        }
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);if(BP->Status==BS_Error || !Save(BP))return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("NotebookOrnaments: saved; backup=%s"),*Backup);return 0;
}

static FAutoConsoleCommand ApplyNotebookOrnamentsCommand(TEXT("Dispatch.ApplyNotebookOrnaments"),
    TEXT("Apply supplied notebook ornaments with live font metrics; saves the two authored widgets."),
    FConsoleCommandDelegate::CreateLambda([](){if(AddNotebookOrnaments()!=0)UE_LOG(LogTemp,Error,TEXT("NotebookOrnaments: apply failed"));}));
