#include "Widget/ObservationRichTextBlock.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Widget/RelatedObservationRowBase.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Widgets/SNullWidget.h"
#include "Input/HittestGrid.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "Framework/Application/SlateApplication.h"
#include "AssetCompilingManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInProgressPresentationTest,
    "Dispatch.Widget.CommissionDispatch.InProgressPresentation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInProgressPresentationTest::RunTest(const FString&)
{
    auto* Class=LoadClass<UCommissionDispatchUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    if (!TestNotNull(TEXT("Authored dossier"),Class)) return false;
    auto* Desk=NewObject<UCommissionDispatchUIBase>(GetTransientPackage(),Class); Desk->Initialize();
    TSharedPtr<SWidget> Slate=Desk->TakeWidget();
    auto* Page=Desk->GetPage(ECommissionDispatchPageMode::InProgress);
    if (!TestNotNull(TEXT("Execution page"),Page)) return false;
    auto* EmptyObservation=Page->FindPageWidget(TEXT("Canvas_ObservationEmptyState"));
    if (!TestNotNull(TEXT("Empty-observation decoration exists"),EmptyObservation)) return false;
    TestTrue(TEXT("No observations initially shows decoration"),EmptyObservation->IsVisible());
    auto* Name=Cast<UTextBlock>(Page->FindPageWidget(TEXT("Text_NPCName")));
    auto* Status=Cast<UTextBlock>(Page->FindPageWidget(TEXT("Text_NPCBody")));
    auto* Portrait=Cast<UImage>(Page->FindPageWidget(TEXT("Image_NPCPortrait")));
    if (!TestNotNull(TEXT("Execution name is connected to existing binding"),Name)
        || !TestNotNull(TEXT("Execution status is connected to existing binding"),Status)
        || !TestNotNull(TEXT("Execution portrait is connected to existing binding"),Portrait)) return false;
    FCommissionDispatchPresentation Data;
    Data.NPCName=FText::FromString(TEXT("另一名调查员 · 医师"));
    Data.NPCStatus=FText::FromString(TEXT("健康：未知\n身体：受伤\n状态：工作中\n信任：友好"));
    Data.NPCPortrait=Cast<UTexture2D>(Portrait->GetBrush().GetResourceObject());
    if (!TestNotNull(TEXT("Existing portrait texture"),Data.NPCPortrait.Get())) return false;
    Data.CommissionTitle=FText::FromString(TEXT("没有心脏的鹿"));
    Data.CommissionDescription=FText::FromString(TEXT("北方森林中出现了没有心脏的鹿，\n需要调查其成因。"));
    Data.SpecialRequirements=FText::FromString(TEXT("尽量保持尸体完整。"));
    auto* CommissionImage=Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_Commission")));
    Data.CommissionImage=CommissionImage ? Cast<UTexture2D>(CommissionImage->GetBrush().GetResourceObject()) : nullptr;
    for (int32 I=0;I<3;++I)
    {
        auto& Observation=Data.RelatedObservations.AddDefaulted_GetRef();
        Observation.SourceLine=FText::FromString(FString::Printf(TEXT("第%d日 · 输入见闻"),3-I));
        Observation.BodyText=FText::FromString(TEXT("这里是由展示数据传入的描述，<mark>重点内容</>沿用当前底纹。"));
        Observation.Illustration=Data.CommissionImage;
    }
    Data.CarriedItems.SetNum(3);
    Data.CarriedItems[0].Preparation.ContentID=TEXT("Preview.Ration");
    Data.CarriedItems[0].DisplayName=FText::FromString(TEXT("干粮"));
    Data.CarriedItems[0].Icon=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Ration"));
    Data.CarriedItems[2].Preparation.ContentID=TEXT("Preview.NoIcon");
    Data.CarriedItems[2].DisplayName=FText::FromString(TEXT("无图物品"));
    Desk->ApplyPresentation(Data);
    TestEqual(TEXT("Incoming observations collapse decoration"),EmptyObservation->GetVisibility(),ESlateVisibility::Collapsed);
    Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);
    TestEqual(TEXT("Name comes from supplied data"),Name->GetText().ToString(),Data.NPCName.ToString());
    TestEqual(TEXT("Status comes from supplied data"),Status->GetText().ToString(),FString(TEXT("受伤")));
    TestEqual(TEXT("Health is a separate value"),CastChecked<UTextBlock>(Page->FindPageWidget(TEXT("Text_NPCHealth")))->GetText().ToString(),FString(TEXT("未知")));
    TestEqual(TEXT("Portrait comes from supplied data"),Portrait->GetBrush().GetResourceObject(),static_cast<UObject*>(Data.NPCPortrait));
    auto* Entries=Cast<UVerticalBox>(Page->FindPageWidget(TEXT("Box_RelatedObservationEntries")));
    if (!TestNotNull(TEXT("Data-driven observation container"),Entries)) return false;
    TestEqual(TEXT("One visual row per supplied observation"),Entries->GetChildrenCount(),3);
    auto* FirstRow=Cast<URelatedObservationRowBase>(Entries->GetChildAt(0));
    auto* LastRow=Cast<URelatedObservationRowBase>(Entries->GetChildAt(2));
    if (!FirstRow || !LastRow) return false;
    TestEqual(TEXT("Source text is supplied data"),FirstRow->SourceLine.ToString(),Data.RelatedObservations[0].SourceLine.ToString());
    TestTrue(TEXT("Only intermediate rows have dividers"),FirstRow->bShowDivider && !LastRow->bShowDivider);
    auto FindImage=[&](const TCHAR* Prefix,int32 I) {return Cast<UImage>(Page->FindPageWidget(FName(*FString::Printf(TEXT("%s_%d"),Prefix,I))));};
    for(int32 I=1;I<=3;++I)
        if (!TestNotNull(TEXT("Connected item icon"),FindImage(TEXT("Image_CarriedItem"),I))) return false;
    TestFalse(TEXT("Occupied item hides empty bag"),FindImage(TEXT("Image_CarriedEmpty"),1)->IsVisible());
    TestTrue(TEXT("Occupied icon is actually visible"),FindImage(TEXT("Image_CarriedItem"),1)->IsVisible());
    TestTrue(TEXT("Vacant middle slot keeps empty bag"),FindImage(TEXT("Image_CarriedEmpty"),2)->IsVisible());
    TestFalse(TEXT("Occupied item without icon is not called empty"),FindImage(TEXT("Image_CarriedEmpty"),3)->IsVisible());
    TestFalse(TEXT("Missing item icon is hidden"),FindImage(TEXT("Image_CarriedItem"),3)->IsVisible());
    auto* ItemName=Cast<UTextBlock>(Page->FindPageWidget(TEXT("Text_CarriedItemName_1")));
    if (!ItemName) return false;
    TestEqual(TEXT("Carried name uses caller data"),ItemName->GetText().ToString(),Data.CarriedItems[0].DisplayName.ToString());
    Desk->SetPageMode(ECommissionDispatchPageMode::InProgress);
    const FVector2D Resolution(1920,1080);
    auto Window=SNew(SVirtualWindow).Size(Resolution); Window->SetContent(Slate.ToSharedRef());
    FHittestGrid Grid; FWidgetRenderer Renderer(true);
    auto* Target=FWidgetRenderer::CreateTargetFor(Resolution,TF_Bilinear,true);
    FAssetCompilingManager::Get().FinishAllCompilation();
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    for(int32 I=0;I<3;++I) Renderer.DrawWindow(Target,Grid,Window,1.f,Resolution,.016f);
    FlushRenderingCommands(); TArray<FColor> Pixels; Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Automation/InProgressBindings");
    IFileManager::Get().MakeDirectory(*Folder,true);
    TestTrue(TEXT("Actual supplied-data page rendered"),FFileHelper::CreateBitmap(*(Folder/TEXT("BoundData.bmp")),1920,1080,Pixels.GetData()));
    FSlateApplication::Get().UnregisterVirtualWindow(Window);
    auto* Returned=Desk->GetPage(ECommissionDispatchPageMode::Completed);
    TestNull(TEXT("Baked returned stamp has no duplicate text"),Returned->FindPageWidget(TEXT("Text_ReturnedStamp")));
    Data.CarriedItems.SetNum(3);Data.CarriedItemResults.SetNum(3);
    for(int32 I=0;I<3;++I)Data.CarriedItems[I].DisplayName=FText::FromString(TEXT("现有物品"));
    Data.ReportText=FText::FromString(TEXT("第一段。\n续句。\n\n第二段。"));
    for(int32 Rotation=0;Rotation<3;++Rotation)
    {
        for(int32 I=0;I<3;++I)Data.CarriedItemResults[I]=static_cast<ECommissionCarriedItemResult>(1+(I+Rotation)%3);
        Desk->ApplyPresentation(Data);
        for(int32 I=0;I<3;++I)
        {
            auto* Switcher=Cast<UWidgetSwitcher>(Returned->FindPageWidget(FName(*FString::Printf(TEXT("Switcher_CarriedItemResult_%d"),I+1))));
            if(!TestNotNull(TEXT("Every slot owns its own three-state switcher"),Switcher))return false;
            TestEqual(TEXT("Every slot contains three possible results"),Switcher->GetChildrenCount(),3);
            TestEqual(TEXT("Result rotates independently in every slot"),Switcher->GetActiveWidgetIndex(),(I+Rotation)%3);
        }
    }
    auto* Report=CastChecked<UObservationRichTextBlock>(Returned->FindPageWidget(TEXT("Text_ExecutionReport")));
    TestEqual(TEXT("Soft line breaks stay within a paragraph; only blank lines start a new paragraph"),Report->GetText().ToString(),FString(TEXT("　　第一段。续句。\n　　第二段。")));
    Data.CarriedItemResults.Reset();Data.ReportText=FText::GetEmpty();Desk->ApplyPresentation(Data);
    for(int32 I=1;I<=3;++I)TestEqual(TEXT("Unknown result never fabricates a stamp"),Returned->FindPageWidget(FName(*FString::Printf(TEXT("Switcher_CarriedItemResult_%d"),I)))->GetVisibility(),ESlateVisibility::Collapsed);
    TestFalse(TEXT("Empty report removes previous report text"),Report->GetText().ToString().Contains(TEXT("第一段")));
    Data.NPCHealth=FText::FromString(TEXT("健康"));Data.NPCBody=FText::FromString(TEXT("正常"));
    Data.CurrentDay=3;Data.ReturnedDay=5;Data.ExpectedDurationDays=2;Desk->ApplyPresentation(Data);
    auto* Health=CastChecked<UTextBlock>(Page->FindPageWidget(TEXT("Text_NPCHealth")));
    TestTrue(TEXT("Normal health is green"),Health->GetColorAndOpacity().GetSpecifiedColor().G>Health->GetColorAndOpacity().GetSpecifiedColor().R);
    TestTrue(TEXT("Normal body is green"),Status->GetColorAndOpacity().GetSpecifiedColor().G>Status->GetColorAndOpacity().GetSpecifiedColor().R);
    TestEqual(TEXT("In-progress stamp uses supplied calendar day"),CastChecked<UTextBlock>(Page->FindPageWidget(TEXT("Text_InProgressDay")))->GetText().ToString(),FString(TEXT("第3日")));
    TestEqual(TEXT("Returned stamp keeps supplied return day"),CastChecked<UTextBlock>(Returned->FindPageWidget(TEXT("Text_ReturnedDay")))->GetText().ToString(),FString(TEXT("第5日")));
    Data.NPCHealth=FText::FromString(TEXT("重伤"));Data.NPCBody=FText::FromString(TEXT("左臂擦裂"));Desk->ApplyPresentation(Data);
    TestTrue(TEXT("Injured health becomes red"),Health->GetColorAndOpacity().GetSpecifiedColor().R>Health->GetColorAndOpacity().GetSpecifiedColor().G);
    TestTrue(TEXT("Injury description becomes red"),Status->GetColorAndOpacity().GetSpecifiedColor().R>Status->GetColorAndOpacity().GetSpecifiedColor().G);
    Data.NPCHealth=FText::GetEmpty();Data.NPCBody=FText::GetEmpty();Data.CurrentDay=0;Data.ReturnedDay=0;
    Data.NPCName=FText::FromString(TEXT("第二名执行人")); Data.NPCStatus=FText::GetEmpty(); Data.NPCPortrait=nullptr;
    Data.RelatedObservations.Reset(); Data.CarriedItems.Reset();
    Desk->ApplyPresentation(Data);
    TestEqual(TEXT("New NPC replaces previous name"),Name->GetText().ToString(),Data.NPCName.ToString());
    TestTrue(TEXT("Empty status clears previous NPC status"),Status->GetText().ToString()==TEXT("—"));
    TestFalse(TEXT("Missing portrait does not show a stale image or white block"),Portrait->IsVisible());
    TestEqual(TEXT("Replacing with empty observations removes old rows"),Entries->GetChildrenCount(),0);
    TestTrue(TEXT("Clearing observations restores decoration"),EmptyObservation->IsVisible());
    for(int32 I=1;I<=3;++I)
    {
        TestTrue(TEXT("Cleared item restores empty bag"),FindImage(TEXT("Image_CarriedEmpty"),I)->IsVisible());
        TestFalse(TEXT("Cleared item removes old icon"),FindImage(TEXT("Image_CarriedItem"),I)->IsVisible());
    }
    TestTrue(TEXT("Cleared item removes old name"),ItemName->GetText().IsEmpty());
    Window->SetContent(SNullWidget::NullWidget); Slate.Reset(); Desk->ReleaseSlateResources(true); Slate=Desk->TakeWidget();
    TestEqual(TEXT("Reconstruct keeps latest explicit NPC"),Name->GetText().ToString(),Data.NPCName.ToString());
    TestEqual(TEXT("Reconstruct does not restore sample rows"),Entries->GetChildrenCount(),0);
    TestTrue(TEXT("Reconstruct retains empty decoration"),EmptyObservation->IsVisible());
    auto* Commission=NewObject<UCommissionDefinition>(); auto* NPC=NewObject<UNPCDefinition>();
    NPC->DisplayName=FText::FromString(TEXT("来自人物定义")); NPC->Profession=FText::FromString(TEXT("向导"));
    NPC->InitialBodyState=ENPCBodyState::Injured;
    NPC->DispatchStatusText=FText::FromString(TEXT("健康：良好\n身体：正常\n状态：警惕\n信任：一般"));
    TestTrue(TEXT("Existing definition adapter remains connected"),Desk->InitializeFromDefinitions(Commission,NPC));
    TestTrue(TEXT("Definition name reaches execution page"),Name->GetText().ToString().Contains(NPC->DisplayName.ToString()));
    TestTrue(TEXT("Existing body enum supplies overall health"),CastChecked<UTextBlock>(Page->FindPageWidget(TEXT("Text_NPCHealth")))->GetText().ToString().Contains(TEXT("受伤")));
    TestEqual(TEXT("Missing assessment is not guessed from health or legacy injury notes"),Status->GetText().ToString(),FString(TEXT("—")));
    TestEqual(TEXT("Authored notes cannot override actual trust enum"),CastChecked<UTextBlock>(Page->FindPageWidget(TEXT("Text_NPCTrust")))->GetText().ToString(),FString(TEXT("陌生")));
    return true;
}
#endif


