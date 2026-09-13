#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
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
		TEXT("Hover exposes the clickable tab"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(false, true, false),
		-2.0f);
	TestEqual(
		TEXT("The selected quest tab stays exposed after the pointer leaves"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(true, false, false),
		-1.0f);
	TestEqual(
		TEXT("Hovering the selected quest tab still produces visible feedback"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(true, true, false),
		-2.0f);
	TestEqual(
		TEXT("Pressing pushes the movable body back toward its fixed root"),
		UPlayerNotebookWidget::ResolveQuestTabBodyOffset(true, true, true),
		1.0f);

	TestEqual(TEXT("Idle scale"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(false, false, false), 1.0f);
	TestEqual(TEXT("Selected scale"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(true, false, false), 1.02f);
	TestEqual(TEXT("Hover scale"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(true, true, false), 1.05f);
	TestEqual(TEXT("Pressed scale"), UPlayerNotebookWidget::ResolveQuestTabBodyScale(true, true, true), 0.98f);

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
		TestEqual(TEXT("The selected quest body starts slightly offset"), BodyImage->GetRenderTransform().Translation.X, -1.0);
		TestEqual(TEXT("The selected quest body starts slightly enlarged"), BodyImage->GetRenderTransform().Scale.X, 1.02);
		TestEqual(TEXT("The body scales from its fixed right edge"), BodyImage->GetRenderTransformPivot().X, 1.0);
		TestEqual(TEXT("The fixed root remains unmoved"), FixedRootImage->GetRenderTransform().Translation.X, 0.0);
	}
	if (BagBodyImage && BagFixedRootImage)
	{
		TestEqual(TEXT("The bag body does not consume pointer input"), BagBodyImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The fixed bag root does not consume pointer input"), BagFixedRootImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The unselected bag body starts at normal scale"), BagBodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("The bag body scales from its fixed right edge"), BagBodyImage->GetRenderTransformPivot().X, 1.0);
		TestEqual(TEXT("The fixed bag root remains unmoved"), BagFixedRootImage->GetRenderTransform().Translation.X, 0.0);
	}
	if (ClueBodyImage && ClueFixedRootImage)
	{
		TestEqual(TEXT("The clue body does not consume pointer input"), ClueBodyImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The fixed clue root does not consume pointer input"), ClueFixedRootImage->GetVisibility(), ESlateVisibility::HitTestInvisible);
		TestEqual(TEXT("The unselected clue body starts at normal scale"), ClueBodyImage->GetRenderTransform().Scale.X, 1.0);
		TestEqual(TEXT("The clue body scales from its fixed right edge"), ClueBodyImage->GetRenderTransformPivot().X, 1.0);
		TestEqual(TEXT("The fixed clue root remains unmoved"), ClueFixedRootImage->GetRenderTransform().Translation.X, 0.0);
	}

	if (BagButton && BagBodyImage)
	{
		BagButton->OnHovered.Broadcast();
		Notebook->InitializeNotebookTabInteraction();
		TestEqual(TEXT("Hovering the bag uses the same scale as the quest tab"), BagBodyImage->GetRenderTransform().Scale.X, 1.05);
		TestEqual(TEXT("Hovering the bag uses the same offset as the quest tab"), BagBodyImage->GetRenderTransform().Translation.X, -2.0);
	}
	if (ClueButton && ClueBodyImage)
	{
		ClueButton->OnHovered.Broadcast();
		Notebook->InitializeNotebookTabInteraction();
		TestEqual(TEXT("Hovering the clue uses the same scale as the quest tab"), ClueBodyImage->GetRenderTransform().Scale.X, 1.05);
		TestEqual(TEXT("Hovering the clue uses the same offset as the quest tab"), ClueBodyImage->GetRenderTransform().Translation.X, -2.0);
	}

	Notebook->RemoveFromParent();
	return true;
}

#endif
