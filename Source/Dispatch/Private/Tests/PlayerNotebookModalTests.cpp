#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Controller/DispatchPlayerController.h"
#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPlayerNotebookModalPresentationTest,
	"Dispatch.Widget.QuestNotebook.ModalPresentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerNotebookModalPresentationTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADispatchPlayerController* Controller = TestWorld->SpawnActor<ADispatchPlayerController>();
	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(
		TestWorld,
		UPlayerNotebookWidget::StaticClass());
	TestNotNull(TEXT("Dispatch player controller can be spawned"), Controller);
	TestNotNull(TEXT("Notebook widget can be created"), Notebook);
	TestNotNull(TEXT("Notebook owns a widget tree"), Notebook ? Notebook->WidgetTree.Get() : nullptr);
	if (!Controller || !Notebook || !Notebook->WidgetTree)
	{
		return false;
	}

	UCanvasPanel* RootCanvas = Notebook->WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(),
		TEXT("NotebookModalTestRoot"));
	Notebook->WidgetTree->RootWidget = RootCanvas;
	TestNotNull(TEXT("Notebook test root can be created"), RootCanvas);
	if (!RootCanvas)
	{
		return false;
	}

	Controller->SetPlayerHUDVisible(true);
	Notebook->ActivateModalPresentation(Controller);
	TestFalse(
		TEXT("Opening notebook hides requested HUD"),
		Controller->IsPlayerHUDRequestedVisible());

	UBackgroundBlur* Blur = Cast<UBackgroundBlur>(
		Notebook->WidgetTree->FindWidget(TEXT("NotebookModalBackgroundBlur")));
	TestNotNull(TEXT("Notebook creates a background blur"), Blur);
	if (!Blur)
	{
		return false;
	}

	TestEqual(TEXT("Blur is medium strength"), Blur->GetBlurStrength(), 12.0f);
	TestTrue(TEXT("Blur overrides automatic radius"), Blur->GetOverrideAutoRadiusCalculation());
	TestEqual(TEXT("Blur radius is eight"), Blur->GetBlurRadius(), 8);
	TestEqual(
		TEXT("Blur ignores hit testing"),
		Blur->GetVisibility(),
		ESlateVisibility::HitTestInvisible);

	UCanvasPanelSlot* BlurSlot = Cast<UCanvasPanelSlot>(Blur->Slot);
	TestNotNull(TEXT("Blur uses a canvas slot"), BlurSlot);
	if (!BlurSlot)
	{
		return false;
	}

	TestTrue(
		TEXT("Blur fills the root"),
		BlurSlot->GetAnchors() == FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	TestTrue(
		TEXT("Blur has zero offsets"),
		BlurSlot->GetOffsets() == FMargin(0.0f));
	TestTrue(TEXT("Blur is behind book content"), BlurSlot->GetZOrder() < 0);

	UBorder* Tint = Cast<UBorder>(Blur->GetContent());
	TestNotNull(TEXT("Blur owns a tint border"), Tint);
	if (!Tint)
	{
		return false;
	}

	TestTrue(
		TEXT("Tint is twenty percent black"),
		Tint->GetBrushColor().Equals(FLinearColor(0.0f, 0.0f, 0.0f, 0.20f)));

	Notebook->ActivateModalPresentation(Controller);
	TestEqual(
		TEXT("Repeated activation creates no duplicate layer"),
		RootCanvas->GetChildrenCount(),
		1);
	Notebook->DeactivateModalPresentation();
	TestTrue(
		TEXT("Closing restores initially visible HUD"),
		Controller->IsPlayerHUDRequestedVisible());

	Controller->SetPlayerHUDVisible(false);
	Notebook->ActivateModalPresentation(Controller);
	Notebook->DeactivateModalPresentation();
	TestFalse(
		TEXT("Closing preserves initially hidden HUD"),
		Controller->IsPlayerHUDRequestedVisible());

	return true;
}

#endif
