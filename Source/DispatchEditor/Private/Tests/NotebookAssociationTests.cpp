#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/PlayerNotebookWidget.h"
#include "StoryWorkspace/StoryNotebookPreviewData.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "UObject/UnrealType.h"
#include "Widget/NotebookCommissionData.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Engine/Texture2D.h"
#include "Tests/AutomationEditorCommon.h"
#include "Commission/CommissionSubsystem.h"
#include "Characters/NPCCharacter.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Components/ScrollBox.h"
#include "Components/Button.h"
#include "Widget/QuestListItemWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAssociationEntryTest,"Dispatch.Widget.Notebook.Association.Entry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAssociationEntryTest::RunTest(const FString&)
{
    TestNotNull(TEXT("Notebook accepts associated source records"),UPlayerNotebookWidget::StaticClass()->FindFunctionByName(TEXT("BuildAssociatedQuestRecords")));
    TestNotNull(TEXT("Preview stores a pre-associated executor reference"),FindFProperty<FSoftObjectProperty>(FStoryNotebookQuestPreviewEntry::StaticStruct(),TEXT("Executor")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAssociationReadTest,"Dispatch.Widget.Notebook.Association.ReadSources",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAssociationReadTest::RunTest(const FString&)
{
    UNPCDefinition* NPCs[3]={};for(int32 I=0;I<3;++I)
    {auto* NPC=NPCs[I]=NewObject<UNPCDefinition>();NPC->NPCID=FName(*FString::Printf(TEXT("NPC.%d"),I));NPC->DisplayName=FText::FromName(NPC->NPCID);NPC->Portrait=NewObject<UTexture2D>();}
    FStoryNotebookPreviewRequest Request;
    for(int32 I=0;I<6;++I)
    {
        auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=FName(*FString::Printf(TEXT("Commission.%d"),I));
        DA->Presentation.Title=FText::FromName(DA->CommissionID);DA->Presentation.Description=FText::FromString(TEXT("源资产正文"));
        DA->Presentation.Requester=FText::FromString(TEXT("委托方"));DA->SpecialRequirements=FText::FromString(TEXT("源资产要求"));
        FStoryNotebookQuestPreviewEntry Entry;Entry.Commission=DA;Entry.Executor=NPCs[I%3];Entry.Stage=EQuestNotebookStage::Active;Entry.DispatchDay=1;Entry.CurrentDay=2;Request.Quests.Add(Entry);
    }
    TArray<FNotebookCommissionRecord> Records;TArray<FText> Errors;
    TestTrue(TEXT("Six commissions share three authored NPC profiles"),Request.BuildAssociatedRecords(Records,Errors));TestEqual(TEXT("Six associated records"),Records.Num(),6);
    FQuestInfo Quest;FCommissionDispatchPresentation Page;
    for(int32 I=0;I<Records.Num();++I)
    {
        TestTrue(TEXT("Read record"),UNotebookCommissionData::ReadRecord(Records[I],Quest,Page));
        TestEqual(TEXT("Correct executor name"),Page.NPCName.ToString(),NPCs[I%3]->DisplayName.ToString());
        TestEqual(TEXT("Correct shared portrait"),Page.NPCPortrait.Get(),NPCs[I%3]->Portrait.Get());
        TestEqual(TEXT("Reads special requirements"),Page.SpecialRequirements.ToString(),FString(TEXT("源资产要求")));
    }
    NPCs[0]->DisplayName=FText::FromString(TEXT("修改后的姓名"));
    Records[0].Commission.Get()->Presentation.Description=FText::FromString(TEXT("修改后的正文"));
    UNotebookCommissionData::ReadRecord(Records[0],Quest,Page);
    TestEqual(TEXT("Rereads edited profile"),Page.NPCName.ToString(),FString(TEXT("修改后的姓名")));
    TestEqual(TEXT("Rereads edited commission"),Page.CommissionDescription.ToString(),FString(TEXT("修改后的正文")));
    Records[0].Executor.Reset();UNotebookCommissionData::ReadRecord(Records[0],Quest,Page);
    TestTrue(TEXT("Missing profile clears previous name and portrait"),Page.NPCName.IsEmpty() && !Page.NPCPortrait);
    Records[0].Executor=TSoftObjectPtr<UNPCDefinition>(FSoftObjectPath(TEXT("/Game/Missing.NotAnNPC")));
    TestFalse(TEXT("Broken reference rejected"),UNotebookCommissionData::ReadRecord(Records[0],Quest,Page));
    TestTrue(TEXT("Failed read clears previous data"),Quest.QuestID.IsNone() && Page.CommissionTitle.IsEmpty());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAssessmentPreviewTest,"Dispatch.Widget.Notebook.Association.AssessmentPreviewIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAssessmentPreviewTest::RunTest(const FString&)
{
    auto* NPC=NewObject<UNPCDefinition>();NPC->NPCID=TEXT("Preview.NPC");
    NPC->InitialBodyState=ENPCBodyState::Healthy;
    auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=TEXT("Preview.C");
    DA->Presentation.Title=FText::FromString(TEXT("适配预览"));
    FNotebookCommissionRecord Record;Record.Commission=DA;Record.Executor=NPC;
    FQuestInfo Quest;FCommissionDispatchPresentation Page;
    TestTrue(TEXT("Unrated content reads"),UNotebookCommissionData::ReadRecord(Record,Quest,Page));
    TestTrue(TEXT("Health alone cannot determine commission suitability"),Page.NPCBody.IsEmpty());
    // Reflection lets the baseline compile before the missing preview fields exist.
    auto* Enabled=FindFProperty<FBoolProperty>(FStoryNotebookQuestPreviewEntry::StaticStruct(),TEXT("bPreviewAssessmentEnabled"));
    auto* Choice=FindFProperty<FEnumProperty>(FStoryNotebookQuestPreviewEntry::StaticStruct(),TEXT("PreviewAssessment"));
    if(!TestNotNull(TEXT("Preview can explicitly enable an assessment"),Enabled) || !TestNotNull(TEXT("Preview offers the three assessment choices"),Choice))return false;
    const TCHAR* Expected[]={TEXT("足以胜任"),TEXT("恐怕吃力"),TEXT("难以胜任")};
    FStoryNotebookPreviewRequest Request;
    for(int32 I=0;I<3;++I)
    {
        auto* Commission=DuplicateObject<UCommissionDefinition>(DA,GetTransientPackage());
        Commission->CommissionID=FName(*FString::Printf(TEXT("Preview.C%d"),I));
        FStoryNotebookQuestPreviewEntry Entry;Entry.Commission=Commission;Entry.Executor=NPC;Entry.Stage=EQuestNotebookStage::Active;
        Enabled->SetPropertyValue_InContainer(&Entry,true);
        Choice->GetUnderlyingProperty()->SetIntPropertyValue(Choice->ContainerPtrToValuePtr<void>(&Entry),static_cast<int64>(I));
        Request.Quests.Add(Entry);
    }
    TArray<FNotebookCommissionRecord> Records;TArray<FText> Errors;
    if(!TestTrue(TEXT("Three isolated choices build"),Request.BuildAssociatedRecords(Records,Errors)) || !TestEqual(TEXT("Three previews"),Records.Num(),3))return false;
    for(int32 I=0;I<Records.Num();++I)
    {
        TestTrue(TEXT("Preview reads"),UNotebookCommissionData::ReadRecord(Records[I],Quest,Page));
        TestEqual(TEXT("Same healthy NPC can show each authored preview choice"),Page.NPCBody.ToString(),FString(Expected[I]));
        TestEqual(TEXT("Assessment does not change health"),Page.NPCHealth.ToString(),FString(TEXT("健康")));
    }
    FCommissionInstance Instance;Instance.InstanceID=FGuid::NewGuid();Instance.Definition=DA;
    Instance.CommissionID=DA->CommissionID;Instance.NPCID=NPC->NPCID;Instance.State=ECommissionInstanceState::Active;
    TestTrue(TEXT("Live instance reads"),UNotebookCommissionData::ReadInstance(Instance,NPC,nullptr,1,Quest,Page));
    TestTrue(TEXT("Live instance cannot inherit preview assessment"),Page.NPCBody.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookPreviewSuppliesTest,"Dispatch.Widget.Notebook.Association.PreviewSuppliesAndReport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookPreviewSuppliesTest::RunTest(const FString&)
{
    auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=TEXT("Preview.Supplies");DA->Presentation.Title=FText::FromString(TEXT("模拟物品"));
    auto* NPC=NewObject<UNPCDefinition>();NPC->NPCID=TEXT("Preview.Executor");
    auto* Items=FindFProperty<FArrayProperty>(FStoryNotebookQuestPreviewEntry::StaticStruct(),TEXT("CarriedItems"));
    auto* Report=FindFProperty<FTextProperty>(FStoryNotebookQuestPreviewEntry::StaticStruct(),TEXT("PreviewReportText"));
    auto* Results=FindFProperty<FArrayProperty>(FStoryNotebookQuestPreviewEntry::StaticStruct(),TEXT("CarriedItemResults"));
    if(!TestNotNull(TEXT("Completed preview can supply independent item-result stamps"),Results))return false;
    if(!TestNotNull(TEXT("Preview can author carried names without images or descriptions"),Items) || !TestNotNull(TEXT("Completed preview can supply report without changing a DA"),Report))return false;
    FStoryNotebookPreviewRequest Request;auto& Entry=Request.Quests.AddDefaulted_GetRef();Entry.Commission=DA;Entry.Executor=NPC;Entry.Stage=EQuestNotebookStage::Active;
    FScriptArrayHelper Array(Items,Items->ContainerPtrToValuePtr<void>(&Entry));Array.AddValue();
    reinterpret_cast<FCommissionPreparationViewData*>(Array.GetRawPtr(0))->DisplayName=FText::FromString(TEXT("旧路线抄图"));
    Report->SetPropertyValue_InContainer(&Entry,FText::FromString(TEXT("仅模拟已听取报告")));
    FScriptArrayHelper Stamps(Results,Results->ContainerPtrToValuePtr<void>(&Entry));Stamps.AddValue();
    auto* StampEnum=CastFieldChecked<FEnumProperty>(Results->Inner);
    StampEnum->GetUnderlyingProperty()->SetIntPropertyValue(Stamps.GetRawPtr(0),static_cast<int64>(ECommissionCarriedItemResult::Lost));
    TArray<FNotebookCommissionRecord> Records;TArray<FText> Errors;FQuestInfo Quest;FCommissionDispatchPresentation Page;
    if(!TestTrue(TEXT("Preview records build"),Request.BuildAssociatedRecords(Records,Errors)))return false;
    TestTrue(TEXT("Active record reads"),UNotebookCommissionData::ReadRecord(Records[0],Quest,Page));
    if(TestEqual(TEXT("Preview forwards occupied item"),Page.CarriedItems.Num(),1))
    {
        TestEqual(TEXT("Item name survives reading"),Page.CarriedItems[0].DisplayName.ToString(),FString(TEXT("旧路线抄图")));
        TestTrue(TEXT("No item description or image invented"),Page.CarriedItems[0].Description.IsEmpty() && !Page.CarriedItems[0].Icon);
    }
    TestTrue(TEXT("Active preview cannot reveal completed sample report"),Page.ReportText.IsEmpty());
    TestTrue(TEXT("Active preview cannot reveal returned item stamps"),Page.CarriedItemResults.IsEmpty());
    Records[0].Stage=EQuestNotebookStage::Completed;UNotebookCommissionData::ReadRecord(Records[0],Quest,Page);
    TestEqual(TEXT("Completed preview displays its supplied report"),Page.ReportText.ToString(),FString(TEXT("仅模拟已听取报告")));
    if(TestEqual(TEXT("Completed preview forwards one authored stamp"),Page.CarriedItemResults.Num(),1))
        TestTrue(TEXT("Lost remains an available isolated preview choice"),Page.CarriedItemResults[0]==ECommissionCarriedItemResult::Lost);
    FCommissionInstance Instance;Instance.InstanceID=FGuid::NewGuid();Instance.Definition=DA;Instance.CommissionID=DA->CommissionID;Instance.NPCID=NPC->NPCID;Instance.State=ECommissionInstanceState::Active;
    UNotebookCommissionData::ReadInstance(Instance,NPC,nullptr,1,Quest,Page);
    TestTrue(TEXT("Live instance does not inherit preview supplies, stamps or report"),Page.CarriedItems.IsEmpty() && Page.CarriedItemResults.IsEmpty() && Page.ReportText.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAssociationInstanceTest,"Dispatch.Widget.Notebook.Association.Instance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAssociationInstanceTest::RunTest(const FString&)
{
    auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=TEXT("C.Live");DA->Presentation.Title=FText::FromString(TEXT("正式实例"));
    auto* NPC=NewObject<UNPCDefinition>();NPC->NPCID=TEXT("NPC.Live");NPC->DisplayName=FText::FromString(TEXT("执行人"));
    FCommissionInstance Instance;Instance.InstanceID=FGuid::NewGuid();Instance.Definition=DA;Instance.CommissionID=DA->CommissionID;
    Instance.NPCID=NPC->NPCID;Instance.DispatchDay=2;Instance.ExecutionDays=3;Instance.DueDay=5;
    Instance.State=ECommissionInstanceState::ReadyToResolve;Instance.LockedOutcome.ResultSummary=FText::FromString(TEXT("隐藏结果"));
    FNPCInfo Runtime=NPC->MakeInitialInfo();Runtime.BodyState=ENPCBodyState::Injured;Runtime.TrustLevel=ENPCTrustLevel::Trusted;
    FQuestInfo Quest;FCommissionDispatchPresentation Page;
    TestTrue(TEXT("Live instance reads"),UNotebookCommissionData::ReadInstance(Instance,NPC,&Runtime,5,Quest,Page));
    TestTrue(TEXT("Ready is Active yellow"),Quest.NotebookStage==EQuestNotebookStage::Active && Quest.bAwaitingReport);
    TestTrue(TEXT("Ready never reveals locked report"),Page.ReportText.IsEmpty());
    TestEqual(TEXT("Actual health takes priority over initial health"),Page.NPCHealth.ToString(),StaticEnum<ENPCBodyState>()->GetDisplayNameTextByValue(static_cast<int64>(Runtime.BodyState)).ToString());
    TestEqual(TEXT("Current day"),Page.CurrentDay,5);TestEqual(TEXT("Dispatch day"),Quest.DispatchDay,2);
    Instance.State=ECommissionInstanceState::Reporting;UNotebookCommissionData::ReadInstance(Instance,NPC,&Runtime,5,Quest,Page);
    TestTrue(TEXT("Reporting is still unknown to notebook"),Page.ReportText.IsEmpty() && Quest.bAwaitingReport);
    Instance.State=ECommissionInstanceState::Resolved;Instance.bOutcomeEffectsApplied=true;
    UNotebookCommissionData::ReadInstance(Instance,NPC,&Runtime,5,Quest,Page);
    TestTrue(TEXT("Committed report can be reviewed"),Quest.NotebookStage==EQuestNotebookStage::Completed && !Quest.bAwaitingReport && !Page.ReportText.IsEmpty());
    Runtime.NPCID=TEXT("Wrong.NPC");TestFalse(TEXT("Never borrow a different NPC state"),UNotebookCommissionData::ReadInstance(Instance,NPC,&Runtime,5,Quest,Page));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAssociationWidgetTest,"Dispatch.Widget.Notebook.Association.Widget",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAssociationWidgetTest::RunTest(const FString&)
{
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();auto* Class=LoadClass<UPlayerNotebookWidget>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
    auto* Notebook=CreateWidget<UPlayerNotebookWidget>(World,Class);if(!TestNotNull(TEXT("Notebook"),Notebook))return false;
    Notebook->bUseRuntimeCommissionRecords=false;auto Slate=Notebook->TakeWidget();
    auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=TEXT("Associated.UI");DA->Presentation.Title=FText::FromString(TEXT("关联测试"));
    auto* NPC=NewObject<UNPCDefinition>();NPC->NPCID=TEXT("Associated.NPC");NPC->DisplayName=FText::FromString(TEXT("同一个NPC"));
    FNotebookCommissionRecord Record;Record.Commission=DA;Record.Executor=NPC;Record.Stage=EQuestNotebookStage::Active;
    TestTrue(TEXT("Associated input accepted"),Notebook->BuildAssociatedQuestRecords({Record}));
    FCommissionDispatchPresentation Page;TestTrue(TEXT("Notebook uses association without extra hand-fed page text"),Notebook->ReadQuestDispatchPresentation(DA->CommissionID,Page));
    TestEqual(TEXT("Mapped name"),Page.NPCName.ToString(),NPC->DisplayName.ToString());
    NPC->DisplayName=FText::FromString(TEXT("已更新"));Notebook->ReadQuestDispatchPresentation(DA->CommissionID,Page);
    TestEqual(TEXT("Next open refreshes source"),Page.NPCName.ToString(),NPC->DisplayName.ToString());
    TestFalse(TEXT("Duplicate keys rejected atomically"),Notebook->BuildAssociatedQuestRecords({Record,Record}));
    TestTrue(TEXT("Prior valid data retained"),Notebook->ReadQuestDispatchPresentation(DA->CommissionID,Page));
    Notebook->BuildAssociatedQuestRecords({});TestFalse(TEXT("Removed record cannot leave another executor behind"),Notebook->ReadQuestDispatchPresentation(DA->CommissionID,Page));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookAssociationLiveTest,"Dispatch.Widget.Notebook.Association.LiveRefresh",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookAssociationLiveTest::RunTest(const FString&)
{
    auto* GI=NewObject<UGameInstance>(GEngine);GI->InitializeStandalone();auto* World=GI->GetWorld();
    auto* Source=GI->GetSubsystem<UCommissionSubsystem>();if(!TestNotNull(TEXT("Live subsystem"),Source)||!World)return false;
    auto* Property=FindFProperty<FMapProperty>(UCommissionSubsystem::StaticClass(),TEXT("CommissionInstances"));
    auto* Stored=Property->ContainerPtrToValuePtr<TMap<FGuid,FCommissionInstance>>(Source);
    auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=TEXT("Live.Associated");DA->Presentation.Title=FText::FromString(TEXT("关联实例"));
    auto* Profile=NewObject<UNPCDefinition>();Profile->NPCID=TEXT("Live.Executor");Profile->DisplayName=FText::FromString(TEXT("实例执行人"));
    auto* Actor=World->SpawnActor<ANPCCharacter>();Actor->NPCInfoComponent->InitializeFromDefinition(Profile);
    FCommissionInstance Instance;Instance.InstanceID=FGuid::NewGuid();Instance.Definition=DA;Instance.CommissionID=DA->CommissionID;
    Instance.NPCID=Profile->NPCID;Instance.State=ECommissionInstanceState::Active;Instance.StateChangeSerial=1;Stored->Add(Instance.InstanceID,Instance);
    auto* Controller=World->SpawnActor<APlayerController>();World->AddController(Controller);
    auto* Player=NewObject<ULocalPlayer>(GEngine);Player->PlayerController=Controller;Controller->Player=Player;
    auto* Class=LoadClass<UPlayerNotebookWidget>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
    auto* Notebook=CreateWidget<UPlayerNotebookWidget>(Controller,Class);
    {
        auto Slate=Notebook->TakeWidget();Notebook->RefreshCommissionRecords();
        auto* Scroll=Cast<UScrollBox>(Notebook->GetWidgetFromName(TEXT("ScrollBox_QuestList")));
        CastChecked<UButton>(Notebook->GetWidgetFromName(TEXT("Button_CommissionActive")))->OnClicked.Broadcast();
        TestEqual(TEXT("Live instance appears automatically"),Scroll->GetChildrenCount(),1);
        auto* Row=Cast<UQuestListItemWidget>(Scroll->GetChildAt(0));
        if(TestNotNull(TEXT("Actual generated row"),Row))
        {
            TestTrue(TEXT("Live row opens in-progress page"),Notebook->OpenQuestDispatchPage(Row));
            auto* Page=Cast<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
            Instance.State=ECommissionInstanceState::ReadyToResolve;Instance.StateChangeSerial=2;
            Instance.LockedOutcome.ResultSummary=FText::FromString(TEXT("尚未听取的报告"));Stored->Add(Instance.InstanceID,Instance);Source->OnStateCommittedNative.Broadcast(Instance);
            Row=Cast<UQuestListItemWidget>(Scroll->GetChildAt(0));TestTrue(TEXT("Committed ready state automatically turns yellow"),Row && Row->GetQuestData().bAwaitingReport);
            TestTrue(TEXT("Open page keeps hidden report empty"),Page && Page->Presentation.ReportText.IsEmpty());
            Actor->NPCInfoComponent->SetBodyState(ENPCBodyState::Injured);
            TestEqual(TEXT("NPC event refreshes the open page"),Page->Presentation.NPCHealth.ToString(),StaticEnum<ENPCBodyState>()->GetDisplayNameTextByValue(2).ToString());
            Instance.State=ECommissionInstanceState::Resolved;Instance.bOutcomeEffectsApplied=true;Instance.StateChangeSerial=3;
            Stored->Add(Instance.InstanceID,Instance);Source->OnStateCommittedNative.Broadcast(Instance);
            TestEqual(TEXT("Open page follows resolution without a second page"),Page->GetPageMode(),ECommissionDispatchPageMode::Completed);
            TestEqual(TEXT("Resolved report enters review"),Page->Presentation.ReportText.ToString(),Instance.LockedOutcome.ResultSummary.ToString());
            Actor->NPCInfoComponent->SetTrustLevel(ENPCTrustLevel::Trusted);
            TestEqual(TEXT("Open page still refreshes after its row leaves the Active filter"),Page->Presentation.NPCTrust.ToString(),StaticEnum<ENPCTrustLevel>()->GetDisplayNameTextByValue(3).ToString());
            Notebook->CloseQuestDispatchPage();
        }
        // A newer instance of the same commission must not replace an explicit instance/executor association.
        Actor->Destroy();
        FCommissionInstance Other=Instance;Other.InstanceID=FGuid::NewGuid();Other.NPCID=TEXT("Other.Executor");
        Other.State=ECommissionInstanceState::Active;Other.bOutcomeEffectsApplied=false;Other.StateChangeSerial=100;
        Stored->Add(Other.InstanceID,Other);
        FNotebookCommissionRecord Explicit;Explicit.Commission=DA;Explicit.Executor=Profile;Explicit.InstanceID=Instance.InstanceID;
        TestTrue(TEXT("Explicit instance accepts a reusable profile even without its actor"),Notebook->BuildAssociatedQuestRecords({Explicit}));
        FCommissionDispatchPresentation ExplicitPage;Notebook->ReadQuestDispatchPresentation(DA->CommissionID,ExplicitPage);
        TestEqual(TEXT("Automatic enumeration preserves the explicitly associated NPC asset"),ExplicitPage.NPCName.ToString(),Profile->DisplayName.ToString());
        TestEqual(TEXT("Explicit instance keeps its own resolved report"),ExplicitPage.ReportText.ToString(),Instance.LockedOutcome.ResultSummary.ToString());
        CastChecked<UButton>(Notebook->GetWidgetFromName(TEXT("Button_CommissionCompleted")))->OnClicked.Broadcast();
        auto* ExplicitRow=Cast<UQuestListItemWidget>(Scroll->GetChildAt(0));
        if(TestNotNull(TEXT("Explicit completed instance remains in completed filter"),ExplicitRow))
        {
            Notebook->OpenQuestDispatchPage(ExplicitRow);
            auto* ExplicitDesk=Cast<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
            Other.StateChangeSerial=101;Stored->Add(Other.InstanceID,Other);Source->OnStateCommittedNative.Broadcast(Other);
            TestTrue(TEXT("Another dispatch cannot replace the open associated instance"),ExplicitDesk && ExplicitDesk->Presentation.NPCName.EqualTo(Profile->DisplayName)
                && ExplicitDesk->GetPageMode()==ECommissionDispatchPageMode::Completed);
            Notebook->CloseQuestDispatchPage();
        }
        Notebook->bUseRuntimeCommissionRecords=false;Notebook->RefreshCommissionRecords();
        TestFalse(TEXT("Isolated preview disconnects runtime events"),Source->OnStateCommittedNative.IsBoundToObject(Notebook));
    }
    Notebook->ReleaseSlateResources(true);Actor->Destroy();Controller->Destroy();GI->Shutdown();GEngine->DestroyWorldContext(World);World->DestroyWorld(false);
    return true;
}
#endif
