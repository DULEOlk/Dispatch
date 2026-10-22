#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/QuestListItemWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNotebookCommissionFilterButtonsTest,
	"Dispatch.Widget.Notebook.CommissionFilter.ButtonInteraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNotebookCommissionFilterButtonsTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	UClass* NotebookClass = LoadClass<UPlayerNotebookWidget>(
		nullptr, TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	TestNotNull(TEXT("Notebook class loads"), NotebookClass);
	if (!World || !NotebookClass)
	{
		return false;
	}

	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(World, NotebookClass);
	TestNotNull(TEXT("Notebook is created"), Notebook);
	if (!Notebook)
	{
		return false;
	}
	Notebook->AddToViewport();
	Notebook->InitializeCommissionFilterInteraction();

	UButton* Pending = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
	UButton* Active = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionActive")));
	UButton* Completed = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionCompleted")));
	TestNotNull(TEXT("Pending filter button exists"), Pending);
	TestNotNull(TEXT("Active filter button exists"), Active);
	TestNotNull(TEXT("Completed filter button exists"), Completed);
	if (!Pending || !Active || !Completed)
	{
		Notebook->RemoveFromParent();
		return false;
	}
	TestTrue(TEXT("All three clicks are bound"), Pending->OnClicked.IsBound()
		&& Active->OnClicked.IsBound() && Completed->OnClicked.IsBound());

	const UImage* PendingFrame = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_27")));
	const UImage* PendingMask = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
	const UImage* PendingHover = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_CommissionPendingHover")));
	const UImage* PendingPressed = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_CommissionPendingPressed")));
	TestNotNull(TEXT("Pending parchment frame exists"), PendingFrame);
	TestNotNull(TEXT("Pending warm mask exists"), PendingMask);
	TestNotNull(TEXT("Pending hover fade layer exists"), PendingHover);
	TestNotNull(TEXT("Pending press fade layer exists"), PendingPressed);
	for (const FSlateBrush* Brush : {&Pending->GetStyle().Normal,
		&Pending->GetStyle().Hovered, &Pending->GetStyle().Pressed})
	{
		TestEqual(TEXT("Pending hit button does not snap artwork"),
			Brush->DrawAs, ESlateBrushDrawType::NoDrawType);
	}
	if (PendingHover && PendingPressed)
	{
		TestEqual(TEXT("Pending hover texture"),
			GetNameSafe(PendingHover->GetBrush().GetResourceObject()),
			FString(TEXT("T_NotebookFilter_UserParchment_Hover_20261016")));
		TestEqual(TEXT("Pending pressed texture"),
			GetNameSafe(PendingPressed->GetBrush().GetResourceObject()),
			FString(TEXT("T_NotebookFilter_UserParchment_Pressed_20261016")));
		TestEqual(TEXT("Pending has no highlight without hover"), PendingHover->GetColorAndOpacity().A, 0.f);
		TestEqual(TEXT("Pressed starts invisible"), PendingPressed->GetColorAndOpacity().A, 0.f);
	}
	if (PendingFrame && PendingMask && PendingHover && PendingPressed)
	{
		TestEqual(TEXT("Pending uses the supplied parchment texture"),
			GetNameSafe(PendingFrame->GetBrush().GetResourceObject()),
			FString(TEXT("T_NotebookFilter_UserParchment_20261016_v2")));
		TestEqual(TEXT("Subtle vertical gradient overlays the three states"),
			GetNameSafe(PendingMask->GetBrush().GetResourceObject()),
			FString(TEXT("T_NotebookFilter_SubtleVerticalGradient")));
		TestEqual(TEXT("Vertical gradient stretches across its full slot"),
			PendingMask->GetBrush().DrawAs, ESlateBrushDrawType::Image);
		const UCanvasPanelSlot* FrameSlot = Cast<UCanvasPanelSlot>(PendingFrame->Slot);
		const UCanvasPanelSlot* MaskSlot = Cast<UCanvasPanelSlot>(PendingMask->Slot);
		const UCanvasPanelSlot* HoverSlot = Cast<UCanvasPanelSlot>(PendingHover->Slot);
		const UCanvasPanelSlot* PressedSlot = Cast<UCanvasPanelSlot>(PendingPressed->Slot);
		const UCanvasPanelSlot* ButtonSlot = Cast<UCanvasPanelSlot>(Pending->Slot);
		TestTrue(TEXT("Pending frame, mask and hit area share the same placement"),
			FrameSlot && MaskSlot && HoverSlot && PressedSlot && ButtonSlot
			&& FrameSlot->GetPosition() == ButtonSlot->GetPosition()
			&& FrameSlot->GetSize() == ButtonSlot->GetSize()
			&& HoverSlot->GetPosition() == FrameSlot->GetPosition()
			&& PressedSlot->GetPosition() == FrameSlot->GetPosition()
			&& HoverSlot->GetSize() == FrameSlot->GetSize()
			&& PressedSlot->GetSize() == FrameSlot->GetSize()
			&& FrameSlot->GetZOrder() < HoverSlot->GetZOrder()
			&& HoverSlot->GetZOrder() < PressedSlot->GetZOrder()
			&& PressedSlot->GetZOrder() < ButtonSlot->GetZOrder()
			&& ButtonSlot->GetZOrder() < MaskSlot->GetZOrder());
	}
	const UImage* Header = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_15")));
	TestNotNull(TEXT("Header ornament exists"), Header);
	if (Header)
	{
		TestEqual(TEXT("Header art is organized with the filter textures"),
			GetNameSafe(Header->GetBrush().GetResourceObject()),
			FString(TEXT("T_NotebookFilter_HeaderOrnament")));
	}
	const UTextBlock* Title = Cast<UTextBlock>(Notebook->WidgetTree->FindWidget(TEXT("Text_Title_CurrentQuest")));
	TestNotNull(TEXT("Notebook title supplies the existing font"), Title);
	const TCHAR* ExpectedLabels[] = {TEXT("待处理"), TEXT("进行中"), TEXT("已完成")};
	const TCHAR* GroupNames[] = {TEXT("Group_CommissionPending"), TEXT("Group_CommissionActive"),
		TEXT("Group_CommissionCompleted")};
	const TCHAR* FrameNames[] = {TEXT("Image_27"), TEXT("Image_CommissionActiveNormal"),
		TEXT("Image_CommissionCompletedNormal")};
	const TCHAR* HoverNames[] = {TEXT("Image_CommissionPendingHover"), TEXT("Image_CommissionActiveHover"),
		TEXT("Image_CommissionCompletedHover")};
	const TCHAR* PressedNames[] = {TEXT("Image_CommissionPendingPressed"), TEXT("Image_CommissionActivePressed"),
		TEXT("Image_CommissionCompletedPressed")};
	const TCHAR* FillNames[] = {TEXT("Image_CommissionPendingFill"), TEXT("Image_CommissionActiveFill"),
		TEXT("Image_CommissionCompletedFill")};
	int32 LabelIndex = 0;
	for (UButton* Button : {Pending, Active, Completed})
	{
		const UCanvasPanel* Group = Cast<UCanvasPanel>(Notebook->WidgetTree->FindWidget(GroupNames[LabelIndex]));
		TestNotNull(TEXT("Phase has one movable designer group"), Group);
		const FButtonStyle& Style = Button->GetStyle();
		for (const FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed})
		{
			TestEqual(TEXT("Three hit buttons do not snap artwork"),
				Brush->DrawAs, ESlateBrushDrawType::NoDrawType);
		}
		const UImage* Normal = Cast<UImage>(Notebook->WidgetTree->FindWidget(FrameNames[LabelIndex]));
		const UImage* Hover = Cast<UImage>(Notebook->WidgetTree->FindWidget(HoverNames[LabelIndex]));
		const UImage* PressedImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(PressedNames[LabelIndex]));
		const UImage* Fill = Cast<UImage>(Notebook->WidgetTree->FindWidget(FillNames[LabelIndex]));
		TestNotNull(TEXT("Phase default layer"), Normal);
		TestNotNull(TEXT("Phase hover layer"), Hover);
		TestNotNull(TEXT("Phase pressed layer"), PressedImage);
		TestNotNull(TEXT("Phase gradient layer"), Fill);
		if (Group && Normal && Hover && PressedImage && Fill)
		{
			TestTrue(TEXT("Every phase layer and hit target moves with its group"),
				Group->GetChildrenCount() == 5 && Normal->GetParent() == Group
				&& Hover->GetParent() == Group && PressedImage->GetParent() == Group
				&& Fill->GetParent() == Group && Button->GetParent() == Group);
			TestTrue(TEXT("Designer selects the group instead of individual layers"),
				!Group->IsLockedInDesigner() && Normal->IsLockedInDesigner()
				&& Hover->IsLockedInDesigner() && PressedImage->IsLockedInDesigner()
				&& Fill->IsLockedInDesigner() && Button->IsLockedInDesigner()
				&& Button->GetContent() && Button->GetContent()->IsLockedInDesigner());
		}
		if (Normal && Hover && PressedImage && Fill
			&& PendingFrame && PendingHover && PendingPressed && PendingMask)
		{
			TestTrue(TEXT("All phases use the same three parchment assets"),
				Normal->GetBrush().GetResourceObject() == PendingFrame->GetBrush().GetResourceObject()
				&& Hover->GetBrush().GetResourceObject() == PendingHover->GetBrush().GetResourceObject()
				&& PressedImage->GetBrush().GetResourceObject() == PendingPressed->GetBrush().GetResourceObject()
				&& Fill->GetBrush().GetResourceObject() == PendingMask->GetBrush().GetResourceObject());
			const UCanvasPanelSlot* NormalSlot = Cast<UCanvasPanelSlot>(Normal->Slot);
			const UCanvasPanelSlot* HoverSlot = Cast<UCanvasPanelSlot>(Hover->Slot);
			const UCanvasPanelSlot* PressedSlot = Cast<UCanvasPanelSlot>(PressedImage->Slot);
			const UCanvasPanelSlot* ButtonSlot = Cast<UCanvasPanelSlot>(Button->Slot);
			TestTrue(TEXT("Three frames form one aligned top row"),
				NormalSlot && HoverSlot && PressedSlot && ButtonSlot
				&& NormalSlot->GetPosition() == ButtonSlot->GetPosition()
				&& NormalSlot->GetSize() == ButtonSlot->GetSize()
				&& NormalSlot->GetSize().Equals(FVector2D(184.f, 68.f), 0.01f)
				&& HoverSlot->GetPosition() == NormalSlot->GetPosition()
				&& PressedSlot->GetPosition() == NormalSlot->GetPosition()
				&& NormalSlot->GetPosition().IsNearlyZero());
			const UCanvasPanelSlot* FillSlot = Cast<UCanvasPanelSlot>(Fill->Slot);
			TestTrue(TEXT("Gradient stays centered inside its frame"),
				FillSlot && NormalSlot
				&& FillSlot->GetPosition().Equals(NormalSlot->GetPosition() + FVector2D(6.f, 7.f), 0.01f)
				&& FillSlot->GetSize().Equals(FVector2D(172.f, 54.f), 0.01f));
			TestEqual(TEXT("No phase starts highlighted"), Hover->GetColorAndOpacity().A, 0.f);
			TestEqual(TEXT("Press starts transparent"), PressedImage->GetColorAndOpacity().A, 0.f);
		}
		const UTextBlock* Label = Cast<UTextBlock>(Button->GetContent());
		TestNotNull(TEXT("Button has an editable UE text label"), Label);
		if (Label)
		{
			TestEqual(TEXT("Button label text"), Label->GetText().ToString(), FString(ExpectedLabels[LabelIndex]));
			const UTextBlock* FirstLabel = Cast<UTextBlock>(Pending->GetContent());
			if (FirstLabel)
				TestEqual(TEXT("All filter labels use the same point size"), Label->GetFont().Size, FirstLabel->GetFont().Size);
			if (Title)
			{
				TestTrue(TEXT("Button label uses notebook font"),
					Label->GetFont().FontObject == Title->GetFont().FontObject);
			}
		}
		++LabelIndex;
	}
	const UImage* CompletedFrame = Cast<UImage>(Notebook->WidgetTree->FindWidget(
		TEXT("Image_CommissionCompletedNormal")));
	const UCanvasPanelSlot* HeaderSlot = Header ? Cast<UCanvasPanelSlot>(Header->Slot) : nullptr;
	const UCanvasPanelSlot* FirstSlot = PendingFrame && PendingFrame->GetParent()
		? Cast<UCanvasPanelSlot>(PendingFrame->GetParent()->Slot) : nullptr;
	const UCanvasPanelSlot* LastSlot = CompletedFrame && CompletedFrame->GetParent()
		? Cast<UCanvasPanelSlot>(CompletedFrame->GetParent()->Slot) : nullptr;
	TestTrue(TEXT("The full button row is centered within the ornament"),
		HeaderSlot && FirstSlot && LastSlot
		&& FMath::Abs((FirstSlot->GetPosition().X + LastSlot->GetPosition().X
			+ LastSlot->GetSize().X) * 0.5f
			- (HeaderSlot->GetPosition().X + HeaderSlot->GetSize().X * 0.5f)) < 3.f);
	Active->OnClicked.Broadcast();
	TestEqual(TEXT("Active click changes selected phase"), Notebook->GetSelectedCommissionFilterIndex(), 1);
	Completed->OnClicked.Broadcast();
	TestEqual(TEXT("Completed click changes selected phase"), Notebook->GetSelectedCommissionFilterIndex(), 2);
	Pending->OnClicked.Broadcast();
	TestEqual(TEXT("Pending click changes selected phase"), Notebook->GetSelectedCommissionFilterIndex(), 0);
	for (UButton* Button : {Pending, Active, Completed})
	{
		TestEqual(TEXT("Click leaves the phase hit target transparent"),
			Button->GetStyle().Normal.DrawAs, ESlateBrushDrawType::NoDrawType);
	}

	Notebook->RemoveFromParent();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNotebookCommissionFilterListTest,
	"Dispatch.Widget.Notebook.CommissionFilter.ListSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNotebookCommissionFilterListTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	UClass* NotebookClass = LoadClass<UPlayerNotebookWidget>(
		nullptr, TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	if (!TestNotNull(TEXT("World exists"), World)
		|| !TestNotNull(TEXT("Notebook class loads"), NotebookClass))
	{
		return false;
	}
	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(World, NotebookClass);
	if (!TestNotNull(TEXT("Notebook exists"), Notebook))
	{
		return false;
	}
	Notebook->AddToViewport();
	Notebook->InitializeCommissionFilterInteraction();
	if (!TestNotNull(TEXT("Real notebook has a quest row class"), Notebook->QuestListItemClass.Get()))
	{
		Notebook->RemoveFromParent();
		return false;
	}
	UScrollBox* List = Cast<UScrollBox>(Notebook->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
	UButton* Pending = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
	UButton* Active = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionActive")));
	UButton* Completed = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionCompleted")));
	if (!TestNotNull(TEXT("Quest list exists"), List)
		|| !TestNotNull(TEXT("Pending button exists"), Pending)
		|| !TestNotNull(TEXT("Active button exists"), Active)
		|| !TestNotNull(TEXT("Completed button exists"), Completed))
	{
		Notebook->RemoveFromParent();
		return false;
	}
	TestTrue(TEXT("Category buttons are bound in the constructed notebook"),
		Pending->OnClicked.IsBound() && Active->OnClicked.IsBound() && Completed->OnClicked.IsBound());

	FQuestInfo PendingQuest;
	PendingQuest.QuestID = TEXT("Quest.Pending");
	PendingQuest.QuestState = EQuestRuntimeState::Accepted;
	FQuestInfo CompletedQuest;
	CompletedQuest.QuestID = TEXT("Quest.Completed");
	CompletedQuest.QuestState = EQuestRuntimeState::Sealed;
	FQuestInfo ActiveQuest;
	ActiveQuest.QuestID = TEXT("Quest.Active");
	ActiveQuest.NotebookStage = EQuestNotebookStage::Active;
	FQuestInfo UnacceptedQuest;
	UnacceptedQuest.QuestID = TEXT("Quest.Unaccepted");
	UnacceptedQuest.QuestState = EQuestRuntimeState::Available;
	Notebook->BuildQuestList({PendingQuest, ActiveQuest, CompletedQuest, UnacceptedQuest});
	TestEqual(TEXT("Default pending filter displays one accepted quest"), List->GetChildrenCount(), 1);
	if (List->GetChildrenCount() == 1)
	{
		UQuestListItemWidget* Row = Cast<UQuestListItemWidget>(List->GetChildAt(0));
		TestNotNull(TEXT("Pending row exists"), Row);
		if (Row)
		{
			TestEqual(TEXT("Pending row is the accepted quest"), Row->GetQuestData().QuestID, PendingQuest.QuestID);
			Notebook->SelectQuestItem(Row);
		}
	}
	Completed->OnClicked.Broadcast();
	TestEqual(TEXT("Completed click selects category"), Notebook->GetSelectedCommissionFilterIndex(), 2);
	TestEqual(TEXT("Completed filter displays one quest"), List->GetChildrenCount(), 1);
	if (List->GetChildrenCount() == 1)
	{
		const UQuestListItemWidget* Row = Cast<UQuestListItemWidget>(List->GetChildAt(0));
		TestNotNull(TEXT("Completed row exists"), Row);
		if (Row)
		{
			TestEqual(TEXT("Completed row matches"), Row->GetQuestData().QuestID, CompletedQuest.QuestID);
		}
	}
	TestFalse(TEXT("Changing category clears previous detail selection"), Notebook->HasQuestSelection());
	Active->OnClicked.Broadcast();
	TestEqual(TEXT("Active click selects category"), Notebook->GetSelectedCommissionFilterIndex(), 1);
	TestEqual(TEXT("Active filter displays one dispatched quest"), List->GetChildrenCount(), 1);
	if (List->GetChildrenCount() == 1)
	{
		const UQuestListItemWidget* Row = Cast<UQuestListItemWidget>(List->GetChildAt(0));
		TestNotNull(TEXT("Active row exists"), Row);
		if (Row)
		{
			TestEqual(TEXT("Active row matches"), Row->GetQuestData().QuestID, ActiveQuest.QuestID);
		}
	}
	Notebook->BuildQuestList({CompletedQuest});
	TestEqual(TEXT("An empty category stays empty after input refresh"), List->GetChildrenCount(), 0);
	Pending->OnClicked.Broadcast();
	TestEqual(TEXT("Pending category remains empty for completed-only input"), List->GetChildrenCount(), 0);
	Notebook->RemoveFromParent();
	return true;
}

#endif
