#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Widget/InventorySlotWidget.h"
#include "Widget/LetterWidgetBase.h"
#include "Widget/PlayerNotebookWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Quest/LetterDefinition.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"

namespace InventoryWidgetTests
{
void SetWidgetBinding(UObject* Owner, const FName PropertyName, UObject* Widget)
{
	if (FObjectPropertyBase* Property =
		FindFProperty<FObjectPropertyBase>(Owner->GetClass(), PropertyName))
	{
		Property->SetObjectPropertyValue_InContainer(Owner, Widget);
	}
}

void InvokeNoParamFunction(UObject* Object, const FName FunctionName)
{
	if (UFunction* Function = Object ? Object->FindFunction(FunctionName) : nullptr)
	{
		Object->ProcessEvent(Function, nullptr);
	}
}

FDispatchItemInfo MakeKeyItem(UObject* TextureOuter, const int32 Count)
{
	FDispatchItemInfo Item;
	Item.ItemID = TEXT("Item.OldKey");
	Item.ItemName = FText::FromString(TEXT("Old Key"));
	Item.Description = FText::FromString(TEXT("A badly worn brass key."));
	Item.Icon = NewObject<UTexture2D>(TextureOuter);
	Item.Count = Count;
	Item.MaxStack = 99;
	return Item;
}

FDispatchItemInfo MakeIndexedItem(const int32 Index)
{
	FDispatchItemInfo Item;
	Item.ItemID = FName(*FString::Printf(TEXT("Item.%d"), Index));
	Item.ItemName = FText::AsNumber(Index);
	Item.Count = 1;
	return Item;
}

USizeBox* GetInventorySlotContainer(UWrapBox* Grid, const int32 Index)
{
	return Grid ? Cast<USizeBox>(Grid->GetChildAt(Index)) : nullptr;
}

UInventorySlotWidget* GetInventorySlot(UWrapBox* Grid, const int32 Index)
{
	const USizeBox* Container = GetInventorySlotContainer(Grid, Index);
	return Container ? Cast<UInventorySlotWidget>(Container->GetContent()) : nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryBlueprintClickIntegrationTest,
	"Dispatch.Widget.Inventory.Blueprint.ClickIntegration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryBlueprintClickIntegrationTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UClass* NotebookClass = LoadClass<UPlayerNotebookWidget>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	UClass* SlotClass = LoadClass<UInventorySlotWidget>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/WBP_InventorySlot.WBP_InventorySlot_C"));
	UPlayerNotebookWidget* Notebook = TestWorld && NotebookClass
		? CreateWidget<UPlayerNotebookWidget>(TestWorld, NotebookClass)
		: nullptr;
	TestNotNull(TEXT("Notebook Blueprint class loads"), NotebookClass);
	TestNotNull(TEXT("Inventory slot Blueprint class loads"), SlotClass);
	TestNotNull(TEXT("Notebook Blueprint widget is created"), Notebook);
	if (!Notebook || !SlotClass || !Notebook->WidgetTree)
	{
		return false;
	}

	UWrapBox* Grid = Cast<UWrapBox>(
		Notebook->WidgetTree->FindWidget(TEXT("WrapBox_BagItems")));
	UTextBlock* Description = Cast<UTextBlock>(
		Notebook->WidgetTree->FindWidget(TEXT("Text_DetailDescription")));
	TestNotNull(TEXT("Notebook Blueprint exposes inventory grid"), Grid);
	TestNotNull(TEXT("Notebook Blueprint exposes detail description"), Description);
	if (!Grid || !Description)
	{
		return false;
	}

	Notebook->InventorySlotClass = SlotClass;
	Notebook->BuildInventoryGrid({InventoryWidgetTests::MakeKeyItem(Notebook, 1)});
	UInventorySlotWidget* FirstSlot = InventoryWidgetTests::GetInventorySlot(Grid, 0);
	UButton* HitArea = FirstSlot && FirstSlot->WidgetTree
		? Cast<UButton>(FirstSlot->WidgetTree->FindWidget(TEXT("Button_HitArea")))
		: nullptr;
	UImage* SelectionFrame = FirstSlot && FirstSlot->WidgetTree
		? Cast<UImage>(FirstSlot->WidgetTree->FindWidget(TEXT("Image_45")))
		: nullptr;
	TestNotNull(TEXT("Slot Blueprint exposes click hit area"), HitArea);
	TestNotNull(TEXT("Slot Blueprint exposes selection frame"), SelectionFrame);
	if (!FirstSlot || !HitArea || !SelectionFrame)
	{
		return false;
	}

	TestEqual(
		TEXT("Selection frame starts collapsed in the real Blueprint"),
		SelectionFrame->GetVisibility(),
		ESlateVisibility::Collapsed);
	HitArea->OnClicked.Broadcast();
	TestTrue(
		TEXT("Real Blueprint click selects the generated slot"),
		FirstSlot->IsInventorySelected());
	TestEqual(
		TEXT("Real Blueprint click reveals the selection frame"),
		SelectionFrame->GetVisibility(),
		ESlateVisibility::HitTestInvisible);
	TestEqual(
		TEXT("Real Blueprint click populates right-page description"),
		Description->GetText().ToString(),
		FString(TEXT("A badly worn brass key.")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventorySlotStateTest,
	"Dispatch.Widget.Inventory.Slot.State",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventorySlotStateTest::RunTest(const FString& Parameters)
{
	UInventorySlotWidget* Slot = NewObject<UInventorySlotWidget>();
	TestNotNull(TEXT("Inventory slot can be created"), Slot);
	if (!Slot)
	{
		return false;
	}

	UImage* Icon = NewObject<UImage>(Slot);
	UImage* SelectionFrame = NewObject<UImage>(Slot);
	UTextBlock* Count = NewObject<UTextBlock>(Slot);
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("Image_Icon"), Icon);
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("Image_45"), SelectionFrame);
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("Text_Count"), Count);
	Slot->SetInventorySelected(false);
	TestFalse(TEXT("Inventory slot starts unselected"), Slot->IsInventorySelected());
	TestEqual(
		TEXT("Selection frame starts collapsed"),
		SelectionFrame->GetVisibility(),
		ESlateVisibility::Collapsed);

	FDispatchItemInfo Key = InventoryWidgetTests::MakeKeyItem(Slot, 3);
	Slot->ConfigureItem(Key);

	TestTrue(TEXT("Configured slot contains an item"), Slot->HasItem());
	TestEqual(TEXT("Configured slot stores item ID"), Slot->GetItemInfo().ItemID, Key.ItemID);
	TestEqual(
		TEXT("Configured slot displays stack count"),
		Count->GetText().ToString(),
		FString(TEXT("3")));
	TestEqual(
		TEXT("Stack count is visible above one"),
		Count->GetVisibility(),
		ESlateVisibility::HitTestInvisible);
	TestEqual(
		TEXT("Configured icon uses item texture"),
		Icon->GetBrush().GetResourceObject(),
		static_cast<UObject*>(Key.Icon));
	Slot->SetInventorySelected(true);
	TestTrue(TEXT("Occupied slot can be selected"), Slot->IsInventorySelected());
	TestEqual(
		TEXT("Selected slot reveals its frame"),
		SelectionFrame->GetVisibility(),
		ESlateVisibility::HitTestInvisible);

	Key.Count = 1;
	Slot->ConfigureItem(Key);
	TestEqual(
		TEXT("Single-item count is hidden"),
		Count->GetVisibility(),
		ESlateVisibility::Hidden);

	Slot->ClearItem();
	TestFalse(TEXT("Cleared slot is empty"), Slot->HasItem());
	TestFalse(TEXT("Cleared slot is unselected"), Slot->IsInventorySelected());
	TestTrue(TEXT("Cleared slot resets item ID"), Slot->GetItemInfo().ItemID.IsNone());
	TestEqual(
		TEXT("Cleared icon is collapsed"),
		Icon->GetVisibility(),
		ESlateVisibility::Collapsed);
	TestNull(TEXT("Cleared icon removes its old brush"), Icon->GetBrush().GetResourceObject());
	TestEqual(
		TEXT("Cleared count is hidden"),
		Count->GetVisibility(),
		ESlateVisibility::Hidden);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventorySlotCodeOwnedLayoutTest,
	"Dispatch.Widget.Inventory.Slot.CodeOwnedLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventorySlotCodeOwnedLayoutTest::RunTest(const FString& Parameters)
{
	UInventorySlotWidget* Slot = NewObject<UInventorySlotWidget>();
	USizeBox* RootSize = Slot ? NewObject<USizeBox>(Slot) : nullptr;
	UCanvasPanel* Canvas = Slot ? NewObject<UCanvasPanel>(Slot) : nullptr;
	UImage* Background = Slot ? NewObject<UImage>(Slot) : nullptr;
	UImage* Icon = Slot ? NewObject<UImage>(Slot) : nullptr;
	UButton* HitArea = Slot ? NewObject<UButton>(Slot) : nullptr;
	if (!Slot || !RootSize || !Canvas || !Background || !Icon || !HitArea)
	{
		return false;
	}

	UCanvasPanelSlot* BackgroundSlot = Canvas->AddChildToCanvas(Background);
	UCanvasPanelSlot* IconSlot = Canvas->AddChildToCanvas(Icon);
	UCanvasPanelSlot* HitAreaSlot = Canvas->AddChildToCanvas(HitArea);
	BackgroundSlot->SetAnchors(FAnchors(0.1f, 0.2f, 0.3f, 0.4f));
	BackgroundSlot->SetOffsets(FMargin(1.0f, 2.0f, 3.0f, 4.0f));
	IconSlot->SetAnchors(FAnchors(0.2f, 0.3f, 0.4f, 0.5f));
	IconSlot->SetOffsets(FMargin(5.0f, 6.0f, 7.0f, 8.0f));
	HitAreaSlot->SetAnchors(FAnchors(0.3f, 0.4f, 0.5f, 0.6f));
	HitAreaSlot->SetOffsets(FMargin(9.0f, 10.0f, 11.0f, 12.0f));
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("SizeBox_33"), RootSize);
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("Image_SlotBg"), Background);
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("Image_Icon"), Icon);
	InventoryWidgetTests::SetWidgetBinding(Slot, TEXT("Button_HitArea"), HitArea);

	Slot->ApplyCodeOwnedLayout(FVector2D(142.0f, 129.0f));

	TestEqual(TEXT("Internal slot root preserves blueprint width"), RootSize->GetWidthOverride(), 107.0f);
	TestEqual(TEXT("Internal slot root preserves blueprint height"), RootSize->GetHeightOverride(), 97.0f);
	TestEqual(
		TEXT("Whole slot scales uniformly on X"),
		Slot->GetRenderTransform().Scale.X,
		142.0 / 107.0);
	TestEqual(
		TEXT("Whole slot scales uniformly on Y"),
		Slot->GetRenderTransform().Scale.Y,
		142.0 / 107.0);
	TestEqual(
		TEXT("Whole slot scales from its top-left corner"),
		Slot->GetRenderTransformPivot(),
		FVector2D::ZeroVector);
	TestEqual(TEXT("Background anchors are not distorted"), BackgroundSlot->GetAnchors(), FAnchors(0.1f, 0.2f, 0.3f, 0.4f));
	TestEqual(TEXT("Background offsets are not distorted"), BackgroundSlot->GetOffsets(), FMargin(1.0f, 2.0f, 3.0f, 4.0f));
	TestEqual(TEXT("Hit area anchors are not distorted"), HitAreaSlot->GetAnchors(), FAnchors(0.3f, 0.4f, 0.5f, 0.6f));
	TestEqual(TEXT("Hit area offsets are not distorted"), HitAreaSlot->GetOffsets(), FMargin(9.0f, 10.0f, 11.0f, 12.0f));
	TestEqual(TEXT("Icon anchors are not distorted"), IconSlot->GetAnchors(), FAnchors(0.2f, 0.3f, 0.4f, 0.5f));
	TestEqual(TEXT("Icon offsets are not distorted"), IconSlot->GetOffsets(), FMargin(5.0f, 6.0f, 7.0f, 8.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventorySlotClickTest,
	"Dispatch.Widget.Inventory.Slot.Click",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventorySlotClickTest::RunTest(const FString& Parameters)
{
	UInventorySlotWidget* Slot = NewObject<UInventorySlotWidget>();
	TestNotNull(TEXT("Inventory slot can be created"), Slot);
	if (!Slot)
	{
		return false;
	}

	int32 SelectionRequestCount = 0;
	Slot->OnSelected.AddLambda(
		[&SelectionRequestCount](UInventorySlotWidget*)
		{
			++SelectionRequestCount;
		});

	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleClicked"));
	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleHovered"));
	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleUnhovered"));
	TestEqual(TEXT("Empty slot click does not request selection"), SelectionRequestCount, 0);

	Slot->ConfigureItem(InventoryWidgetTests::MakeKeyItem(Slot, 1));
	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleHovered"));
	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleUnhovered"));
	TestEqual(TEXT("Hover never requests selection"), SelectionRequestCount, 0);
	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleClicked"));
	TestEqual(TEXT("Occupied slot click requests selection"), SelectionRequestCount, 1);

	Slot->ClearItem();
	InventoryWidgetTests::InvokeNoParamFunction(Slot, TEXT("HandleClicked"));
	TestEqual(TEXT("Cleared slot stops requesting selection"), SelectionRequestCount, 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryGridBuildTest,
	"Dispatch.Widget.Inventory.Grid.Build",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryGridBuildTest::RunTest(const FString& Parameters)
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
	UWrapBox* Grid = Notebook ? NewObject<UWrapBox>(Notebook) : nullptr;
	TestNotNull(TEXT("Notebook can be created"), Notebook);
	TestNotNull(TEXT("Inventory grid can be created"), Grid);
	if (!Notebook || !Grid)
	{
		return false;
	}

	InventoryWidgetTests::SetWidgetBinding(Notebook, TEXT("WrapBox_BagItems"), Grid);
	Notebook->InventorySlotClass = UInventorySlotWidget::StaticClass();

	const FDispatchItemInfo FirstItem = InventoryWidgetTests::MakeIndexedItem(0);
	const FDispatchItemInfo SecondItem = InventoryWidgetTests::MakeIndexedItem(1);
	Notebook->BuildInventoryGrid({FirstItem, SecondItem});

	TestEqual(TEXT("Grid always creates one page"), Grid->GetChildrenCount(), 16);
	TestTrue(TEXT("Grid uses an explicit four-column wrap width"), Grid->UseExplicitWrapSize());
	TestEqual(TEXT("Grid wrap width fills the enlarged area"), Grid->GetWrapSize(), 576.0f);
	USizeBox* FirstContainer = InventoryWidgetTests::GetInventorySlotContainer(Grid, 0);
	TestNotNull(TEXT("Generated slot has a code-owned size container"), FirstContainer);
	if (FirstContainer)
	{
		TestEqual(TEXT("Generated slot width is fixed"), FirstContainer->GetWidthOverride(), 142.0f);
		TestEqual(TEXT("Generated slot height is fixed"), FirstContainer->GetHeightOverride(), 129.0f);
		const UWrapBoxSlot* WrapSlot = Cast<UWrapBoxSlot>(FirstContainer->Slot);
		TestNotNull(TEXT("Generated container has a wrap slot"), WrapSlot);
		if (WrapSlot)
		{
			TestEqual(TEXT("Generated slot uses one-pixel padding"), WrapSlot->GetPadding(), FMargin(1.0f));
		}
	}
	UInventorySlotWidget* FirstSlot = InventoryWidgetTests::GetInventorySlot(Grid, 0);
	UInventorySlotWidget* SecondSlot = InventoryWidgetTests::GetInventorySlot(Grid, 1);
	UInventorySlotWidget* FirstEmptySlot = InventoryWidgetTests::GetInventorySlot(Grid, 2);
	TestNotNull(TEXT("First child is an inventory slot"), FirstSlot);
	TestNotNull(TEXT("Second child is an inventory slot"), SecondSlot);
	TestNotNull(TEXT("Third child is an inventory slot"), FirstEmptySlot);
	if (!FirstSlot || !SecondSlot || !FirstEmptySlot)
	{
		return false;
	}

	TestEqual(TEXT("First slot preserves array order"), FirstSlot->GetItemInfo().ItemID, FirstItem.ItemID);
	TestEqual(TEXT("Second slot preserves array order"), SecondSlot->GetItemInfo().ItemID, SecondItem.ItemID);
	TestFalse(TEXT("Remaining slot is empty"), FirstEmptySlot->HasItem());

	TArray<FDispatchItemInfo> OverflowItems;
	for (int32 Index = 0; Index < 18; ++Index)
	{
		OverflowItems.Add(InventoryWidgetTests::MakeIndexedItem(Index));
	}
	Notebook->BuildInventoryGrid(OverflowItems);

	TestEqual(TEXT("Overflow keeps one page"), Grid->GetChildrenCount(), 16);
	UInventorySlotWidget* LastVisibleSlot =
		InventoryWidgetTests::GetInventorySlot(Grid, 15);
	TestNotNull(TEXT("Last visible child is an inventory slot"), LastVisibleSlot);
	if (LastVisibleSlot)
	{
		TestEqual(
			TEXT("Last visible slot uses inventory index fifteen"),
			LastVisibleSlot->GetItemInfo().ItemID,
			FName(TEXT("Item.15")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryGridEmptyRebuildTest,
	"Dispatch.Widget.Inventory.Grid.EmptyRebuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryGridEmptyRebuildTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UPlayerNotebookWidget* Notebook = TestWorld
		? CreateWidget<UPlayerNotebookWidget>(TestWorld, UPlayerNotebookWidget::StaticClass())
		: nullptr;
	UWrapBox* Grid = Notebook ? NewObject<UWrapBox>(Notebook) : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	TestNotNull(TEXT("Notebook can be created"), Notebook);
	TestNotNull(TEXT("Inventory grid can be created"), Grid);
	if (!TestWorld || !Notebook || !Grid)
	{
		return false;
	}

	InventoryWidgetTests::SetWidgetBinding(Notebook, TEXT("WrapBox_BagItems"), Grid);
	Notebook->InventorySlotClass = UInventorySlotWidget::StaticClass();
	Notebook->BuildInventoryGrid({InventoryWidgetTests::MakeIndexedItem(0)});
	Notebook->RebuildInventoryGrid();

	TestEqual(TEXT("Missing owner still creates one empty page"), Grid->GetChildrenCount(), 16);
	for (int32 Index = 0; Index < Grid->GetChildrenCount(); ++Index)
	{
		const UInventorySlotWidget* Slot =
			InventoryWidgetTests::GetInventorySlot(Grid, Index);
		TestTrue(
			*FString::Printf(TEXT("Slot %d exists"), Index),
			Slot != nullptr);
		TestFalse(
			*FString::Printf(TEXT("Slot %d is empty"), Index),
			Slot && Slot->HasItem());
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryPreviewPresentationTest,
	"Dispatch.Widget.Inventory.Preview.Presentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryPreviewPresentationTest::RunTest(const FString& Parameters)
{
	UPlayerNotebookWidget* Notebook = NewObject<UPlayerNotebookWidget>();
	UTextBlock* Name = Notebook ? NewObject<UTextBlock>(Notebook) : nullptr;
	UTextBlock* Description = Notebook ? NewObject<UTextBlock>(Notebook) : nullptr;
	UImage* PreviewImage = Notebook ? NewObject<UImage>(Notebook) : nullptr;
	UCanvasPanel* DetailPanel = Notebook ? NewObject<UCanvasPanel>(Notebook) : nullptr;
	TestNotNull(TEXT("Notebook can be created"), Notebook);
	TestNotNull(TEXT("Preview name can be created"), Name);
	TestNotNull(TEXT("Preview description can be created"), Description);
	TestNotNull(TEXT("Preview image can be created"), PreviewImage);
	TestNotNull(TEXT("Preview detail panel can be created"), DetailPanel);
	if (!Notebook || !Name || !Description || !PreviewImage || !DetailPanel)
	{
		return false;
	}

	InventoryWidgetTests::SetWidgetBinding(Notebook, TEXT("DetailPanel"), DetailPanel);
	InventoryWidgetTests::SetWidgetBinding(Notebook, TEXT("Text_DetailName"), Name);
	InventoryWidgetTests::SetWidgetBinding(
		Notebook,
		TEXT("Text_DetailDescription"),
		Description);
	InventoryWidgetTests::SetWidgetBinding(
		Notebook,
		TEXT("Image_DetailIcon"),
		PreviewImage);

	Notebook->ClearInventoryItemPreview();
	TestEqual(
		TEXT("Detail panel starts collapsed without a selection"),
		DetailPanel->GetVisibility(),
		ESlateVisibility::Collapsed);

	const FDispatchItemInfo Key = InventoryWidgetTests::MakeKeyItem(Notebook, 1);
	Notebook->ShowInventoryItemPreview(Key);
	TestEqual(
		TEXT("The visible detail panel leaves child actions clickable"),
		DetailPanel->GetVisibility(),
		ESlateVisibility::SelfHitTestInvisible);

	TestEqual(
		TEXT("Preview shows item name"),
		Name->GetText().ToString(),
		FString(TEXT("Old Key")));
	TestEqual(
		TEXT("Preview shows item description"),
		Description->GetText().ToString(),
		FString(TEXT("A badly worn brass key.")));
	TestEqual(
		TEXT("Preview image is visible"),
		PreviewImage->GetVisibility(),
		ESlateVisibility::HitTestInvisible);
	TestEqual(
		TEXT("Preview uses item icon"),
		PreviewImage->GetBrush().GetResourceObject(),
		static_cast<UObject*>(Key.Icon));

	Notebook->ClearInventoryItemPreview();
	TestEqual(
		TEXT("Clearing selection collapses the detail panel"),
		DetailPanel->GetVisibility(),
		ESlateVisibility::Collapsed);
	TestTrue(TEXT("Cleared preview has empty name"), Name->GetText().IsEmpty());
	TestTrue(
		TEXT("Cleared preview has empty description"),
		Description->GetText().IsEmpty());
	TestEqual(
		TEXT("Cleared preview image is collapsed"),
		PreviewImage->GetVisibility(),
		ESlateVisibility::Collapsed);
	TestNull(
		TEXT("Cleared preview removes its old brush"),
		PreviewImage->GetBrush().GetResourceObject());

	FDispatchItemInfo Letter;
	Letter.ItemID = TEXT("Item.Letter");
	Letter.ItemName = FText::FromString(TEXT("Sealed Letter"));
	Letter.Description = FText::FromString(TEXT("The seal is unbroken."));
	Letter.Icon = nullptr;
	Notebook->ShowInventoryItemPreview(Letter);
	TestEqual(
		TEXT("Iconless item still shows its name"),
		Name->GetText().ToString(),
		FString(TEXT("Sealed Letter")));
	TestEqual(
		TEXT("Iconless item still shows its description"),
		Description->GetText().ToString(),
		FString(TEXT("The seal is unbroken.")));
	TestEqual(
		TEXT("Iconless item keeps preview image collapsed"),
		PreviewImage->GetVisibility(),
		ESlateVisibility::Collapsed);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryLetterActionPresentationTest,
	"Dispatch.Widget.Inventory.Preview.LetterAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryLetterActionPresentationTest::RunTest(const FString& Parameters)
{
	UPlayerNotebookWidget* Notebook = NewObject<UPlayerNotebookWidget>();
	if (Notebook)
	{
		Notebook->WidgetTree = NewObject<UWidgetTree>(Notebook, TEXT("WidgetTree"));
	}
	UButton* ActionButton = Notebook && Notebook->WidgetTree
		? Notebook->WidgetTree->ConstructWidget<UButton>(
			UButton::StaticClass(),
			TEXT("Button_ItemAction"))
		: nullptr;
	UTextBlock* ActionLabel = Notebook && Notebook->WidgetTree
		? Notebook->WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			TEXT("Text_ItemAction"))
		: nullptr;
	TestNotNull(TEXT("Notebook can be created"), Notebook);
	TestNotNull(TEXT("Item action button can be created"), ActionButton);
	TestNotNull(TEXT("Item action label can be created"), ActionLabel);
	if (!Notebook || !ActionButton || !ActionLabel)
	{
		return false;
	}

	ActionButton->SetContent(ActionLabel);
	Notebook->WidgetTree->RootWidget = ActionButton;

	const FClassProperty* LetterWidgetClassProperty = FindFProperty<FClassProperty>(
		UPlayerNotebookWidget::StaticClass(),
		TEXT("LetterWidgetClass"));
	TestNotNull(TEXT("Notebook exposes a configurable letter reader class"),
		LetterWidgetClassProperty);
	if (LetterWidgetClassProperty)
	{
		TestEqual(TEXT("Notebook restricts readers to LetterWidgetBase"),
			LetterWidgetClassProperty->MetaClass.Get(),
			ULetterWidgetBase::StaticClass());
	}

	Notebook->ShowInventoryItemPreview(
		InventoryWidgetTests::MakeKeyItem(Notebook, 1));
	TestFalse(TEXT("Ordinary items cannot be read"), Notebook->CanReadSelectedLetter());
	TestEqual(TEXT("Ordinary items keep the item action collapsed"),
		ActionButton->GetVisibility(),
		ESlateVisibility::Collapsed);

	ULetterDefinition* Letter = NewObject<ULetterDefinition>(Notebook);
	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	Notebook->ShowInventoryItemPreview(Letter->MakeInventoryItemInfo());
	TestTrue(TEXT("Collected letters enable the read action"),
		Notebook->CanReadSelectedLetter());
	TestEqual(TEXT("Collected letters reveal the item action"),
		ActionButton->GetVisibility(),
		ESlateVisibility::Visible);
	TestEqual(TEXT("The letter item action uses the Chinese view label"),
		ActionLabel->GetText().ToString(),
		FString(TEXT("查看")));

	Notebook->ClearInventoryItemPreview();
	TestFalse(TEXT("Clearing selection disables the read action"),
		Notebook->CanReadSelectedLetter());
	TestEqual(TEXT("Clearing selection collapses the item action"),
		ActionButton->GetVisibility(),
		ESlateVisibility::Collapsed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryLetterActionOpenTest,
	"Dispatch.Widget.Inventory.Preview.LetterActionOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryLetterActionOpenTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UPlayerNotebookWidget* Notebook = TestWorld
		? CreateWidget<UPlayerNotebookWidget>(
			TestWorld,
			UPlayerNotebookWidget::StaticClass())
		: nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	TestNotNull(TEXT("Notebook exists"), Notebook);
	if (!TestWorld || !Notebook)
	{
		return false;
	}

	ULetterDefinition* Letter = NewObject<ULetterDefinition>(Notebook);
	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	Notebook->ShowInventoryItemPreview(Letter->MakeInventoryItemInfo());
	TestFalse(TEXT("Opening fails safely before a reader class is configured"),
		Notebook->OpenSelectedLetter());

	Notebook->LetterWidgetClass = ULetterWidgetBase::StaticClass();
	TestTrue(TEXT("A configured notebook opens the selected letter"),
		Notebook->OpenSelectedLetter());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FInventoryClickSelectionFlowTest,
	"Dispatch.Widget.Inventory.Preview.ClickSelectionFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryClickSelectionFlowTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UPlayerNotebookWidget* Notebook = TestWorld
		? CreateWidget<UPlayerNotebookWidget>(TestWorld, UPlayerNotebookWidget::StaticClass())
		: nullptr;
	UWrapBox* Grid = Notebook ? NewObject<UWrapBox>(Notebook) : nullptr;
	UTextBlock* Name = Notebook ? NewObject<UTextBlock>(Notebook) : nullptr;
	UTextBlock* Description = Notebook ? NewObject<UTextBlock>(Notebook) : nullptr;
	UImage* PreviewImage = Notebook ? NewObject<UImage>(Notebook) : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	TestNotNull(TEXT("Notebook can be created"), Notebook);
	if (!TestWorld || !Notebook || !Grid || !Name || !Description || !PreviewImage)
	{
		return false;
	}

	InventoryWidgetTests::SetWidgetBinding(Notebook, TEXT("WrapBox_BagItems"), Grid);
	InventoryWidgetTests::SetWidgetBinding(Notebook, TEXT("Text_DetailName"), Name);
	InventoryWidgetTests::SetWidgetBinding(
		Notebook,
		TEXT("Text_DetailDescription"),
		Description);
	InventoryWidgetTests::SetWidgetBinding(
		Notebook,
		TEXT("Image_DetailIcon"),
		PreviewImage);
	Notebook->InventorySlotClass = UInventorySlotWidget::StaticClass();
	FDispatchItemInfo SecondItem = InventoryWidgetTests::MakeIndexedItem(1);
	SecondItem.ItemName = FText::FromString(TEXT("Second Item"));
	Notebook->BuildInventoryGrid(
		{InventoryWidgetTests::MakeKeyItem(Notebook, 1), SecondItem});

	UInventorySlotWidget* FirstSlot = InventoryWidgetTests::GetInventorySlot(Grid, 0);
	UInventorySlotWidget* SecondSlot = InventoryWidgetTests::GetInventorySlot(Grid, 1);
	UInventorySlotWidget* EmptySlot = InventoryWidgetTests::GetInventorySlot(Grid, 2);
	TestNotNull(TEXT("Generated first slot exists"), FirstSlot);
	if (!FirstSlot || !SecondSlot || !EmptySlot)
	{
		return false;
	}

	InventoryWidgetTests::InvokeNoParamFunction(FirstSlot, TEXT("HandleHovered"));
	InventoryWidgetTests::InvokeNoParamFunction(FirstSlot, TEXT("HandleUnhovered"));
	TestTrue(TEXT("Hover leaves preview empty"), Name->GetText().IsEmpty());

	InventoryWidgetTests::InvokeNoParamFunction(FirstSlot, TEXT("HandleClicked"));
	TestEqual(
		TEXT("Click populates preview"),
		Name->GetText().ToString(),
		FString(TEXT("Old Key")));
	TestTrue(TEXT("Clicked slot becomes selected"), FirstSlot->IsInventorySelected());

	InventoryWidgetTests::InvokeNoParamFunction(FirstSlot, TEXT("HandleUnhovered"));
	TestEqual(
		TEXT("Unhover keeps clicked preview"),
		Name->GetText().ToString(),
		FString(TEXT("Old Key")));

	InventoryWidgetTests::InvokeNoParamFunction(SecondSlot, TEXT("HandleClicked"));
	TestFalse(TEXT("Previous slot is deselected"), FirstSlot->IsInventorySelected());
	TestTrue(TEXT("Second clicked slot is selected"), SecondSlot->IsInventorySelected());
	TestEqual(
		TEXT("Second click replaces preview"),
		Name->GetText().ToString(),
		FString(TEXT("Second Item")));

	InventoryWidgetTests::InvokeNoParamFunction(EmptySlot, TEXT("HandleClicked"));
	TestTrue(TEXT("Empty click keeps current selection"), SecondSlot->IsInventorySelected());
	TestEqual(
		TEXT("Empty click keeps current preview"),
		Name->GetText().ToString(),
		FString(TEXT("Second Item")));

	Notebook->BuildInventoryGrid({});
	TestFalse(TEXT("Grid rebuild clears old selection"), SecondSlot->IsInventorySelected());
	TestTrue(TEXT("Grid rebuild clears preview name"), Name->GetText().IsEmpty());
	TestEqual(
		TEXT("Grid rebuild collapses preview image"),
		PreviewImage->GetVisibility(),
		ESlateVisibility::Collapsed);

	return true;
}

#endif
