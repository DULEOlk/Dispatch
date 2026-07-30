#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/Image.h"
#include "Components/RichTextBlock.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Items/NoticeBoard.h"
#include "Items/QuestNoticeActor.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/NoticeBoardQuestWidget.h"

namespace QuestNoticeUITests
{
void SetWidgetBinding(UObject* WidgetOwner, const FName PropertyName, UObject* Widget)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(WidgetOwner->GetClass(), PropertyName);
	if (Property)
	{
		Property->SetObjectPropertyValue_InContainer(WidgetOwner, Widget);
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQuestNoticeActorDataAdapterTest,
	"Dispatch.Widget.QuestNotice.ActorDataAdapter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuestNoticeActorDataAdapterTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ANoticeBoard* Board = TestWorld->SpawnActor<ANoticeBoard>();
	AQuestNoticeActor* NoticeActor = TestWorld->SpawnActor<AQuestNoticeActor>();
	TestNotNull(TEXT("Notice board can be spawned"), Board);
	TestNotNull(TEXT("Quest notice actor can be spawned"), NoticeActor);
	if (!Board || !NoticeActor)
	{
		return false;
	}

	FNoticeQuest NoticeQuest;
	NoticeQuest.QuestID = TEXT("Quest.Deer");
	NoticeQuest.Title = FText::FromString(TEXT("Heartless Deer"));
	NoticeQuest.Description = FText::FromString(TEXT("Find the deer."));
	NoticeQuest.QuestMeta = FText::FromString(TEXT("Hunter / East Forest / 200"));
	NoticeQuest.QuestDetailImage =
		TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_DeerDetail.T_DeerDetail")));
	NoticeQuest.State = EQuestState::Available;

	NoticeActor->SetNoticeQuestData(NoticeQuest, Board);

	const FQuestInfo QuestInfo = NoticeActor->GetQuestInfo();
	TestEqual(TEXT("Adapter keeps source board"), NoticeActor->GetSourceNoticeBoard(), Board);
	TestEqual(TEXT("Adapter keeps quest ID"), QuestInfo.QuestID, FName(TEXT("Quest.Deer")));
	TestEqual(TEXT("Adapter keeps title"), QuestInfo.QuestTitle.ToString(), FString(TEXT("Heartless Deer")));
	TestEqual(TEXT("Adapter maps available state"), QuestInfo.QuestState, EQuestRuntimeState::Available);
	TestEqual(
		TEXT("Adapter keeps the single detail image"),
		QuestInfo.QuestDetailImage.ToSoftObjectPath().ToString(),
		FString(TEXT("/Game/Test/T_DeerDetail.T_DeerDetail")));

	Board->Destroy();
	TestNull(TEXT("Destroyed board is not exposed by the notice actor"), NoticeActor->GetSourceNoticeBoard());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNoticeBoardQuestWidgetPresentationTest,
	"Dispatch.Widget.QuestNotice.Presentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNoticeBoardQuestWidgetPresentationTest::RunTest(const FString& Parameters)
{
	UNoticeBoardQuestWidget* Widget = NewObject<UNoticeBoardQuestWidget>();
	TestNotNull(TEXT("Notice quest widget can be created"), Widget);
	if (!Widget)
	{
		return false;
	}

	UTextBlock* Title = NewObject<UTextBlock>(Widget);
	URichTextBlock* Description = NewObject<URichTextBlock>(Widget);
	UTextBlock* Meta = NewObject<UTextBlock>(Widget);
	UImage* DetailImage = NewObject<UImage>(Widget);
	QuestNoticeUITests::SetWidgetBinding(Widget, TEXT("Text_Title"), Title);
	QuestNoticeUITests::SetWidgetBinding(Widget, TEXT("Text_Description"), Description);
	QuestNoticeUITests::SetWidgetBinding(Widget, TEXT("Text_Meta"), Meta);
	QuestNoticeUITests::SetWidgetBinding(Widget, TEXT("QuestDetailImage"), DetailImage);

	FQuestInfo EmptyImageQuest;
	EmptyImageQuest.QuestID = TEXT("Quest.Deer");
	EmptyImageQuest.QuestTitle = FText::FromString(TEXT("Heartless Deer"));
	EmptyImageQuest.QuestDescription = FText::FromString(TEXT("Find the deer."));
	EmptyImageQuest.QuestMeta = FText::FromString(TEXT("Hunter / East Forest / 200"));
	Widget->DisplayQuestInfo(EmptyImageQuest);

	TestEqual(TEXT("Widget stores displayed quest"), Widget->GetDisplayedQuestInfo().QuestID, FName(TEXT("Quest.Deer")));
	TestEqual(TEXT("Widget displays title"), Title->GetText().ToString(), FString(TEXT("Heartless Deer")));
	TestEqual(TEXT("Widget displays description"), Description->GetText().ToString(), FString(TEXT("Find the deer.")));
	TestEqual(TEXT("Widget displays meta"), Meta->GetText().ToString(), FString(TEXT("Hunter / East Forest / 200")));
	TestEqual(TEXT("Missing detail image collapses its widget"), DetailImage->GetVisibility(), ESlateVisibility::Collapsed);

	UTexture2D* Texture = NewObject<UTexture2D>(GetTransientPackage(), TEXT("QuestNoticeDetailTexture"));
	FQuestInfo ImageQuest = EmptyImageQuest;
	ImageQuest.QuestDetailImage = TSoftObjectPtr<UTexture2D>(Texture);
	Widget->DisplayQuestInfo(ImageQuest);

	TestEqual(TEXT("Valid detail image becomes visible"), DetailImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestEqual(
		TEXT("Valid detail image becomes the brush resource"),
		DetailImage->GetBrush().GetResourceObject(),
		static_cast<UObject*>(Texture));

	Widget->DisplayQuestInfo(EmptyImageQuest);
	TestNull(TEXT("Clearing the detail image releases the old brush resource"), DetailImage->GetBrush().GetResourceObject());
	return true;
}

#endif
