#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "UObject/UnrealType.h"
#include "AssetCompilingManager.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAwaitingReportTest,"Dispatch.Widget.Notebook.AwaitingReport",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAwaitingReportTest::RunTest(const FString&)
{
    auto* Flag=FindFProperty<FBoolProperty>(FQuestInfo::StaticStruct(),TEXT("bAwaitingReport"));
    if(!TestNotNull(TEXT("Rows expose a report-ready display flag"),Flag))return false;
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();
    auto* Controller=World->SpawnActor<APlayerController>();if(!TestNotNull(TEXT("Isolated controller"),Controller))return false;
    World->AddController(Controller);auto* Player=NewObject<ULocalPlayer>(GEngine);Player->PlayerController=Controller;Controller->Player=Player;
    if(!TestTrue(TEXT("Valid player context initializes row input bindings"),FLocalPlayerContext(Player,World).IsValid()))return false;
    auto* Class=LoadClass<UPlayerNotebookWidget>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
    auto* Notebook=Class?CreateWidget<UPlayerNotebookWidget>(Controller,Class):nullptr;if(!TestNotNull(TEXT("Notebook"),Notebook))return false;
    auto Slate=Notebook->TakeWidget();
    FQuestInfo Normal;Normal.QuestID=TEXT("Awaiting.Normal");Normal.QuestTitle=FText::FromString(TEXT("护送药材商队"));Normal.NotebookStage=EQuestNotebookStage::Active;Normal.DispatchDay=2;
    Normal.QuestSummary=FText::FromString(TEXT("护送药材送达临时诊所，\n确保货物与人员安全。"));Normal.QuestLocation=FText::FromString(TEXT("贸易之路 · 南段"));
    Normal.QuestListIcon=TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_04_VanishedCaravan.T_CommissionCards_04_VanishedCaravan")));
    FQuestInfo Ready=Normal;Ready.QuestID=TEXT("Awaiting.Ready");Ready.QuestTitle=FText::FromString(TEXT("调查失踪村民"));
    Ready.QuestSummary=FText::FromString(TEXT("调查员已经返回，\n请与对应NPC交谈听取报告。"));Ready.QuestLocation=FText::FromString(TEXT("北部林地 · 村庄"));Flag->SetPropertyValue_InContainer(&Ready,true);
    Notebook->BuildQuestList({Normal,Ready});
    CastChecked<UButton>(Notebook->GetWidgetFromName(TEXT("Button_CommissionActive")))->OnClicked.Broadcast();
    auto* List=CastChecked<UScrollBox>(Notebook->GetWidgetFromName(TEXT("ScrollBox_QuestList")));
    if(!TestEqual(TEXT("Both substates stay in Active filter"),List->GetChildrenCount(),2))return false;
    UQuestListItemWidget* Row=nullptr;
    for(auto* Child:List->GetAllChildren())if(auto* Candidate=Cast<UQuestListItemWidget>(Child))if(Candidate->GetQuestData().QuestID==Ready.QuestID)Row=Candidate;
    if(!TestNotNull(TEXT("Ready row found by identity regardless of display order"),Row))return false;
    auto* Status=CastChecked<UTextBlock>(Row->GetWidgetFromName(TEXT("Text_Status")));
    auto* Stamp=CastChecked<UImage>(Row->GetWidgetFromName(TEXT("Image_StatusStamp")));
    auto* Date=CastChecked<UTextBlock>(Row->GetWidgetFromName(TEXT("Text_StampDate")));
    TestEqual(TEXT("Status says awaiting report"),Status->GetText().ToString(),FString(TEXT("待听报告")));
    TestTrue(TEXT("Ready stamp uses supplied texture"),GetNameSafe(Stamp->GetBrush().GetResourceObject()).Contains(TEXT("AwaitingReport")));
    TestEqual(TEXT("Single line stamp has no stale dispatch date"),Date->GetVisibility(),ESlateVisibility::Collapsed);
    const auto Ink=Status->GetColorAndOpacity().GetSpecifiedColor();
    TestTrue(TEXT("Ready tag uses readable warm gold ink"),Ink.R>Ink.G && Ink.G>Ink.B && Ink.R>.1f);
    TSharedPtr<SVirtualWindow> EvidenceWindow;
    ON_SCOPE_EXIT {if(EvidenceWindow)FSlateApplication::Get().UnregisterVirtualWindow(EvidenceWindow.ToSharedRef());};
    {
        const FVector2D Size(1920,1080);auto Window=SNew(SVirtualWindow).Size(Size);Window->SetContent(Slate);
        EvidenceWindow=Window;
        FSlateApplication::Get().RegisterVirtualWindow(Window);FAssetCompilingManager::Get().FinishAllCompilation();
        FWidgetRenderer Renderer(true);FHittestGrid Grid;auto* Target=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,true);
        if(!Target)return false;
        for(int32 I=0;I<4;++I)Renderer.DrawWindow(Target,Grid,Window,1.f,Size,.016f);
        FlushRenderingCommands();TArray<FColor> Pixels;Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
        const auto Folder=FPaths::ProjectSavedDir()/TEXT("Automation/NotebookList");IFileManager::Get().MakeDirectory(*Folder,true);
        TestTrue(TEXT("Mixed Active/awaiting visual evidence saved"),FFileHelper::CreateBitmap(*(Folder/TEXT("AwaitingReport_Mixed.bmp")),1920,1080,Pixels.GetData()));
        TestTrue(TEXT("Four-character vertical label fits its slot"),Status->GetDesiredSize().Y<=Status->GetCachedGeometry().GetLocalSize().Y+.5f);
        auto* Paper=CastChecked<UImage>(Row->GetWidgetFromName(TEXT("Image_2")));
        const auto Top=Paper->GetCachedGeometry().AbsoluteToLocal(Status->GetCachedGeometry().GetAbsolutePosition());
        TestTrue(TEXT("Awaiting label stays inside the tag paper"),Top.Y>=-.5f && Top.Y+Status->GetCachedGeometry().GetLocalSize().Y<=Paper->GetCachedGeometry().GetLocalSize().Y+.5f);
    }
    UE_LOG(LogTemp,Display,TEXT("AwaitingProbe: stage=%d ready=%d buttonBound=%d tagBound=%d row=%s root=%s"),int32(Row->GetQuestData().NotebookStage),Row->GetQuestData().bAwaitingReport,
        CastChecked<UButton>(Row->GetWidgetFromName(TEXT("Button_StatusTag")))->OnClicked.IsBound(),Row->OnQuestStatusTagClicked.IsBound(),*Row->GetQuestData().QuestID.ToString(),*GetNameSafe(Notebook->GetRootWidget()));
    CastChecked<UButton>(Row->GetWidgetFromName(TEXT("Button_StatusTag")))->OnClicked.Broadcast();
    auto* Desk=Cast<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    if(!TestNotNull(TEXT("Ready tag remains clickable"),Desk))return false;
    TestEqual(TEXT("Ready tag opens InProgress, not Completed"),Desk->GetPageMode(),ECommissionDispatchPageMode::InProgress);
    TestTrue(TEXT("No report is invented or disclosed"),Desk->Presentation.ReportText.IsEmpty());Desk->RequestReturn();
    Row->ConfigureQuestItem(Normal);
    TestEqual(TEXT("Row reuse restores active label"),Status->GetText().ToString(),FString(TEXT("派遣中")));
    TestTrue(TEXT("Row reuse restores date"),Date->IsVisible());
    TestFalse(TEXT("Row reuse clears ready stamp"),GetNameSafe(Stamp->GetBrush().GetResourceObject()).Contains(TEXT("AwaitingReport")));
    Ready.NotebookStage=EQuestNotebookStage::Completed;Row->ConfigureQuestItem(Ready);
    TestEqual(TEXT("Completed rows ignore the Active-only flag"),Status->GetText().ToString(),FString(TEXT("已完成")));
    CastChecked<UButton>(Notebook->GetWidgetFromName(TEXT("Button_CommissionCompleted")))->OnClicked.Broadcast();
    TestEqual(TEXT("Awaiting report is not Completed"),List->GetChildrenCount(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookReportPriorityTest,"Dispatch.Widget.Notebook.ReportPriority",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookReportPriorityTest::RunTest(const FString&)
{
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();auto* Controller=World->SpawnActor<APlayerController>();
    World->AddController(Controller);auto* Player=NewObject<ULocalPlayer>(GEngine);Player->PlayerController=Controller;Controller->Player=Player;
    auto* Class=LoadClass<UPlayerNotebookWidget>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
    auto* Notebook=Class?CreateWidget<UPlayerNotebookWidget>(Controller,Class):nullptr;if(!TestNotNull(TEXT("Notebook"),Notebook))return false;
    auto Slate=Notebook->TakeWidget();
    auto Make=[](const TCHAR* ID,EQuestNotebookStage Stage,bool Ready)
    {FQuestInfo Row;Row.QuestID=FName(ID);Row.QuestTitle=FText::FromString(ID);Row.NotebookStage=Stage;Row.bAwaitingReport=Ready;return Row;};
    Notebook->BuildQuestList({Make(TEXT("Normal.1"),EQuestNotebookStage::Active,false),Make(TEXT("Ready.1"),EQuestNotebookStage::Active,true),
        Make(TEXT("Normal.2"),EQuestNotebookStage::Active,false),Make(TEXT("Ready.2"),EQuestNotebookStage::Active,true),
        Make(TEXT("Pending.1"),EQuestNotebookStage::Pending,false),Make(TEXT("Pending.2"),EQuestNotebookStage::Pending,true),
        Make(TEXT("Done.1"),EQuestNotebookStage::Completed,false),Make(TEXT("Done.2"),EQuestNotebookStage::Completed,true)});
    auto* List=CastChecked<UScrollBox>(Notebook->GetWidgetFromName(TEXT("ScrollBox_QuestList")));
    auto Check=[&](const TCHAR* Button,std::initializer_list<const TCHAR*> Expected)
    {
        CastChecked<UButton>(Notebook->GetWidgetFromName(Button))->OnClicked.Broadcast();
        if(!TestEqual(TEXT("Filter row count"),List->GetChildrenCount(),int32(Expected.size())))return;
        int32 I=0;for(auto* ID:Expected)
        {
            TestEqual(FString::Printf(TEXT("%s row %d preserves state priority and stable order"),Button,I),CastChecked<UQuestListItemWidget>(List->GetChildAt(I))->GetQuestData().QuestID,FName(ID));
            ++I;
        }
    };
    Check(TEXT("Button_CommissionActive"),{TEXT("Ready.1"),TEXT("Ready.2"),TEXT("Normal.1"),TEXT("Normal.2")});
    Check(TEXT("Button_CommissionPending"),{TEXT("Pending.1"),TEXT("Pending.2")});
    Check(TEXT("Button_CommissionCompleted"),{TEXT("Done.1"),TEXT("Done.2")});
    Check(TEXT("Button_CommissionActive"),{TEXT("Ready.1"),TEXT("Ready.2"),TEXT("Normal.1"),TEXT("Normal.2")});
    return true;
}
#endif
