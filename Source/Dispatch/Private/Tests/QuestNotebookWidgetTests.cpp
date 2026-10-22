#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Quest/QuestTypes.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/PlayerNotebookWidget.h"

#include "Components/Image.h"
#include "Components/RichTextBlock.h"
#include "Components/ScrollBox.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestNotebookDataContractTest,
	"Dispatch.Widget.QuestNotebook.DataContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestNotebookDataContractTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* QuestInfo = FQuestInfo::StaticStruct();
	TestNotNull(TEXT("QuestSummary exists"), FindFProperty<FTextProperty>(QuestInfo, TEXT("QuestSummary")));
	TestNotNull(TEXT("QuestLocation exists"), FindFProperty<FTextProperty>(QuestInfo, TEXT("QuestLocation")));
	TestNotNull(TEXT("QuestState exists"), FindFProperty<FEnumProperty>(QuestInfo, TEXT("QuestState")));
	TestNotNull(TEXT("QuestListIcon exists"), FindFProperty<FSoftObjectProperty>(QuestInfo, TEXT("QuestListIcon")));
	TestNotNull(TEXT("QuestDetailImage exists"), FindFProperty<FSoftObjectProperty>(QuestInfo, TEXT("QuestDetailImage")));
	TestNotNull(TEXT("QuestMapImage exists"), FindFProperty<FSoftObjectProperty>(QuestInfo, TEXT("QuestMapImage")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestListItemWidgetBehaviorTest,
	"Dispatch.Widget.QuestNotebook.ListItemBehavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestListItemWidgetBehaviorTest::RunTest(const FString& Parameters)
{
	UQuestListItemWidget* Row = NewObject<UQuestListItemWidget>();
	TestNotNull(TEXT("Quest row can be created"), Row);
	if (!Row)
	{
		return false;
	}

	FQuestInfo Quest;
	Quest.QuestID = TEXT("Quest.Deer");
	Quest.QuestTitle = FText::FromString(TEXT("Heartless Deer"));
	Quest.QuestSummary = FText::FromString(TEXT("Trace the missing deer."));
	Quest.QuestDescription = FText::FromString(TEXT("Read <clue id=\"Clue.Deer\">the clue</>."));
	Quest.QuestLocation = FText::FromString(TEXT("East Forest"));
	Quest.QuestState = EQuestRuntimeState::Accepted;
	UTextBlock* SummaryText = NewObject<UTextBlock>(Row);
	FObjectPropertyBase* SummaryProperty =
		FindFProperty<FObjectPropertyBase>(Row->GetClass(), TEXT("Text_Summary"));
	if (SummaryProperty)
	{
		SummaryProperty->SetObjectPropertyValue_InContainer(Row, SummaryText);
	}
	UImage* SelectedImage = NewObject<UImage>(Row);
	FObjectPropertyBase* SelectedImageProperty =
		FindFProperty<FObjectPropertyBase>(Row->GetClass(), TEXT("Image_Selected"));
	if (SelectedImageProperty)
	{
		SelectedImageProperty->SetObjectPropertyValue_InContainer(Row, SelectedImage);
	}
	Row->ConfigureQuestItem(Quest);

	TestEqual(TEXT("Row stores quest ID"), Row->GetQuestData().QuestID, FName(TEXT("Quest.Deer")));
	TestEqual(TEXT("Compact row uses plain quest summary"), SummaryText->GetText().ToString(), FString(TEXT("Trace the missing deer.")));
	TestFalse(TEXT("Compact row does not expose clue markup"), SummaryText->GetText().ToString().Contains(TEXT("<clue")));
	TestFalse(TEXT("Row begins unselected"), Row->IsQuestSelected());
	TestEqual(TEXT("Unselected indicator preserves row layout"), SelectedImage->GetVisibility(), ESlateVisibility::Hidden);

	Row->SetQuestSelected(true);
	TestTrue(TEXT("Row can be selected"), Row->IsQuestSelected());
	TestEqual(TEXT("Selected indicator becomes visible"), SelectedImage->GetVisibility(), ESlateVisibility::HitTestInvisible);

	Row->SetQuestSelected(false);
	TestFalse(TEXT("Row can be deselected"), Row->IsQuestSelected());

	TestEqual(
		TEXT("None displays empty status"),
		UQuestListItemWidget::GetQuestStateDisplayText(EQuestRuntimeState::None).ToString(),
		FString());
	TestEqual(
		TEXT("Available displays collectible status"),
		UQuestListItemWidget::GetQuestStateDisplayText(EQuestRuntimeState::Available).ToString(),
		FString(TEXT("可接取")));
	TestEqual(
		TEXT("Accepted displays in-progress status"),
		UQuestListItemWidget::GetQuestStateDisplayText(EQuestRuntimeState::Accepted).ToString(),
		FString(TEXT("进行中")));
	TestEqual(
		TEXT("Sealed displays completed status"),
		UQuestListItemWidget::GetQuestStateDisplayText(EQuestRuntimeState::Sealed).ToString(),
		FString(TEXT("已完成")));

	return true;
}

namespace QuestNotebookWidgetTests
{
void SetWidgetBinding(UPlayerNotebookWidget* Notebook, const FName PropertyName, UObject* Widget)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Notebook->GetClass(), PropertyName);
	if (Property)
	{
		Property->SetObjectPropertyValue_InContainer(Notebook, Widget);
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookWidgetSelectionTest,
	"Dispatch.Widget.QuestNotebook.SelectionBehavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookWidgetSelectionTest::RunTest(const FString& Parameters)
{
	UPlayerNotebookWidget* Notebook = NewObject<UPlayerNotebookWidget>();
	UQuestListItemWidget* First = NewObject<UQuestListItemWidget>(Notebook);
	UQuestListItemWidget* Second = NewObject<UQuestListItemWidget>(Notebook);
	UQuestListItemWidget* Foreign = NewObject<UQuestListItemWidget>();
	TestNotNull(TEXT("Notebook can be created"), Notebook);
	TestNotNull(TEXT("First row can be created"), First);
	TestNotNull(TEXT("Second row can be created"), Second);
	if (!Notebook || !First || !Second || !Foreign)
	{
		return false;
	}

	UVerticalBox* DetailPanel = NewObject<UVerticalBox>(Notebook);
	UTextBlock* DetailTitle = NewObject<UTextBlock>(Notebook);
	URichTextBlock* DetailDescription = NewObject<URichTextBlock>(Notebook);
	UTextBlock* DetailMeta = NewObject<UTextBlock>(Notebook);
	UImage* DetailImage = NewObject<UImage>(Notebook);
	UImage* MapImage = NewObject<UImage>(Notebook);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("Panel_QuestDetailContent"), DetailPanel);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("Text_Title"), DetailTitle);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("Text_Description"), DetailDescription);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("Text_Meta"), DetailMeta);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("QuestDetailImage"), DetailImage);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("QuestMapImage"), MapImage);

	FQuestInfo FirstQuest;
	FirstQuest.QuestID = TEXT("Quest.Deer");
	FirstQuest.QuestTitle = FText::FromString(TEXT("Heartless Deer"));
	FirstQuest.QuestDescription = FText::FromString(TEXT("Find the deer."));
	FirstQuest.QuestMeta = FText::FromString(TEXT("Hunter / East Forest / 200"));
	UTexture2D* FirstMapTexture = NewObject<UTexture2D>(Notebook);
	FirstQuest.QuestMapImage = TSoftObjectPtr<UTexture2D>(FirstMapTexture);
	First->ConfigureQuestItem(FirstQuest);

	FQuestInfo SecondQuest;
	SecondQuest.QuestID = TEXT("Quest.Bell");
	SecondQuest.QuestTitle = FText::FromString(TEXT("Silent Bell"));
	SecondQuest.QuestDescription = FText::FromString(TEXT("Deliver the silent bell."));
	SecondQuest.QuestMeta = FText::FromString(TEXT("Priest / North Chapel / 100"));
	Second->ConfigureQuestItem(SecondQuest);

	Notebook->ClearQuestSelection();
	TestFalse(TEXT("Notebook begins without selection"), Notebook->HasQuestSelection());
	TestEqual(TEXT("Detail content begins collapsed"), DetailPanel->GetVisibility(), ESlateVisibility::Collapsed);
	TestTrue(TEXT("First row registers"), Notebook->RegisterQuestItem(First));
	TestFalse(TEXT("Duplicate row registration is rejected"), Notebook->RegisterQuestItem(First));
	TestTrue(TEXT("Second row registers"), Notebook->RegisterQuestItem(Second));

	TestTrue(TEXT("First registered row can be selected"), Notebook->SelectQuestItem(First));
	TestTrue(TEXT("First row selected"), First->IsQuestSelected());
	TestEqual(TEXT("Selected title populates"), DetailTitle->GetText().ToString(), FString(TEXT("Heartless Deer")));
	TestEqual(TEXT("Selected description populates"), DetailDescription->GetText().ToString(), FString(TEXT("Find the deer.")));
	TestEqual(TEXT("Selected meta populates"), DetailMeta->GetText().ToString(), FString(TEXT("Hunter / East Forest / 200")));
	TestEqual(TEXT("Detail content becomes visible"), DetailPanel->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
	TestEqual(TEXT("Empty detail image collapses"), DetailImage->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual(TEXT("Configured map image becomes visible"), MapImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual(TEXT("Configured map image uses quest texture"), MapImage->GetBrush().GetResourceObject(), static_cast<UObject*>(FirstMapTexture));

	TestTrue(TEXT("Second registered row can be selected"), Notebook->SelectQuestItem(Second));
	TestFalse(TEXT("Selecting second row deselects first"), First->IsQuestSelected());
	TestTrue(TEXT("Second row selected"), Second->IsQuestSelected());
	TestEqual(TEXT("Second title replaces first"), DetailTitle->GetText().ToString(), FString(TEXT("Silent Bell")));
	TestEqual(TEXT("Empty second map image collapses"), MapImage->GetVisibility(), ESlateVisibility::Collapsed);

	DetailTitle->SetText(FText::FromString(TEXT("Sentinel")));
	TestTrue(TEXT("Repeated selection is accepted"), Notebook->SelectQuestItem(Second));
	TestEqual(TEXT("Repeated selection does not rebuild details"), DetailTitle->GetText().ToString(), FString(TEXT("Sentinel")));
	TestFalse(TEXT("Unregistered row is rejected"), Notebook->SelectQuestItem(Foreign));
	TestEqual(TEXT("Rejected row keeps current selection"), Notebook->GetSelectedQuestItem(), Second);

	Notebook->ClearQuestSelection();
	TestFalse(TEXT("Clear removes selection"), Notebook->HasQuestSelection());
	TestFalse(TEXT("Clear deselects current row"), Second->IsQuestSelected());
	TestEqual(TEXT("Clear collapses detail content"), DetailPanel->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual(TEXT("Clear collapses map image"), MapImage->GetVisibility(), ESlateVisibility::Collapsed);

	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookWidgetBuildListTest,
	"Dispatch.Widget.QuestNotebook.BuildListBehavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookWidgetBuildListTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(
		TestWorld,
		UPlayerNotebookWidget::StaticClass());
	TestNotNull(TEXT("Notebook widget can be initialized in the test world"), Notebook);
	if (!Notebook)
	{
		return false;
	}

	UScrollBox* QuestList = NewObject<UScrollBox>(Notebook);
	UVerticalBox* DetailPanel = NewObject<UVerticalBox>(Notebook);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("ScrollBox_QuestList"), QuestList);
	QuestNotebookWidgetTests::SetWidgetBinding(Notebook, TEXT("Panel_QuestDetailContent"), DetailPanel);
	Notebook->QuestListItemClass = UQuestListItemWidget::StaticClass();

	FQuestInfo FirstQuest;
	FirstQuest.QuestID = TEXT("Quest.Deer");
	FirstQuest.QuestState = EQuestRuntimeState::Accepted;
	FQuestInfo SecondQuest;
	SecondQuest.QuestID = TEXT("Quest.Bell");
	SecondQuest.QuestState = EQuestRuntimeState::Accepted;
	Notebook->BuildQuestList({FirstQuest, SecondQuest});

	TestEqual(TEXT("Build creates one row per accepted quest in pending category"), QuestList->GetChildrenCount(), 2);
	TestFalse(TEXT("Build does not select a quest"), Notebook->HasQuestSelection());
	TestEqual(TEXT("Build leaves details collapsed"), DetailPanel->GetVisibility(), ESlateVisibility::Collapsed);

	UQuestListItemWidget* FirstRow = Cast<UQuestListItemWidget>(QuestList->GetChildAt(0));
	TestNotNull(TEXT("First child is a quest row"), FirstRow);
	TestTrue(TEXT("Built row can be selected"), Notebook->SelectQuestItem(FirstRow));
	TestTrue(TEXT("Selection is active before rebuild"), Notebook->HasQuestSelection());

	Notebook->BuildQuestList({});
	TestEqual(TEXT("Empty rebuild clears list children"), QuestList->GetChildrenCount(), 0);
	TestFalse(TEXT("Empty rebuild clears selection"), Notebook->HasQuestSelection());
	TestFalse(TEXT("Empty rebuild deselects previous row"), FirstRow && FirstRow->IsQuestSelected());
	TestEqual(TEXT("Empty rebuild collapses details"), DetailPanel->GetVisibility(), ESlateVisibility::Collapsed);

	return true;
}
#endif
