#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetCompilingManager.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Input/HittestGrid.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SVirtualWindow.h"
#include "Widgets/Input/SButton.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNotebookFilterRenderedLayoutTest,
	"Dispatch.Widget.Notebook.CommissionFilter.RenderedLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNotebookFilterRenderedLayoutTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	UClass* NotebookClass = LoadClass<UPlayerNotebookWidget>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	if (!TestNotNull(TEXT("Notebook class"), NotebookClass) || !World)
	{
		return false;
	}
	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(World, NotebookClass);
	if (!TestNotNull(TEXT("Notebook instance"), Notebook))
	{
		return false;
	}
	Notebook->InitializeCommissionFilterInteraction();
	const FVector2D Resolution(1920.f, 1080.f);
	TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(Resolution);
	Window->SetContent(Notebook->TakeWidget());
	FHittestGrid HitGrid;
	FWidgetRenderer Renderer(true);
	UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
	FAssetCompilingManager::Get().FinishAllCompilation();
	FSlateApplication::Get().RegisterVirtualWindow(Window);
	FSlateApplication::Get().SetCursorPos(FVector2D(-1000.f, -1000.f));
	Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.f);
	FlushRenderingCommands();

	// Moving the designer container must carry the artwork, input target and text together.
	for (const TCHAR* Suffix : {TEXT("Pending"), TEXT("Active"), TEXT("Completed")})
	{
		UCanvasPanel* Group = Cast<UCanvasPanel>(Notebook->WidgetTree->FindWidget(
			*(FString(TEXT("Group_Commission")) + Suffix)));
		UCanvasPanelSlot* GroupSlot = Group ? Cast<UCanvasPanelSlot>(Group->Slot) : nullptr;
		if (!TestNotNull(TEXT("Movable filter container"), GroupSlot)) continue;
		TArray<UWidget*> Parts = Group->GetAllChildren();
		for (UWidget* Part : Group->GetAllChildren())
		{
			if (UButton* Button = Cast<UButton>(Part)) Parts.Add(Button->GetContent());
		}
		TArray<FVector2D> Before;
		for (UWidget* Part : Parts) Before.Add(Part->GetCachedGeometry().GetAbsolutePosition());
		const FVector2D Original = GroupSlot->GetPosition();
		GroupSlot->SetPosition(Original + FVector2D(17.f, 11.f));
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.f);
		const FVector2D Delta = Parts[0]->GetCachedGeometry().GetAbsolutePosition() - Before[0];
		TestTrue(TEXT("Moving the container moves its contents on screen"), Delta.SizeSquared() > 1.f);
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			TestTrue(TEXT("Artwork, button and text follow the same translation"),
				(Parts[Index]->GetCachedGeometry().GetAbsolutePosition() - Before[Index]).Equals(Delta, 0.1f));
		}
		GroupSlot->SetPosition(Original);
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.f);
	}
	FlushRenderingCommands();

	for (const TCHAR* Name : {TEXT("Button_CommissionPending"),
		TEXT("Button_CommissionActive"), TEXT("Button_CommissionCompleted")})
	{
		UButton* Button = Cast<UButton>(Notebook->WidgetTree->FindWidget(Name));
		if (!TestNotNull(TEXT("Rendered filter button"), Button))
		{
			continue;
		}
		const UTextBlock* Label = Cast<UTextBlock>(Button->GetContent());
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter render: %s hovered=%d pressed=%d"),
			Name, Button->IsHovered(), Button->IsPressed());
		if (!TestNotNull(TEXT("Rendered UE text label"), Label))
		{
			continue;
		}
		const FGeometry ButtonGeometry = Button->GetCachedGeometry();
		const FGeometry LabelGeometry = Label->GetCachedGeometry();
		const FVector2D ButtonCenter = ButtonGeometry.LocalToAbsolute(
			ButtonGeometry.GetLocalSize() * 0.5f);
		const FVector2D LabelCenter = LabelGeometry.LocalToAbsolute(
			LabelGeometry.GetLocalSize() * 0.5f);
		TestTrue(TEXT("Label remains centered on its button"),
			FMath::Abs(ButtonCenter.X - LabelCenter.X) < 10.f
			&& FMath::Abs(ButtonCenter.Y - LabelCenter.Y) < 2.f);
	}
	TArray<FColor> Pixels;
	Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/NotebookFilter");
	IFileManager::Get().MakeDirectory(*Directory, true);
	const FString Screenshot = Directory / TEXT("ThreePhaseParchment_1920x1080.bmp");
	TestTrue(TEXT("Notebook filter screenshot saved"),
		Pixels.Num() == 1920 * 1080
		&& FFileHelper::CreateBitmap(*Screenshot, 1920, 1080, Pixels.GetData()));
	const TCHAR* PhaseSuffixes[] = {TEXT("Pending"), TEXT("Active"), TEXT("Completed")};
	for (int32 SelectedIndex : {1, 2, 0})
	{
		UButton* Selected = Cast<UButton>(Notebook->WidgetTree->FindWidget(
			*(FString(TEXT("Button_Commission")) + PhaseSuffixes[SelectedIndex])));
		if (!TestNotNull(TEXT("Selectable phase"), Selected)) continue;
		Selected->OnClicked.Broadcast();
		for (int32 FrameIndex = 0; FrameIndex < 30; ++FrameIndex)
			Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			UImage* Highlight = Cast<UImage>(Notebook->WidgetTree->FindWidget(
				*(FString(TEXT("Image_Commission")) + PhaseSuffixes[Index] + TEXT("Hover"))));
			if (TestNotNull(TEXT("Phase highlight"), Highlight))
				TestTrue(TEXT("Clicking a filter does not leave any red highlight without hover"),
					FMath::IsNearlyZero(Highlight->GetColorAndOpacity().A, 0.01f));
		}
		FlushRenderingCommands();
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		FFileHelper::CreateBitmap(*(Directory / (FString(TEXT("AfterFilterClick_")) + PhaseSuffixes[SelectedIndex] + TEXT(".bmp"))),
			1920, 1080, Pixels.GetData());
	}
	// Capture authored trial brushes independently of the desktop pointer position.
	UButton* Pending = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
	UImage* HoverImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_CommissionPendingHover")));
	UImage* PressedImage = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_CommissionPendingPressed")));
	UImage* Frame = Cast<UImage>(Notebook->WidgetTree->FindWidget(TEXT("Image_27")));
	if (Pending && Frame && HoverImage && PressedImage)
	{
		UButton* Active = Cast<UButton>(Notebook->WidgetTree->FindWidget(TEXT("Button_CommissionActive")));
		if (!TestNotNull(TEXT("Active filter"), Active)) return false;
		Active->OnClicked.Broadcast();
		for (int32 FrameIndex = 0; FrameIndex < 30; ++FrameIndex)
			Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TSharedPtr<SButton> SlateButton = StaticCastSharedPtr<SButton>(Pending->GetCachedWidget());
		const FVector2D ButtonCenter = Pending->GetCachedGeometry().LocalToAbsolute(
			Pending->GetCachedGeometry().GetLocalSize() * 0.5f);
		const TSet<FKey> NoPressedButtons;
		const FPointerEvent PointerEvent(0, ButtonCenter, ButtonCenter,
			NoPressedButtons, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
		if (!TestTrue(TEXT("Pending button has a Slate widget"), SlateButton.IsValid()))
		{
			return false;
		}
		UTextBlock* PendingLabel = CastChecked<UTextBlock>(Pending->GetContent());
		const FLinearColor DefaultLabelColor = PendingLabel->GetColorAndOpacity().GetSpecifiedColor();
		SlateButton->OnMouseEnter(Pending->GetCachedGeometry(), PointerEvent);
		const TCHAR* StateNames[4] = {TEXT("MidHover"), TEXT("Hover"),
			TEXT("MidPressed"), TEXT("Pressed")};
		for (int32 State = 0; State < 4; ++State)
		{
			if (State == 2)
			{
				SlateButton->OnMouseButtonDown(Pending->GetCachedGeometry(), PointerEvent);
			}
			const int32 FrameCount = State % 2 == 0 ? 1 : 12;
			for (int32 FrameIndex = 0; FrameIndex < FrameCount; ++FrameIndex)
			{
				Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
			}
			UE_LOG(LogTemp, Display, TEXT("NotebookCrossfade state=%s alpha=%.2f/%.2f/%.2f render=%.2f/%.2f/%.2f"),
				StateNames[State], Frame->GetColorAndOpacity().A, HoverImage->GetColorAndOpacity().A,
				PressedImage->GetColorAndOpacity().A, Frame->GetRenderOpacity(),
				HoverImage->GetRenderOpacity(), PressedImage->GetRenderOpacity());
			FlushRenderingCommands();
			Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
			const FString StateFile = Directory / FString::Printf(TEXT("UserParchment_%s.bmp"), StateNames[State]);
			TestTrue(TEXT("Transition layer screenshot saved"),
				FFileHelper::CreateBitmap(*StateFile, 1920, 1080, Pixels.GetData()));
			if (State == 0)
			{
				TestTrue(TEXT("Hover smoothly changes the label toward red brown"),
					PendingLabel->GetColorAndOpacity().GetSpecifiedColor().R > DefaultLabelColor.R);
				TestTrue(TEXT("Hover fades in rather than jumping"),
					HoverImage->GetColorAndOpacity().A > 0.f && HoverImage->GetColorAndOpacity().A < 1.f);
			}
			if (State == 2)
			{
				TestTrue(TEXT("Press fades in rather than jumping"),
					PressedImage->GetColorAndOpacity().A > 0.f && PressedImage->GetColorAndOpacity().A < 1.f);
			}
		}
		SlateButton->OnMouseButtonUp(Pending->GetCachedGeometry(), PointerEvent);
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Press fades out after mouse release"),
			PressedImage->GetColorAndOpacity().A > 0.f && PressedImage->GetColorAndOpacity().A < 1.f);
		FlushRenderingCommands();
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		FFileHelper::CreateBitmap(*(Directory / TEXT("UserParchment_Release.bmp")),
			1920, 1080, Pixels.GetData());
		SlateButton->OnMouseLeave(PointerEvent);
		Active->OnClicked.Broadcast();
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Hover fades out after mouse leave"),
			HoverImage->GetColorAndOpacity().A > 0.f && HoverImage->GetColorAndOpacity().A < 1.f);
		FlushRenderingCommands();
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		FFileHelper::CreateBitmap(*(Directory / TEXT("UserParchment_Leave.bmp")),
			1920, 1080, Pixels.GetData());
		for (int32 FrameIndex = 0; FrameIndex < 30; ++FrameIndex)
			Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Label returns to its default color after leaving even after a click"),
			PendingLabel->GetColorAndOpacity().GetSpecifiedColor().Equals(DefaultLabelColor, 0.001f));
	}
	for (const TCHAR* Suffix : {TEXT("Active"), TEXT("Completed")})
	{
		if (Pending) Pending->OnClicked.Broadcast();
		for (int32 FrameIndex = 0; FrameIndex < 30; ++FrameIndex)
			Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		const FString ButtonName = FString(TEXT("Button_Commission")) + Suffix;
		const FString HoverName = FString(TEXT("Image_Commission")) + Suffix + TEXT("Hover");
		const FString PressedName = FString(TEXT("Image_Commission")) + Suffix + TEXT("Pressed");
		UButton* Button = Cast<UButton>(Notebook->WidgetTree->FindWidget(*ButtonName));
		UImage* Hover = Cast<UImage>(Notebook->WidgetTree->FindWidget(*HoverName));
		UImage* Pressed = Cast<UImage>(Notebook->WidgetTree->FindWidget(*PressedName));
		if (!TestNotNull(TEXT("Additional phase button"), Button)
			|| !TestNotNull(TEXT("Additional hover image"), Hover)
			|| !TestNotNull(TEXT("Additional pressed image"), Pressed))
		{
			continue;
		}
		TSharedPtr<SButton> SlateButton = StaticCastSharedPtr<SButton>(Button->GetCachedWidget());
		if (!TestTrue(TEXT("Additional button has Slate widget"), SlateButton.IsValid())) continue;
		const FVector2D Center = Button->GetCachedGeometry().LocalToAbsolute(
			Button->GetCachedGeometry().GetLocalSize() * 0.5f);
		const TSet<FKey> NoPressedButtons;
		const FPointerEvent PointerEvent(0, Center, Center,
			NoPressedButtons, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
		SlateButton->OnMouseEnter(Button->GetCachedGeometry(), PointerEvent);
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Additional hover fades in"),
			Hover->GetColorAndOpacity().A > 0.f && Hover->GetColorAndOpacity().A < 1.f);
		SlateButton->OnMouseButtonDown(Button->GetCachedGeometry(), PointerEvent);
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Additional press fades in"),
			Pressed->GetColorAndOpacity().A > 0.f && Pressed->GetColorAndOpacity().A < 1.f);
		FlushRenderingCommands();
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		FFileHelper::CreateBitmap(*(Directory / (FString(TEXT("ThreePhase_")) + Suffix + TEXT("_MidPress.bmp"))),
			1920, 1080, Pixels.GetData());
		const float PressedBeforeRelease = Pressed->GetColorAndOpacity().A;
		SlateButton->OnMouseButtonUp(Button->GetCachedGeometry(), PointerEvent);
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Additional press fades out"),
			Pressed->GetColorAndOpacity().A < PressedBeforeRelease);
		const float HoverBeforeLeave = Hover->GetColorAndOpacity().A;
		SlateButton->OnMouseLeave(PointerEvent);
		if (Pending) Pending->OnClicked.Broadcast();
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		TestTrue(TEXT("Additional hover fades out"),
			Hover->GetColorAndOpacity().A < HoverBeforeLeave);
	}
	Window->SetContent(SNullWidget::NullWidget);
	Notebook->RemoveFromParent();
	return true;
}

#endif
