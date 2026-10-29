#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"
#include "Commission/CommissionDefinition.h"
#include "Items/NoticeBoard.h"
#include "Components/CanvasPanelSlot.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookMetaFieldsTest,"Dispatch.Widget.Notebook.MetaFields",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookMetaFieldsTest::RunTest(const FString&)
{
    auto* Requester=FindFProperty<FTextProperty>(FQuestInfo::StaticStruct(),TEXT("QuestRequester"));
    auto* Reward=FindFProperty<FTextProperty>(FQuestInfo::StaticStruct(),TEXT("QuestReward"));
    if(!TestNotNull(TEXT("Independent requester input"),Requester) || !TestNotNull(TEXT("Independent reward input"),Reward))return false;
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();
    auto* Class=LoadClass<UPlayerNotebookWidget>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
    auto* Notebook=Class?CreateWidget<UPlayerNotebookWidget>(World,Class):nullptr;if(!TestNotNull(TEXT("Notebook"),Notebook))return false;
    auto Slate=Notebook->TakeWidget();
    const TCHAR* Names[]={TEXT("Text_QuestRequester"),TEXT("Text_QuestLocation"),TEXT("Text_QuestReward")};
    UTextBlock* Values[3]={};
    for(int32 I=0;I<3;++I){Values[I]=Cast<UTextBlock>(Notebook->GetWidgetFromName(Names[I]));if(!TestNotNull(Names[I],Values[I]))return false;}
    auto* Row=NewObject<UQuestListItemWidget>(Notebook);FQuestInfo Data;Data.QuestID=TEXT("Meta.A");Data.QuestLocation=FText::FromString(TEXT("北部林地 · 旧哨所"));
    Data.QuestMeta=FText::FromString(TEXT("开发预览示例 · 非正式剧情 · 不接入存档"));
    Requester->SetPropertyValue_InContainer(&Data,FText::FromString(TEXT("林地巡守队")));Reward->SetPropertyValue_InContainer(&Data,FText::FromString(TEXT("120金币")));
    Row->ConfigureQuestItem(Data);Notebook->RegisterQuestItem(Row);Notebook->SelectQuestItem(Row);
    TestEqual(TEXT("Requester has its own value"),Values[0]->GetText().ToString(),FString(TEXT("林地巡守队")));
    TestEqual(TEXT("Location keeps existing data"),Values[1]->GetText().ToString(),Data.QuestLocation.ToString());
    TestEqual(TEXT("Reward has its own value"),Values[2]->GetText().ToString(),FString(TEXT("120金币")));
    for(int32 I=0;I<3;++I)
    {
        auto* Slot=Cast<UCanvasPanelSlot>(Values[I]->Slot);
        if(TestNotNull(TEXT("Independent canvas slot"),Slot))
        {
            TestEqual(TEXT("Data column has room"),Slot->GetSize().X,350.0);
            TestEqual(TEXT("Separate rows stay aligned"),Slot->GetPosition().Y,676.0+24.0*I);
        }
    }
    Notebook->ClearQuestSelection();for(auto* Value:Values)TestTrue(TEXT("Clear removes each old value"),Value->GetText().IsEmpty());
    Data.QuestID=TEXT("Meta.B");Requester->SetPropertyValue_InContainer(&Data,FText::GetEmpty());Reward->SetPropertyValue_InContainer(&Data,FText::GetEmpty());Data.QuestLocation=FText::GetEmpty();
    Row->ConfigureQuestItem(Data);Notebook->SelectQuestItem(Row);
    for(auto* Value:Values)TestEqual(TEXT("Missing fields do not consume unstructured notes"),Value->GetText().ToString(),FString(TEXT("—")));
    TestNull(TEXT("Authored page no longer has a combined metadata value"),Notebook->GetWidgetFromName(TEXT("Text_Meta")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookMetaMappingTest,"Dispatch.Widget.Notebook.MetaMapping",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookMetaMappingTest::RunTest(const FString&)
{
    auto* Definition=NewObject<UCommissionDefinition>();
    Definition->CommissionID=TEXT("Meta.Mapping");
    Definition->Presentation.Requester=FText::FromString(TEXT("林地巡守队"));
    Definition->Presentation.Location=FText::FromString(TEXT("北部林地"));
    Definition->Presentation.Reward=FText::FromString(TEXT("120金币"));
    const auto Notice=ANoticeBoard::MakeNoticeQuestFromDefinition(Definition,EQuestState::Available);
    const auto Quest=ANoticeBoard::MakeQuestInfoFromNoticeQuest(Notice);
    TestEqual(TEXT("Notice forwards requester"),Quest.QuestRequester.ToString(),Definition->Presentation.Requester.ToString());
    TestEqual(TEXT("Notice forwards location"),Quest.QuestLocation.ToString(),Definition->Presentation.Location.ToString());
    TestEqual(TEXT("Notice forwards promised reward"),Quest.QuestReward.ToString(),Definition->Presentation.Reward.ToString());
    Definition->Presentation=FCommissionPresentation();
    Definition->Display.QuestRequester=Quest.QuestRequester;Definition->Display.QuestReward=Quest.QuestReward;
    const auto Legacy=Definition->GetResolvedPresentation();
    TestEqual(TEXT("Legacy structured requester retained"),Legacy.Requester.ToString(),Quest.QuestRequester.ToString());
    TestEqual(TEXT("Legacy structured reward retained"),Legacy.Reward.ToString(),Quest.QuestReward.ToString());
    return true;
}
#endif
