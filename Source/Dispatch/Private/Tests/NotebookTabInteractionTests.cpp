#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNotebookTabInteractionStateTest,
	"Dispatch.Widget.Notebook.TabInteraction.StateOffsets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNotebookTabInteractionStateTest::RunTest(const FString& Parameters)
{
	TestEqual(
		TEXT("Idle tabs sit flush with the book"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(false, false, false),
		0.0f);
	TestEqual(
		TEXT("Hover pulls the card body out from under its fixed root"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(false, true, false),
		-8.0f);
	TestEqual(
		TEXT("The selected quest tab remains slightly drawn out after the pointer leaves"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(true, false, false),
		-3.0f);
	TestEqual(
		TEXT("Hovering the selected quest tab fully draws the card out"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(true, true, false),
		-8.0f);
	TestEqual(
		TEXT("Pressing keeps the card body inside the fixed root"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(true, true, true),
		-3.0f);

	TestEqual(TEXT("Idle scale"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(false, false, false), 1.0f);
	TestEqual(TEXT("Selected card retains its source proportions"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(true, false, false), 1.0f);
	TestEqual(TEXT("Hovered card retains its source proportions"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(true, true, false), 1.0f);
	TestEqual(TEXT("Pressed card retains its source proportions"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(true, true, true), 1.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNotebookTabInteractionBlueprintBindingsTest,
	"Dispatch.Widget.Notebook.TabInteraction.BlueprintBindings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNotebookTabInteractionBlueprintBindingsTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = FAutomationEditorCommonUtils::CreateNewMap();
	UClass* NotebookClass = LoadClass<UPlayerNotebookWidget>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	TestNotNull(TEXT("The player notebook Blueprint loads"), NotebookClass);
	if (!TestWorld || !NotebookClass)
	{
		return false;
	}

	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(TestWorld, NotebookClass);
	TestNotNull(TEXT("The player notebook widget can be created"), Notebook);
	if (!Notebook)
	{
		return false;
	}

	Notebook->AddToViewport();
	Notebook->InitializeNotebookTabInteraction();
	UButton* QuestButton = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_TabQuest")));
	UButton* BagButton = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_TabBag")));
	UButton* ClueButton = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_TabClue")));
	UImage* BodyImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_Body")));
	UImage* FixedRootImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_FixedRoot")));
	UImage* BagBodyImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_Body01")));
	UImage* BagFixedRootImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_FixedRoot01")));
	UImage* ClueBodyImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_Body02")));
	UImage* ClueFixedRootImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_FixedRoot02")));
	TestNotNull(TEXT("Quest tab button binding exists"), QuestButton);
	TestNotNull(TEXT("Bag tab button binding exists"), BagButton);
	TestNotNull(TEXT("Clue tab button binding exists"), ClueButton);
	TestNotNull(TEXT("Movable quest tab body binding exists"), BodyImage);
	TestNotNull(TEXT("Fixed quest tab root binding exists"), FixedRootImage);
	TestNotNull(TEXT("Movable bag tab body binding exists"), BagBodyImage);
	TestNotNull(TEXT("Fixed bag tab root binding exists"), BagFixedRootImage);
	TestNotNull(TEXT("Movable clue tab body binding exists"), ClueBodyImage);
	TestNotNull(TEXT("Fixed clue tab root binding exists"), ClueFixedRootImage);

	if (QuestButton)
	{
		TestEqual(
			TEXT("The default button rectangle is disabled"),
			QuestButton->GetStyle().Normal.DrawAs,
			ESlateBrushDrawType::NoDrawType);
	}
	if (BagButton)
	{
		TestEqual(
			TEXT("The bag button rectangle is disabled"),
			BagButton->GetStyle().Normal.DrawAs,
			ESlateBrushDrawType::NoDrawType);
	}
	if (ClueButton)
	{
		TestEqual(
			TEXT("The clue button rectangle is disabled"),
			ClueButton->GetStyle().Normal.DrawAs,
			ESlateBrushDrawType::NoDrawType);
	}
	if (BodyImage && FixedRootImage)
	{
		TestEqual(TEXT("The body does not consume pointer input"), BodyImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The fixed root does not consume pointer input"), FixedRootImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The selected quest body rests slightly inside its fixed root"), BodyImage->GetRenderTransform().Translation.X, -3.0);
		TestEqual(TEXT("The selected quest body keeps its source proportions"), BodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("The body keeps a fixed-root pivot for source compatibility"), BodyImage->GetRenderTransformPivot().X, 1.0);
		TestEqual(TEXT("The fixed root remains unmoved"), FixedRootImage->GetRenderTransform().Translation.X, 0.0);
	}
	if (UCanvasPanelSlot* QuestTabSlot = Cast<UCanvasPanelSlot>(QuestButton ? QuestButton->Slot : nullptr))
	{
		TestEqual(TEXT("The drawout card keeps its original body width instead of being horizontally compressed"), QuestTabSlot->GetSize().X, 183.203125);
		TestEqual(TEXT("The drawout card preserves the established tag height"), QuestTabSlot->GetSize().Y, 113.0);
	}
	else
	{
		AddError(TEXT("The quest tab must be hosted by a CanvasPanel slot so its extended body and fixed root share a layout."));
	}
	if (UCanvasPanelSlot* BagTabSlot = Cast<UCanvasPanelSlot>(BagButton ? BagButton->Slot : nullptr))
	{
		TestEqual(TEXT("The bag drawout card uses the same extended width as the quest tab"), BagTabSlot->GetSize().X, 183.203125);
		TestEqual(TEXT("The bag drawout card preserves the established tag height"), BagTabSlot->GetSize().Y, 113.0);
	}
	else
	{
		AddError(TEXT("The bag tab must use the same CanvasPanel drawout layout as the quest tab."));
	}
	if (UCanvasPanelSlot* ClueTabSlot = Cast<UCanvasPanelSlot>(ClueButton ? ClueButton->Slot : nullptr))
	{
		TestEqual(TEXT("The clue drawout card uses the same extended width as the quest tab"), ClueTabSlot->GetSize().X, 183.203125);
		TestEqual(TEXT("The clue drawout card preserves the established tag height"), ClueTabSlot->GetSize().Y, 113.0);
	}
	else
	{
		AddError(TEXT("The clue tab must use the same CanvasPanel drawout layout as the quest tab."));
	}
	if (BagBodyImage && BagFixedRootImage)
	{
		TestEqual(TEXT("The bag body does not consume pointer input"), BagBodyImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The fixed bag root does not consume pointer input"), BagFixedRootImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The unselected bag body starts at normal scale"), BagBodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("The bag body scales from its fixed right edge"), BagBodyImage->GetRenderTransformPivot().X, 1.0);
		TestEqual(TEXT("The fixed bag root remains unmoved"), BagFixedRootImage->GetRenderTransform().Translation.X, 0.0);
		TestEqual(
			TEXT("The bag fixed root uses the bronze drawout texture"),
			GetPathNameSafe(BagFixedRootImage->GetBrush().GetResourceObject()),
			FString(TEXT("/Game/UI/Inventory_UI/Tabs/T_NotebookTab_Inventory_Bronze_FixedRoot_UI256.T_NotebookTab_Inventory_Bronze_FixedRoot_UI256")));
	}
	if (ClueBodyImage && ClueFixedRootImage)
	{
		TestEqual(TEXT("The clue body does not consume pointer input"), ClueBodyImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The fixed clue root does not consume pointer input"), ClueFixedRootImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The unselected clue body starts at normal scale"), ClueBodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("The clue body scales from its fixed right edge"), ClueBodyImage->GetRenderTransformPivot().X, 1.0);
		TestEqual(TEXT("The fixed clue root remains unmoved"), ClueFixedRootImage->GetRenderTransform().Translation.X, 0.0);
		TestEqual(
			TEXT("The clue fixed root uses the silver drawout texture"),
			GetPathNameSafe(ClueFixedRootImage->GetBrush().GetResourceObject()),
			FString(TEXT("/Game/UI/Inventory_UI/Tabs/T_NotebookTab_Clue_Silver_FixedRoot_UI256.T_NotebookTab_Clue_Silver_FixedRoot_UI256")));
	}

	if (BagButton && BagBodyImage)
	{
		BagButton->OnHovered.Broadcast();
		Notebook->InitializeNotebookTabInteraction();
		TestEqual(TEXT("Hovering the bag keeps the same undistorted scale as the quest tab"), BagBodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("Hovering the bag uses the same full drawout offset as the quest tab"), BagBodyImage->GetRenderTransform().Translation.X, -8.0);
	}
	if (ClueButton && ClueBodyImage)
	{
		ClueButton->OnHovered.Broadcast();
		Notebook->InitializeNotebookTabInteraction();
		TestEqual(TEXT("Hovering the clue keeps the same undistorted scale as the quest tab"), ClueBodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("Hovering the clue uses the same full drawout offset as the quest tab"), ClueBodyImage->GetRenderTransform().Translation.X, -8.0);
	}

	Notebook->RemoveFromParent();
	return true;
}

#endif
