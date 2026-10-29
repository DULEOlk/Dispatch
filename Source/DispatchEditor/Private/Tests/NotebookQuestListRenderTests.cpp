#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AssetCompilingManager.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Input/HittestGrid.h"
#include "InputCoreTypes.h"
#include "Layout/WidgetPath.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SVirtualWindow.h"
#include "Widgets/Input/SButton.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookQuestListPresentationTest,
	"Dispatch.Widget.Notebook.CommissionList.RenderedPresentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNotebookQuestListPresentationTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	UClass* Class = LoadClass<UPlayerNotebookWidget>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	if (!World || !TestNotNull(TEXT("Notebook class"), Class)) return false;
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	if (!TestNotNull(TEXT("Isolated player controller"), Controller)) return false;
	World->AddController(Controller);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	LocalPlayer->PlayerController = Controller;
	Controller->Player = LocalPlayer;
	if (!TestTrue(TEXT("The fixture supplies a valid player context"), FLocalPlayerContext(LocalPlayer, World).IsValid())) return false;
	UPlayerNotebookWidget* Notebook = CreateWidget<UPlayerNotebookWidget>(Controller, Class);
	if (!TestNotNull(TEXT("Notebook with a valid player context"), Notebook)) return false;
	UScrollBox* Scroll = Cast<UScrollBox>(Notebook->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
	if (!TestNotNull(TEXT("Quest scroll box"), Scroll)) return false;
	const TCHAR* Titles[] = {TEXT("清理魔物巢穴"), TEXT("护送商队"), TEXT("调查失踪村民")};
	const TCHAR* Locations[] = {TEXT("迷雾森林 · 东部林区"), TEXT("贸易之路 · 南段"), TEXT("风语平原 · 西侧村庄")};
	const TCHAR* Summaries[] = {TEXT("清除林区魔物，保障周边\n居民安全。"),
		TEXT("护送商队前往城镇，\n确保货物安全。"), TEXT("前往村庄调查失踪原因。")};
	const TCHAR* Icons[] = {
		TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_03_HeartlessDeer.T_CommissionCards_03_HeartlessDeer"),
		TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_04_VanishedCaravan.T_CommissionCards_04_VanishedCaravan"),
		TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_04_VanishedCaravan.T_CommissionCards_04_VanishedCaravan")};
	TArray<FQuestInfo> Records;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FQuestInfo Quest;
		Quest.QuestID = FName(*FString::Printf(TEXT("Preview.List.%d"), Index));
		Quest.QuestTitle = FText::FromString(Titles[Index]);
		Quest.QuestLocation = FText::FromString(Locations[Index]);
		Quest.QuestRequester = FText::FromString(TEXT("林地巡守队"));
		Quest.QuestReward = FText::FromString(TEXT("120金币"));
		Quest.QuestSummary = FText::FromString(Summaries[Index]);
		Quest.QuestState = EQuestRuntimeState::Accepted;
		Quest.NotebookStage = EQuestNotebookStage::Pending;
		Quest.QuestListIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Icons[Index]));
		Records.Add(Quest);
	}
	Notebook->InitializeCommissionFilterInteraction();
	Notebook->BuildQuestList(Records);
	const FVector2D Resolution(1920.f, 1080.f);
	TSharedRef<SVirtualWindow> Window = SNew(SVirtualWindow).Size(Resolution);
	Window->SetContent(Notebook->TakeWidget());
	FWidgetRenderer Renderer(true);
	FHittestGrid HitGrid;
	UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
	FAssetCompilingManager::Get().FinishAllCompilation();
	FSlateApplication::Get().RegisterVirtualWindow(Window);
	FSlateApplication::Get().SetCursorPos(FVector2D(-1000.f, -1000.f));
	auto Draw = [&]()
	{
		Renderer.DrawWindow(Target, HitGrid, Window, 1.f, Resolution, 0.05f);
		FlushRenderingCommands();
	};
	Draw();
	Draw();
	TestEqual(TEXT("Three generated cards"), Scroll->GetChildrenCount(), 3);
	FVector2D PreviousPosition = FVector2D::ZeroVector;
	UQuestListItemWidget* Second = nullptr;
	TArray<UWidget*> ShadowGroups;
	for (int32 Index = 0; Index < Scroll->GetChildrenCount(); ++Index)
	{
		UQuestListItemWidget* Row = Cast<UQuestListItemWidget>(Scroll->GetChildAt(Index));
		if (!TestNotNull(TEXT("Generated typed row"), Row)) continue;
		if (Index == 1) Second = Row;
		TestNotNull(TEXT("Every generated card exposes an authored status stamp"), Row->WidgetTree->FindWidget(TEXT("Image_StatusStamp")));
		TestNotNull(TEXT("Every generated card exposes a stamp date field"), Row->WidgetTree->FindWidget(TEXT("Text_StampDate")));
		if (UWidget* LocationLabel = Row->WidgetTree->FindWidget(TEXT("Text_Location")))
			if (UWidget* StampLayer = Row->WidgetTree->FindWidget(TEXT("Group_StatusStamp")))
			{
				const FGeometry& LabelGeometry = LocationLabel->GetCachedGeometry();
				const FVector2D LabelRight = StampLayer->GetCachedGeometry().AbsoluteToLocal(LabelGeometry.LocalToAbsolute(LabelGeometry.GetLocalSize()));
				TestTrue(TEXT("The location's displayed area ends before the tilted stamp"), LabelRight.X < -2.f);
			}
		const FGeometry& Geometry = Row->GetCachedGeometry();
		TestTrue(TEXT("Every generated row keeps the authored card footprint"),
			Geometry.GetLocalSize().Equals(FVector2D(616.f, 170.f), 0.5f));
		const FVector2D Position = Geometry.GetAbsolutePosition();
		if (Index > 0) TestTrue(TEXT("Rows stack without overlap"), Position.Y > PreviousPosition.Y + 150.f);
		PreviousPosition = Position;
		UButton* Button = Cast<UButton>(Row->WidgetTree->FindWidget(TEXT("Button_Quest")));
		if (!TestNotNull(TEXT("Card button"), Button)) continue;
		TestTrue(TEXT("Card interaction is enabled"), Button->GetIsEnabled());
		TestTrue(TEXT("Card click is initialized"), Button->OnClicked.IsBound());
		UWidget* PaperShadow = Row->WidgetTree->FindWidget(TEXT("Shadow_QuestPaper"));
		UWidget* TagShadow = Row->WidgetTree->FindWidget(TEXT("Shadow_StatusTag"));
		UImage* Tag = Cast<UImage>(Row->WidgetTree->FindWidget(TEXT("Image_2")));
		if (TestNotNull(TEXT("Paper shadow group"), PaperShadow)
			&& TestNotNull(TEXT("Tag shadow group"), TagShadow) && TestNotNull(TEXT("Tag artwork"), Tag))
		{
			ShadowGroups.Add(PaperShadow);
			ShadowGroups.Add(TagShadow);
			UWidget* TagLayer = Tag->GetParent()->GetName() == TEXT("Group_StatusTag") ? static_cast<UWidget*>(Tag->GetParent()) : static_cast<UWidget*>(Tag);
			TestTrue(TEXT("Paper casts onto the tag while both stay above the page shadows"),
				CastChecked<UCanvasPanelSlot>(TagShadow->Slot)->GetZOrder() < CastChecked<UCanvasPanelSlot>(TagLayer->Slot)->GetZOrder()
				&& CastChecked<UCanvasPanelSlot>(TagLayer->Slot)->GetZOrder() < CastChecked<UCanvasPanelSlot>(PaperShadow->Slot)->GetZOrder()
				&& CastChecked<UCanvasPanelSlot>(PaperShadow->Slot)->GetZOrder() < CastChecked<UCanvasPanelSlot>(Button->Slot)->GetZOrder());
			for (UWidget* Group : {PaperShadow, TagShadow})
			{
				TestEqual(TEXT("Shadow container lets input through"), Group->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
				for (UWidget* Tap : CastChecked<UCanvasPanel>(Group)->GetAllChildren())
					TestEqual(TEXT("Shadow layers cannot intercept card clicks"), Tap->GetVisibility(), ESlateVisibility::HitTestInvisible);
			}
		}
		TestTrue(TEXT("Normal card art has no old half-gray tint"),
			Button->GetStyle().Normal.TintColor.GetSpecifiedColor().Equals(FLinearColor::White));
		const TCHAR* Names[] = {TEXT("Text_Title"), TEXT("Text_Location"), TEXT("Text_Summary"), TEXT("Text_Status")};
		const FString Expected[] = {Titles[Index], Locations[Index], Summaries[Index], TEXT("待派遣")};
		for (int32 TextIndex = 0; TextIndex < 4; ++TextIndex)
		{
			UTextBlock* Text = Cast<UTextBlock>(Row->WidgetTree->FindWidget(Names[TextIndex]));
			if (!TestNotNull(TEXT("All four text bindings exist"), Text)) continue;
			TestEqual(TEXT("Configured text reaches the real row"), Text->GetText().ToString(), Expected[TextIndex]);
			const FGeometry& TextGeometry = Text->GetCachedGeometry();
			TestTrue(TEXT("Each text block has a positive, visible rectangle"),
				TextGeometry.GetLocalSize().X > 10.f && TextGeometry.GetLocalSize().Y > 10.f);
			if (TextIndex < 3)
			{
				const FVector2D Local = Button->GetCachedGeometry().AbsoluteToLocal(TextGeometry.GetAbsolutePosition());
				TestTrue(TEXT("Card copy lies inside the paper body"), Local.X > 200.f && Local.Y >= 0.f
					&& Local.Y + TextGeometry.GetLocalSize().Y <= 160.5f);
			}
			else
			{
				TestTrue(TEXT("Read-only status is outside the card button"), Text->GetParent() != Button->GetContent());
				TestEqual(TEXT("Status text cannot take input"), Text->GetVisibility(), ESlateVisibility::HitTestInvisible);
			}
		}
	}
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/NotebookList");
	IFileManager::Get().MakeDirectory(*Directory, true);
	auto Capture = [&](const TCHAR* Filename)
	{
		TArray<FColor> Pixels;
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		TestTrue(TEXT("Rendered list evidence saved"),
			FFileHelper::CreateBitmap(*(Directory / Filename), 1920, 1080, Pixels.GetData()));
	};
	Capture(TEXT("ThreeCards_1920x1080.bmp"));
	TArray<FColor> WithShadows;
	Target->GameThread_GetRenderTargetResource()->ReadPixels(WithShadows);
	for (UWidget* Group : ShadowGroups) Group->SetRenderOpacity(0.f);
	Draw(); Draw();
	TArray<FColor> WithoutShadows;
	Target->GameThread_GetRenderTargetResource()->ReadPixels(WithoutShadows);
	Capture(TEXT("ThreeCards_NoShadows_1920x1080.bmp"));
	int32 DarkenedPixels = 0;
	for (int32 Index = 0; Index < FMath::Min(WithShadows.Num(), WithoutShadows.Num()); ++Index)
		if (WithShadows[Index].R + 2 < WithoutShadows[Index].R) ++DarkenedPixels;
	TestTrue(TEXT("Soft shadows visibly darken edge pixels"), DarkenedPixels > 50);
	if (Scroll->GetChildrenCount() > 0)
	{
		UQuestListItemWidget* First = CastChecked<UQuestListItemWidget>(Scroll->GetChildAt(0));
		UButton* Paper = CastChecked<UButton>(First->WidgetTree->FindWidget(TEXT("Button_Quest")));
		const FGeometry& Geometry = Paper->GetCachedGeometry();
		const FVector2D Core = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * FVector2D(0.72f, 0.32f));
		const int32 Pixel = FMath::Clamp(FMath::RoundToInt(Core.Y), 0, 1079) * 1920
			+ FMath::Clamp(FMath::RoundToInt(Core.X), 0, 1919);
		if (WithShadows.IsValidIndex(Pixel) && WithoutShadows.IsValidIndex(Pixel))
			TestTrue(TEXT("The opaque paper and its text are not tinted by the shadow"),
				FMath::Abs(int32(WithShadows[Pixel].R) - int32(WithoutShadows[Pixel].R)) <= 2
				&& FMath::Abs(int32(WithShadows[Pixel].G) - int32(WithoutShadows[Pixel].G)) <= 2);
	}
	for (UWidget* Group : ShadowGroups) Group->SetRenderOpacity(1.f);
	Draw(); Draw();
	if (Second)
	{
		UButton* Button = Cast<UButton>(Second->WidgetTree->FindWidget(TEXT("Button_Quest")));
		Button->OnClicked.Broadcast();
		TestTrue(TEXT("Card selection still reaches the notebook"), Notebook->GetSelectedQuestItem() == Second);
		Draw();
		Capture(TEXT("SelectedCard_1920x1080.bmp"));
		UWidget* Ribbon = Second->WidgetTree->FindWidget(TEXT("Image_Selected"));
		if (TestNotNull(TEXT("Selected ribbon"), Ribbon))
		{
			const FGeometry& Clip = Scroll->GetCachedGeometry();
			const FGeometry& RibbonGeometry = Ribbon->GetCachedGeometry();
			const FVector2D RibbonMin = Clip.AbsoluteToLocal(RibbonGeometry.GetAbsolutePosition());
			const FVector2D RibbonMax = Clip.AbsoluteToLocal(RibbonGeometry.LocalToAbsolute(RibbonGeometry.GetLocalSize()));
			TestTrue(TEXT("The protruding selection ribbon fits inside the scroll viewport"),
				RibbonMin.X >= 1.f && RibbonMax.X <= Clip.GetLocalSize().X - 1.f);
		}
		UWidget* Surface = Second->WidgetTree->FindWidget(TEXT("Lift_QuestSurface"));
		if (TestNotNull(TEXT("Card artwork has one lift container"), Surface))
		{
			const TSharedPtr<SButton> SlateButton = StaticCastSharedPtr<SButton>(Button->GetCachedWidget());
			if (!TestTrue(TEXT("Card uses the real Slate button"), SlateButton.IsValid())) return false;
			const FVector2D Center = Button->GetCachedGeometry().LocalToAbsolute(Button->GetCachedGeometry().GetLocalSize() * 0.5f);
			const FPointerEvent Pointer(0, Center, Center, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState());
			auto Advance = [&](int32 Frames)
			{
				for (int32 Frame = 0; Frame < Frames; ++Frame)
					Second->TakeWidget()->Tick(Second->GetCachedGeometry(), Frame / 60., 1.f / 60.f);
			};
			SlateButton->OnMouseEnter(Button->GetCachedGeometry(), Pointer);
			Advance(1);
			TestTrue(TEXT("Lift begins with a gradual first frame"), Surface->GetRenderTransform().Scale.X > 1.f
				&& Surface->GetRenderTransform().Scale.X < 1.01f);
			Advance(35);
			const FWidgetTransform Hover = Surface->GetRenderTransform();
			TestTrue(TEXT("Hover lifts and enlarges the whole paper"), Hover.Scale.X > 1.015f && Hover.Translation.Y < -2.f);
			TestTrue(TEXT("The status tag and selection ribbon travel with the paper"),
				Ribbon->GetParent() == Surface && (Second->WidgetTree->FindWidget(TEXT("Group_StatusTag"))
					? Second->WidgetTree->FindWidget(TEXT("Group_StatusTag"))->GetParent() == Surface
					: Second->WidgetTree->FindWidget(TEXT("Image_2"))->GetParent() == Surface));
			Draw(); Capture(TEXT("CardHover_1920x1080.bmp"));
			SlateButton->OnMouseButtonDown(Button->GetCachedGeometry(), Pointer); Advance(12);
			TestTrue(TEXT("Press lowers the card from its hover pose"),
				Surface->GetRenderTransform().Scale.X < Hover.Scale.X - 0.006f
				&& Surface->GetRenderTransform().Translation.Y > Hover.Translation.Y + 1.f);
			Draw(); Capture(TEXT("CardPressed_1920x1080.bmp"));
			SlateButton->OnMouseButtonUp(Button->GetCachedGeometry(), Pointer); Advance(30);
			TestTrue(TEXT("The pointer click still selects the commission"), Notebook->GetSelectedQuestItem() == Second);
			TestTrue(TEXT("Release restores the hover pose"), Surface->GetRenderTransform().Scale.X > 1.015f);
			SlateButton->OnMouseLeave(Pointer); Advance(1);
			TestTrue(TEXT("Mouse leave does not snap the paper back"), Surface->GetRenderTransform().Scale.X > 1.01f);
			Advance(60);
			TestTrue(TEXT("The paper settles back to its original transform"),
				FMath::IsNearlyEqual(Surface->GetRenderTransform().Scale.X, 1.f, 0.0001f)
				&& Surface->GetRenderTransform().Translation.IsNearlyZero(0.02f));
		}
	}
	if (Second)
	{
		UButton* TagButton = Cast<UButton>(Second->WidgetTree->FindWidget(TEXT("Button_StatusTag")));
		UWidget* TagGroup = Second->WidgetTree->FindWidget(TEXT("Group_StatusTag"));
		if (TestNotNull(TEXT("Status tag has a stable input target"), TagButton)
			&& TestNotNull(TEXT("Status text and art share a moving group"), TagGroup))
		{
			Notebook->ClearQuestSelection();
			auto Advance = [&](int32 Frames) { for (int32 I = 0; I < Frames; ++I) Second->TakeWidget()->Tick(Second->GetCachedGeometry(), I / 60., 1.f / 60.f); };
			const auto SlateTag = StaticCastSharedPtr<SButton>(TagButton->GetCachedWidget());
			auto RouteTagPointer = [&](bool bDown)
			{
				Draw();
				const FGeometry& HitGeometry = TagButton->GetCachedGeometry();
				const FVector2D Point = HitGeometry.LocalToAbsolute(HitGeometry.GetLocalSize() * 0.5f);
				FWidgetPath EventPath(HitGrid.GetBubblePath(Point, 0.f, false));
				if (!EventPath.ContainsWidget(TagButton->GetCachedWidget().Get()))
				{
					TArray<UWidget*> NamedWidgets;
					Notebook->WidgetTree->GetAllWidgets(NamedWidgets);
					for (int32 PathIndex = 0; PathIndex < EventPath.Widgets.Num(); ++PathIndex)
					{
						const FArrangedWidget& Entry = EventPath.Widgets[PathIndex];
						FString Name;
						for (UWidget* Widget : NamedWidgets)
							if (Widget->GetCachedWidget() == Entry.Widget) Name = Widget->GetName();
						AddInfo(FString::Printf(TEXT("Tag pointer blocked: %s tag=%s named=%s"), *Entry.Widget->GetTypeAsString(), *Entry.Widget->GetTag().ToString(), *Name));
					}
				}
				TestTrue(TEXT("The real pointer path reaches the status tag"), EventPath.ContainsWidget(TagButton->GetCachedWidget().Get()));
				TSet<FKey> Keys;
				if (bDown) Keys.Add(EKeys::LeftMouseButton);
				const FPointerEvent Event(0, Point, Point, Keys, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
				if (bDown) FSlateApplication::Get().RoutePointerDownEvent(EventPath, Event);
				else FSlateApplication::Get().RoutePointerUpEvent(EventPath, Event);
			};
			const FVector2D Center = TagButton->GetCachedGeometry().LocalToAbsolute(TagButton->GetCachedGeometry().GetLocalSize() * 0.5f);
			const FPointerEvent Pointer(0, Center, Center, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState());
			// Entering a child also enters its UUserWidget ancestor in a real Slate route.
			Second->TakeWidget()->OnMouseEnter(Second->GetCachedGeometry(), Pointer);
			SlateTag->OnMouseEnter(TagButton->GetCachedGeometry(), Pointer); Advance(35);
			UWidget* CardSurface = Second->WidgetTree->FindWidget(TEXT("Lift_QuestSurface"));
			TestTrue(TEXT("Hovering a status tag leaves the card resting on the page"),
				CardSurface->GetRenderTransform().Scale.Equals(FVector2D(1.f), 0.0001f)
				&& CardSurface->GetRenderTransform().Translation.IsNearlyZero(0.02f));
			const float PendingOffset = TagGroup->GetRenderTransform().Translation.X;
			TestTrue(TEXT("Locked status slides once to a small held hover pose"), PendingOffset > 2.f && PendingOffset < 3.f);
			TestTrue(TEXT("Locked status has no text popup"), TagButton->GetToolTipText().IsEmpty());
			TestEqual(TEXT("Locked status presents the hand cursor on hover"), SlateTag->OnCursorQuery(TagButton->GetCachedGeometry(), Pointer).GetCursorType(), EMouseCursor::Hand);
			RouteTagPointer(true);
			Advance(4);
			TestTrue(TEXT("Locked status presses inward by a small amount"), TagGroup->GetRenderTransform().Translation.X < PendingOffset - .5f);
			Draw(); Capture(TEXT("StatusTag_LockedPressed.bmp"));
			RouteTagPointer(false); Advance(12);
			float LastLockedPosition = TagGroup->GetRenderTransform().Translation.X;
			for (int32 I = 0; I < 45; ++I)
			{
				Advance(1);
				const float X = TagGroup->GetRenderTransform().Translation.X;
				TestTrue(TEXT("Locked release returns without spring overshoot or oscillation"), X >= LastLockedPosition - .002f && X <= 2.501f);
				LastLockedPosition = X;
			}
			TestTrue(TEXT("Locked click settles back to the held hover pose"), FMath::Abs(LastLockedPosition - 2.5f) < .02f);
			TestNull(TEXT("Status tag clicks do not open commission details"), Notebook->GetSelectedQuestItem());
			UQuestListItemWidget* PreviouslySelected = CastChecked<UQuestListItemWidget>(Scroll->GetChildAt(0));
			Notebook->SelectQuestItem(PreviouslySelected);
			RouteTagPointer(true);
			RouteTagPointer(false); Advance(12);
			TestTrue(TEXT("Unavailable Pending tag preserves the current selection"), Notebook->GetSelectedQuestItem() == PreviouslySelected);
			Notebook->ClearQuestSelection();
			SlateTag->OnMouseLeave(Pointer); Advance(60);
			UImage* PlainTag = CastChecked<UImage>(Second->WidgetTree->FindWidget(TEXT("Image_2")));
			const FSlateBrush PlainBrush = PlainTag->GetBrush();
			const FVector2D PlainSize = CastChecked<UCanvasPanelSlot>(PlainTag->Slot)->GetSize();
			const FVector2D PlainPosition = CastChecked<UCanvasPanelSlot>(PlainTag->Slot)->GetPosition();
			UTextBlock* StatusText = CastChecked<UTextBlock>(Second->WidgetTree->FindWidget(TEXT("Text_Status")));
			const FAnchorData PlainTextLayout = CastChecked<UCanvasPanelSlot>(StatusText->Slot)->GetLayout();
			UImage* AuthoredClasp = CastChecked<UImage>(Second->WidgetTree->FindWidget(TEXT("Image_StatusClasp")));
			const FSlateBrush AuthoredClaspBrush = AuthoredClasp->GetBrush();
			FQuestInfo Active = Second->GetQuestData(); Active.NotebookStage = EQuestNotebookStage::Active; Active.DispatchDay = 2;
			Second->ConfigureQuestItem(Active); Draw(); Draw();
			TestTrue(TEXT("Reusing the locked row as active removes the unlock hint"), TagButton->GetToolTipText().IsEmpty());
			UImage* Stamp = CastChecked<UImage>(Second->WidgetTree->FindWidget(TEXT("Image_StatusStamp")));
			UTextBlock* StampDate = CastChecked<UTextBlock>(Second->WidgetTree->FindWidget(TEXT("Text_StampDate")));
			UWidget* StampGroup = Second->WidgetTree->FindWidget(TEXT("Group_StatusStamp"));
			TestTrue(TEXT("Active uses the red stamp"), Stamp->GetBrush().GetResourceObject()->GetName().Contains(TEXT("StampActive")));
			TestEqual(TEXT("Active records dispatch day rather than remaining days"), StampDate->GetText().ToString(), FString(TEXT("第 2 天派遣")));
			TestEqual(TEXT("The whole stamp and date tilt together"), StampGroup->GetRenderTransform().Angle, -6.f);
			const auto* StampDateSlot = CastChecked<UCanvasPanelSlot>(StampDate->Slot);
			const auto* StampImageSlot = CastChecked<UCanvasPanelSlot>(Stamp->Slot);
			TestTrue(TEXT("The enlarged stamp gives its date readable space"), StampImageSlot->GetSize().X >= 120.f && StampDate->GetFont().Size >= 12);
			TestTrue(TEXT("The date clears the printed divider and fits above the bottom border"),
				StampDateSlot->GetPosition().Y > StampImageSlot->GetSize().Y * .57f + 2.f
				&& StampDateSlot->GetSize().Y >= StampDate->GetDesiredSize().Y
				&& StampDateSlot->GetPosition().Y + StampDate->GetDesiredSize().Y < StampImageSlot->GetSize().Y - 2.f);
			UImage* Tag = CastChecked<UImage>(Second->WidgetTree->FindWidget(TEXT("Image_2")));
			TestTrue(TEXT("Both statuses share exactly the same paper artwork"), Tag->GetBrush().GetResourceObject() == PlainBrush.GetResourceObject());
			const UCanvasPanelSlot* ActiveTagSlot = CastChecked<UCanvasPanelSlot>(Tag->Slot);
			TestTrue(TEXT("Adding the clasp preserves the paper size and position"), ActiveTagSlot->GetSize().Equals(PlainSize) && ActiveTagSlot->GetPosition().Equals(PlainPosition));
			const UCanvasPanelSlot* ActiveTextSlot = CastChecked<UCanvasPanelSlot>(StatusText->Slot);
			TestTrue(TEXT("Adding the clasp preserves text layout"), ActiveTextSlot->GetPosition().Equals(PlainTextLayout.Offsets.GetTopLeft())
				&& ActiveTextSlot->GetSize().Equals(FVector2D(PlainTextLayout.Offsets.Right, PlainTextLayout.Offsets.Bottom)));
			UImage* Clasp = Cast<UImage>(Second->WidgetTree->FindWidget(TEXT("Image_StatusClasp")));
			if (!TestNotNull(TEXT("Active tag adds a separate metal decoration"), Clasp)) return false;
			TestTrue(TEXT("The decoration retains the user's current authored texture"), Clasp->GetBrush().GetResourceObject() == AuthoredClaspBrush.GetResourceObject());
			UWidget* UpdatedTagShadow = Second->WidgetTree->FindWidget(TEXT("Shadow_StatusTag"));
			const UCanvasPanelSlot* UpdatedShadowSlot = CastChecked<UCanvasPanelSlot>(UpdatedTagShadow->Slot);
			TestTrue(TEXT("The paper shadow follows the current authored paper size and offset"),
				UpdatedShadowSlot->GetSize().Equals(PlainSize)
				&& UpdatedShadowSlot->GetPosition().Equals(CastChecked<UCanvasPanelSlot>(TagGroup->Slot)->GetPosition() + PlainPosition));
			UCanvasPanelSlot* EditableClaspSlot = CastChecked<UCanvasPanelSlot>(Clasp->Slot);
			const FAnchorData OriginalClaspLayout = EditableClaspSlot->GetLayout();
			const FVector2D EditedPosition = EditableClaspSlot->GetPosition() + FVector2D(7.f, -3.f);
			const FVector2D EditedSize = EditableClaspSlot->GetSize() * 1.1f;
			EditableClaspSlot->SetPosition(EditedPosition); EditableClaspSlot->SetSize(EditedSize);
			Second->ConfigureQuestItem(Active);
			TestTrue(TEXT("Configuring a row preserves the edited decoration position and size"),
				EditableClaspSlot->GetPosition().Equals(EditedPosition) && EditableClaspSlot->GetSize().Equals(EditedSize));
			EditableClaspSlot->SetLayout(OriginalClaspLayout);
			Second->TakeWidget()->OnMouseEnter(Second->GetCachedGeometry(), Pointer);
			SlateTag->OnMouseEnter(TagButton->GetCachedGeometry(), Pointer); Advance(35);
			TestTrue(TEXT("Active tag hover also leaves the card resting"),
				CardSurface->GetRenderTransform().Scale.Equals(FVector2D(1.f), 0.0001f));
			const float HoverX = TagGroup->GetRenderTransform().Translation.X;
			TestTrue(TEXT("Active tag slides farther than the unavailable tag"), HoverX > PendingOffset + 3.f);
			Draw(); Capture(TEXT("StatusTag_ActiveHover.bmp"));
			Notebook->SelectQuestItem(PreviouslySelected);
			RouteTagPointer(true); Advance(4);
			Draw(); Capture(TEXT("StatusTag_ActivePull.bmp"));
			const FGeometry& ClaspGeometry = Clasp->GetCachedGeometry();
			const FGeometry& ScrollGeometry = Scroll->GetCachedGeometry();
			const FVector2D ClaspRight = ScrollGeometry.AbsoluteToLocal(ClaspGeometry.LocalToAbsolute(ClaspGeometry.GetLocalSize()));
			TestTrue(FString::Printf(TEXT("The authored clasp and spring extension fit inside the viewport (right %.2f / %.2f)"), ClaspRight.X, ScrollGeometry.GetLocalSize().X),
				ClaspRight.X + 6.f < ScrollGeometry.GetLocalSize().X);
			const FGeometry& TagHitGeometry = TagButton->GetCachedGeometry();
			const FVector2D ClaspHitMin = TagHitGeometry.AbsoluteToLocal(ClaspGeometry.GetAbsolutePosition());
			const FVector2D ClaspHitMax = TagHitGeometry.AbsoluteToLocal(ClaspGeometry.LocalToAbsolute(ClaspGeometry.GetLocalSize()));
			TestTrue(TEXT("The fixed input target covers the changed clasp during its outward motion"),
				ClaspHitMin.X >= 0.f && ClaspHitMin.Y >= 0.f && ClaspHitMax.X <= TagHitGeometry.GetLocalSize().X && ClaspHitMax.Y <= TagHitGeometry.GetLocalSize().Y);
			TestTrue(TEXT("The pull animation preserves authored decoration layout"),
				EditableClaspSlot->GetPosition().Equals(OriginalClaspLayout.Offsets.GetTopLeft()));
			RouteTagPointer(false);
			float MaxPull = 0.f, MinPull = 0.f;
            TestNotNull(TEXT("Real active tag pointer opens dossier"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
            Draw(); Capture(TEXT("NotebookTag_OpenInProgress.bmp"));
            Notebook->CloseQuestDispatchPage();
			for (int32 I = 0; I < 60; ++I)
			{
				Advance(1);
				const float Offset = TagGroup->GetRenderTransform().Translation.X - HoverX;
				MaxPull = FMath::Max(MaxPull, Offset); MinPull = FMath::Min(MinPull, Offset);
			}
			TestTrue(TEXT("Active click pulls outward then rebounds past the rest pose"), MaxPull > 2.f && MinPull < -0.1f);
			TestTrue(TEXT("The spring settles without leaving an offset"), FMath::Abs(TagGroup->GetRenderTransform().Translation.X - HoverX) < 0.1f);
			TestTrue(TEXT("Clicking another commission's active tag selects its owning commission"), Notebook->GetSelectedQuestItem() == Second && Second->IsQuestSelected());
			TestFalse(TEXT("Tag selection removes the previous commission selection"), PreviouslySelected->IsQuestSelected());
			RouteTagPointer(true);
			RouteTagPointer(false); Advance(60);
			TestTrue(TEXT("Clicking the selected commission's tag keeps it selected"), Notebook->GetSelectedQuestItem() == Second && Second->IsQuestSelected());
            Notebook->CloseQuestDispatchPage();
			SlateTag->OnMouseLeave(Pointer); Advance(90);
			TestTrue(TEXT("Leaving returns the status label smoothly to its authored position"), TagGroup->GetRenderTransform().Translation.IsNearlyZero(0.02f));
			UButton* PaperButton = CastChecked<UButton>(Second->WidgetTree->FindWidget(TEXT("Button_Quest")));
			const auto SlatePaper = StaticCastSharedPtr<SButton>(PaperButton->GetCachedWidget());
			SlatePaper->OnMouseEnter(PaperButton->GetCachedGeometry(), Pointer); Advance(35);
			TestTrue(TEXT("Moving from the tag back to the paper restores the original card lift"),
				CardSurface->GetRenderTransform().Scale.X > 1.015f);
			SlatePaper->OnMouseLeave(Pointer); Advance(90);
			TestTrue(TEXT("Leaving the paper does not retain ancestor hover lift"),
				CardSurface->GetRenderTransform().Scale.Equals(FVector2D(1.f), 0.0001f));
			FQuestInfo Completed = Active; Completed.NotebookStage = EQuestNotebookStage::Completed; Completed.CompletedDay = 4;
			Second->ConfigureQuestItem(Completed); Draw(); Draw();
			TestTrue(TEXT("Completed uses the green stamp"), Stamp->GetBrush().GetResourceObject()->GetName().Contains(TEXT("StampCompleted")));
			TestEqual(TEXT("Completed records the completion day"), StampDate->GetText().ToString(), FString(TEXT("第 4 天完成")));
			TestTrue(TEXT("Completed status exposes its input target"), TagButton->GetVisibility() == ESlateVisibility::Visible);
			TestTrue(TEXT("Completed status displays the clickable metal decoration"), Clasp->GetVisibility() == ESlateVisibility::HitTestInvisible);
			TestTrue(TEXT("Completed keeps the user's authored decoration texture"), Clasp->GetBrush().GetResourceObject() == AuthoredClaspBrush.GetResourceObject());
			Notebook->SelectQuestItem(PreviouslySelected);
			SlateTag->OnMouseEnter(TagButton->GetCachedGeometry(), Pointer); Advance(35);
			const float CompletedHover = TagGroup->GetRenderTransform().Translation.X;
			TestTrue(TEXT("Completed status uses the interactive hover slide"), CompletedHover > PendingOffset + 3.f);
			Draw();
			const FGeometry& CompletedHit = TagButton->GetCachedGeometry();
			const FGeometry& CompletedClasp = Clasp->GetCachedGeometry();
			const FVector2D CompletedClaspMax = CompletedHit.AbsoluteToLocal(CompletedClasp.LocalToAbsolute(CompletedClasp.GetLocalSize()));
			TestTrue(TEXT("Completed input covers its visible decoration"), CompletedClaspMax.X <= CompletedHit.GetLocalSize().X && CompletedClaspMax.Y <= CompletedHit.GetLocalSize().Y);
			RouteTagPointer(true); Advance(4);
			RouteTagPointer(false); Advance(60);
			TestTrue(TEXT("Completed tag clicks switch selection to their owning commission"), Notebook->GetSelectedQuestItem() == Second && !PreviouslySelected->IsQuestSelected());
            TestNotNull(TEXT("Real completed tag pointer opens dossier"),Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
            Draw(); Capture(TEXT("NotebookTag_OpenCompleted.bmp"));
            Notebook->CloseQuestDispatchPage();
			TestTrue(TEXT("Completed click feedback settles back to the hover pose"), FMath::Abs(TagGroup->GetRenderTransform().Translation.X - CompletedHover) < 0.1f);
			Draw(); Capture(TEXT("StatusTag_CompletedSelected.bmp"));
			SlateTag->OnMouseLeave(Pointer); Advance(90);
			Active.NotebookStage = EQuestNotebookStage::Pending; Second->ConfigureQuestItem(Active);
			TestTrue(TEXT("Pending uses the gray stamp"), Stamp->GetBrush().GetResourceObject()->GetName().Contains(TEXT("StampPending")));
			TestTrue(TEXT("Pending clears the previous date"), StampDate->GetText().IsEmpty() && StampDate->GetVisibility() == ESlateVisibility::Collapsed);
			TestFalse(TEXT("Reusing a row for pending restores plain paper"), Tag->GetBrush().GetResourceObject()->GetName().Contains(TEXT("StatusTab_Active")));
			TestTrue(TEXT("Pending does not display the metal decoration"), Clasp->GetVisibility() == ESlateVisibility::Collapsed);
		}
	}
	for (int32 Index = 3; Index < 6; ++Index)
	{
		FQuestInfo Extra = Records[Index % 3];
		Extra.QuestID = FName(*FString::Printf(TEXT("Preview.List.%d"), Index));
		Records.Add(Extra);
	}
	Notebook->BuildQuestList(Records);
	Draw(); Draw();
	TestTrue(TEXT("More cards produce a scrollable list"), Scroll->GetScrollOffsetOfEnd() > 400.f);
	Scroll->SetScrollOffset(Scroll->GetScrollOffsetOfEnd());
	Draw(); Draw();
	TestTrue(TEXT("The last generated card can be scrolled into view"), Scroll->GetScrollOffset() > 400.f);
	Capture(TEXT("ScrolledCards_1920x1080.bmp"));
	Window->SetContent(SNullWidget::NullWidget);
	Notebook->RemoveFromParent();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookStampSamplingTest,
	"Dispatch.Widget.Notebook.CommissionList.StampSampling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNotebookStampSamplingTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Name : {TEXT("T_NotebookQuest_StampPending"), TEXT("T_NotebookQuest_StampActive"), TEXT("T_NotebookQuest_StampCompleted")})
	{
		const FString Path = FString(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/")) + Name;
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
		if (!TestNotNull(Name, Texture)) continue;
		FAssetCompilingManager::Get().FinishAllCompilation();
		TestEqual(FString(Name) + TEXT(" uses trilinear sampling"), Texture->Filter, TF_Trilinear);
		TestTrue(FString(Name) + TEXT(" has a real downsampling mip chain"), Texture->GetNumMips() > 1);
	}
	return true;
}

#endif
