#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/Image.h"
#include "InputCoreTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookDispatchEntryTest,
    "Dispatch.Widget.Notebook.DispatchEntry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNotebookDispatchEntryTest::RunTest(const FString& Parameters)
{
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();
    auto* Class=LoadClass<UPlayerNotebookWidget>(nullptr,TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
    auto* Notebook=Class?CreateWidget<UPlayerNotebookWidget>(World,Class):nullptr;
    if(!TestNotNull(TEXT("Authored notebook loads"),Notebook))return false;
    auto Slate=Notebook->TakeWidget();
    Notebook->ClearQuestSelection();
    auto* Watermark=Cast<UImage>(Notebook->GetWidgetFromName(TEXT("Image_DecorPageRosetteRight")));
    if(!TestNotNull(TEXT("Right page watermark exists"),Watermark))return false;
    TestEqual(TEXT("Empty detail page retains original watermark alpha"),Watermark->GetRenderOpacity(),1.f);
    auto* Row=NewObject<UQuestListItemWidget>(Notebook);
    FQuestInfo Data;Data.QuestID=TEXT("Test.Tag.A");Data.NotebookStage=EQuestNotebookStage::Active;
    Data.QuestTitle=FText::FromString(TEXT("Actual row A"));Data.QuestDescription=FText::FromString(TEXT("Known description"));
    Row->ConfigureQuestItem(Data);Notebook->RegisterQuestItem(Row);
    FCommissionDispatchPresentation Known;Known.NPCName=FText::FromString(TEXT("Known NPC A"));Known.CurrentDay=3;
    Known.RelatedObservations.AddDefaulted_GetRef().BodyText=FText::FromString(TEXT("Known observation"));
    Notebook->SetQuestDispatchPresentation(Data.QuestID,Known);
    Row->OnQuestItemClicked.Broadcast(Row);
    TestEqual(TEXT("Details dim the watermark to a quarter"),Watermark->GetRenderOpacity(),.25f);
    TestNull(TEXT("Card click only selects"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    Row->OnQuestStatusTagClicked.Broadcast(Row);
    auto* Desk=Cast<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    if(!TestNotNull(TEXT("Status tag opens authored dossier"),Desk))return false;
    for(const TCHAR* Name:{TEXT("Image_FolioShadowContact"),TEXT("Image_FolioShadowSoft"),TEXT("Image_FolioShadowLeftContact")})
        if(auto* Shadow=Desk->GetWidgetFromName(Name))
            TestEqual(TEXT("Hidden delivery sheet leaves no shadow"),Shadow->GetVisibility(),ESlateVisibility::Collapsed);
    auto* Illustration=Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_Commission")));
    TestTrue(TEXT("Missing row image leaves paper visible, not a white rectangle"),Illustration && !Illustration->IsVisible());
    TestEqual(TEXT("Active tag selects in-progress page"),Desk->GetPageMode(),ECommissionDispatchPageMode::InProgress);
    TestEqual(TEXT("Page uses clicked row title"),Desk->Presentation.CommissionTitle.ToString(),Data.QuestTitle.ToString());
    TestEqual(TEXT("Known NPC snapshot is routed by quest identity"),Desk->Presentation.NPCName.ToString(),Known.NPCName.ToString());
    TestEqual(TEXT("Known observations reach page"),Desk->Presentation.RelatedObservations.Num(),1);
    TestEqual(TEXT("Calendar comes from caller, not dispatch date"),Desk->Presentation.CurrentDay,3);
    Row->OnQuestStatusTagClicked.Broadcast(Row);
    TestEqual(TEXT("Repeated tag keeps one page"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")),static_cast<UWidget*>(Desk));
    Desk->RequestReturn();
    TestNull(TEXT("Return releases child page"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    TestEqual(TEXT("Return preserves selected row"),Notebook->GetSelectedQuestItem(),Row);
    Data.QuestID=TEXT("Test.Tag.B");Data.NotebookStage=EQuestNotebookStage::Completed;Data.QuestTitle=FText::FromString(TEXT("Actual row B"));Data.CompletedDay=5;
    Row->ConfigureQuestItem(Data);Row->OnQuestStatusTagClicked.Broadcast(Row);
    Desk=Cast<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    if(!TestNotNull(TEXT("Completed tag reopens page"),Desk))return false;
    TestEqual(TEXT("Completed mode"),Desk->GetPageMode(),ECommissionDispatchPageMode::Completed);
    TestEqual(TEXT("No stale title"),Desk->Presentation.CommissionTitle.ToString(),Data.QuestTitle.ToString());
    TestTrue(TEXT("No invented report"),Desk->Presentation.ReportText.IsEmpty());
    TestTrue(TEXT("No observations leak between quests"),Desk->Presentation.RelatedObservations.IsEmpty());
    TestEqual(TEXT("Completion day comes from record"),Desk->Presentation.ReturnedDay,5);
    const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
    TestTrue(TEXT("Escape is handled by notebook overlay"),Slate->OnPreviewKeyDown(FGeometry(),Escape).IsEventHandled());
    TestNull(TEXT("Escape releases child"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    Data.NotebookStage=EQuestNotebookStage::Pending;Row->ConfigureQuestItem(Data);Row->OnQuestStatusTagClicked.Broadcast(Row);
    TestNull(TEXT("Locked pending tag cannot open page"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    Data.NotebookStage=EQuestNotebookStage::Active;Row->ConfigureQuestItem(Data);Row->OnQuestStatusTagClicked.Broadcast(Row);
    Notebook->BuildQuestList({});
    TestNull(TEXT("List replacement closes stale page"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
    TestEqual(TEXT("Clearing details restores watermark alpha"),Watermark->GetRenderOpacity(),1.f);
    return true;
}
#endif
