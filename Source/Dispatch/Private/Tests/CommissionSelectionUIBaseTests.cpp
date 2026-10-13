#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Animation/WidgetAnimation.h"
#include "UObject/UnrealType.h"
#include "Widgets/SWidget.h"

#include "Commission/CommissionDefinition.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Widget/CommissionSelectionUIBase.h"

namespace Dispatch::CommissionSelectionTests
{
UCommissionDefinition* MakeCommission(
	UObject* Outer,
	const FName CommissionID,
	const TCHAR* Title)
{
	UCommissionDefinition* Definition = NewObject<UCommissionDefinition>(
		Outer,
		NAME_None,
		RF_Transient);
	Definition->CommissionID = CommissionID;
	Definition->Display.QuestID = CommissionID;
	Definition->Display.QuestTitle = FText::FromString(Title);
	return Definition;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionInitializesTransientChoicesTest,
	"Dispatch.Widget.CommissionSelection.InitializesTransientChoices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionInitializesTransientChoicesTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSelectionTests;

	UCommissionSelectionUIBase* Selection = NewObject<UCommissionSelectionUIBase>(
		GetTransientPackage(),
		NAME_None,
		RF_Transient);
	TArray<UCommissionDefinition*> Definitions = {
		MakeCommission(Selection, TEXT("Preview.Deer"), TEXT("没有心脏的鹿")),
		nullptr,
		MakeCommission(Selection, TEXT("Preview.Bell"), TEXT("不能敲响的钟")),
		MakeCommission(Selection, TEXT("Preview.Merchant"), TEXT("消失的商队")),
		MakeCommission(Selection, TEXT("Preview.Extra"), TEXT("不应显示的第四项"))};

	TestTrue(TEXT("Selection initializes from transient definitions"),
		Selection->InitializeCommissionSelection(Definitions));
	TestEqual(TEXT("Selection exposes exactly three visual choices"),
		Selection->AvailableCommissions.Num(), 3);
	TestEqual(TEXT("Null definitions are skipped without consuming a card"),
		Selection->AvailableCommissions[1]->CommissionID, FName(TEXT("Preview.Bell")));
	TestTrue(TEXT("Definitions remain transient"),
		Selection->AvailableCommissions[0]->HasAnyFlags(RF_Transient));
	TestEqual(TEXT("Initialization clears the selected index"),
		Selection->SelectedCommissionIndex, INDEX_NONE);
	TestNull(TEXT("Initialization clears the selected definition"),
		Selection->SelectedCommission.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionCardForwardsSelectionTest,
	"Dispatch.Widget.CommissionSelection.CardForwardsSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionCardForwardsSelectionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSelectionTests;

	UCommissionDefinition* Definition = MakeCommission(
		GetTransientPackage(), TEXT("Preview.Deer"), TEXT("没有心脏的鹿"));
	UCommissionCardWidgetBase* Card = NewObject<UCommissionCardWidgetBase>(
		GetTransientPackage(), NAME_None, RF_Transient);
	int32 ForwardedIndex = INDEX_NONE;
	Card->OnCommissionCardSelectedNative.AddLambda(
		[&ForwardedIndex](const int32 SelectedIndex)
		{
			ForwardedIndex = SelectedIndex;
		});

	TestTrue(TEXT("Card accepts a valid transient definition"),
		Card->InitializeCommissionCard(Definition, 2));
	TestTrue(TEXT("Card click request is accepted"), Card->RequestSelection());
	TestEqual(TEXT("Card forwards its assigned index"), ForwardedIndex, 2);
	TestEqual(TEXT("Card exposes the assigned title"),
		Card->CommissionTitle.ToString(), FString(TEXT("没有心脏的鹿")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionResetsOnReinitializeTest,
	"Dispatch.Widget.CommissionSelection.ResetsOnReinitialize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionResetsOnReinitializeTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSelectionTests;

	UCommissionSelectionUIBase* Selection = NewObject<UCommissionSelectionUIBase>(
		GetTransientPackage(), NAME_None, RF_Transient);
	UCommissionDefinition* First = MakeCommission(
		Selection, TEXT("Preview.Deer"), TEXT("没有心脏的鹿"));
	UCommissionDefinition* Second = MakeCommission(
		Selection, TEXT("Preview.Bell"), TEXT("不能敲响的钟"));

	TestTrue(TEXT("First preview initializes"),
		Selection->InitializeCommissionSelection({First, Second}));
	TestTrue(TEXT("A valid card can be selected"), Selection->SelectCommissionByIndex(1));
	TestEqual(TEXT("Selection stores the requested definition"),
		Selection->SelectedCommission.Get(), Second);
	TestFalse(TEXT("An out-of-range card cannot replace selection"),
		Selection->SelectCommissionByIndex(3));
	TestEqual(TEXT("Rejected selection preserves the current definition"),
		Selection->SelectedCommission.Get(), Second);

	TestTrue(TEXT("Reopened preview initializes"),
		Selection->InitializeCommissionSelection({First}));
	TestEqual(TEXT("Reopened preview clears the old index"),
		Selection->SelectedCommissionIndex, INDEX_NONE);
	TestNull(TEXT("Reopened preview clears the old definition"),
		Selection->SelectedCommission.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionWaitsForProceedTest,
	"Dispatch.Widget.CommissionSelection.WaitsForProceed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionWaitsForProceedTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSelectionTests;
	auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), NAME_None, RF_Transient);
	auto* First = MakeCommission(Selection, TEXT("Preview.First"), TEXT("第一份委托"));
	auto* Second = MakeCommission(Selection, TEXT("Preview.Second"), TEXT("第二份委托"));
	int32 OpenRequests = 0;
	Selection->OnCommissionSelectedNative.AddLambda([&OpenRequests](UCommissionDefinition*) { ++OpenRequests; });
	TestTrue(TEXT("Choices initialize"), Selection->InitializeCommissionSelection({First, Second}));
	TestTrue(TEXT("Card selects the second commission"), Selection->SelectCommissionByIndex(1));
	TestEqual(TEXT("Card click does not immediately request the dossier"), OpenRequests, 0);
	TestEqual(TEXT("Selection remains available for the right arrow"), Selection->SelectedCommission.Get(), Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionCardClickOpensDossierTest,
	"Dispatch.Widget.CommissionSelection.CardClickOpensDossier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionCardClickOpensDossierTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionSelectionTests;
	UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	UClass* CardClass = LoadClass<UCommissionCardWidgetBase>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
	if (!TestNotNull(TEXT("Selection widget"), SelectionClass)
		|| !TestNotNull(TEXT("Card widget"), CardClass)) return false;
	auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
	Selection->CardWidgetClass = CardClass;
	Selection->TakeWidget();
	auto* First = MakeCommission(Selection, TEXT("Preview.First"), TEXT("第一份委托"));
	auto* Second = MakeCommission(Selection, TEXT("Preview.Second"), TEXT("第二份委托"));
	if (!TestTrue(TEXT("Choices initialize"), Selection->InitializeCommissionSelection({First, Second}))) return false;
	auto* Row = Cast<UHorizontalBox>(Selection->GetWidgetFromName(TEXT("Box_CommissionCards")));
	if (!TestNotNull(TEXT("Card row"), Row) || !TestEqual(TEXT("Two cards"), Row->GetChildrenCount(), 2)) return false;
	auto* Card = Cast<UCommissionCardWidgetBase>(Row->GetChildAt(1));
	if (!TestNotNull(TEXT("Second card"), Card)) return false;
	int32 OpenRequests = 0;
	UCommissionDefinition* Opened = nullptr;
	Selection->OnCommissionSelectedNative.AddLambda([&](UCommissionDefinition* Definition)
	{
		++OpenRequests;
		Opened = Definition;
	});
	TestTrue(TEXT("Card click is accepted"), Card->RequestSelection());
	TestEqual(TEXT("A card click opens the dossier once"), OpenRequests, 1);
	TestEqual(TEXT("The clicked commission opens"), Opened, Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionExposesDesignerLayoutBoundsTest,
	"Dispatch.Widget.CommissionSelection.ExposesDesignerLayoutBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionExposesDesignerLayoutBoundsTest::RunTest(
	const FString& Parameters)
{
	UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	TestNotNull(TEXT("Selection Blueprint class loads"), SelectionClass);
	if (!SelectionClass)
	{
		return false;
	}

	const UWidgetBlueprintGeneratedClass* GeneratedClass =
		Cast<UWidgetBlueprintGeneratedClass>(SelectionClass);
	TestNotNull(TEXT("Selection uses a Widget Blueprint generated class"), GeneratedClass);
	if (!GeneratedClass)
	{
		return false;
	}

	UWidgetTree* Archetype = GeneratedClass->GetWidgetTreeArchetype();
	TestNotNull(TEXT("Selection Blueprint owns a designer WidgetTree"), Archetype);
	if (!Archetype)
	{
		return false;
	}

	USizeBox* LayoutBounds = Cast<USizeBox>(
		Archetype->FindWidget(TEXT("Panel_CommissionCards")));
	UHorizontalBox* DynamicCards = Cast<UHorizontalBox>(
		Archetype->FindWidget(TEXT("Box_CommissionCards")));
	TestNotNull(TEXT("The empty card area has an explicit designer layout container"), LayoutBounds);
	TestNotNull(TEXT("The layout container owns a separate dynamic card row"), DynamicCards);
	if (!LayoutBounds || !DynamicCards)
	{
		return false;
	}

	TestTrue(TEXT("The card area remains visible in Designer without runtime children"),
		LayoutBounds->GetWidthOverride() > 0.0f
		&& LayoutBounds->GetHeightOverride() > 0.0f);
	TestEqual(TEXT("The dynamic card row is centered inside the designer bounds"),
		LayoutBounds->GetContent(), static_cast<UWidget*>(DynamicCards));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionCardKeepsArtworkVisibleTest,
	"Dispatch.Widget.CommissionSelection.CardKeepsArtworkVisible",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionCardKeepsArtworkVisibleTest::RunTest(const FString& Parameters)
{
	UClass* CardClass = LoadClass<UCommissionCardWidgetBase>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
	TestNotNull(TEXT("Card Blueprint class loads"), CardClass);
	if (!CardClass)
	{
		return false;
	}

	const UWidgetBlueprintGeneratedClass* GeneratedClass =
		Cast<UWidgetBlueprintGeneratedClass>(CardClass);
	TestNotNull(TEXT("Card uses a Widget Blueprint generated class"), GeneratedClass);
	if (!GeneratedClass)
	{
		return false;
	}

	UWidgetTree* Archetype = GeneratedClass->GetWidgetTreeArchetype();
	TestNotNull(TEXT("Card Blueprint owns a designer WidgetTree"), Archetype);
	if (!Archetype)
	{
		return false;
	}

	const UButton* SelectButton = Cast<UButton>(
		Archetype->FindWidget(TEXT("Button_Select")));
	TestNotNull(TEXT("Card Blueprint contains its click layer"), SelectButton);
	if (!SelectButton)
	{
		return false;
	}

	TestTrue(TEXT("The full-card click layer does not cover the artwork"),
		FMath::IsNearlyZero(SelectButton->GetRenderOpacity()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionSelectionUsesBlueprintAuthoredDynamicCardsTest,
	"Dispatch.Widget.CommissionSelection.UsesBlueprintAuthoredDynamicCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionSelectionUsesBlueprintAuthoredDynamicCardsTest::RunTest(
	const FString& Parameters)
{
	using namespace Dispatch::CommissionSelectionTests;

	UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	UClass* CardClass = LoadClass<UCommissionCardWidgetBase>(
		nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
	TestNotNull(TEXT("Selection Blueprint class loads"), SelectionClass);
	TestNotNull(TEXT("Card Blueprint class loads"), CardClass);
	if (!SelectionClass || !CardClass)
	{
		return false;
	}

	const UWidgetBlueprintGeneratedClass* SelectionGeneratedClass =
		Cast<UWidgetBlueprintGeneratedClass>(SelectionClass);
	const UWidgetBlueprintGeneratedClass* CardGeneratedClass =
		Cast<UWidgetBlueprintGeneratedClass>(CardClass);
	TestNotNull(TEXT("Selection uses a Widget Blueprint generated class"), SelectionGeneratedClass);
	TestNotNull(TEXT("Card uses a Widget Blueprint generated class"), CardGeneratedClass);
	if (!SelectionGeneratedClass || !CardGeneratedClass)
	{
		return false;
	}

	UWidgetTree* SelectionArchetype = SelectionGeneratedClass->GetWidgetTreeArchetype();
	UWidgetTree* CardArchetype = CardGeneratedClass->GetWidgetTreeArchetype();
	TestNotNull(TEXT("Selection Blueprint owns a designer WidgetTree"), SelectionArchetype);
	TestNotNull(TEXT("Card Blueprint owns a designer WidgetTree"), CardArchetype);
	if (!SelectionArchetype || !CardArchetype)
	{
		return false;
	}

	UHorizontalBox* CardPanel = Cast<UHorizontalBox>(
		SelectionArchetype->FindWidget(TEXT("Box_CommissionCards")));
	TestNotNull(TEXT("Selection Blueprint exposes its dynamic card panel"), CardPanel);

	auto RequireDesignerVariable = [this, CardArchetype](
		const TCHAR* WidgetName,
		UClass* ExpectedClass)
	{
		UWidget* Widget = CardArchetype->FindWidget(FName(WidgetName));
		TestNotNull(*FString::Printf(TEXT("Card Blueprint contains %s"), WidgetName), Widget);
		TestTrue(
			*FString::Printf(TEXT("%s has the required widget type"), WidgetName),
			Widget != nullptr && Widget->IsA(ExpectedClass));
		TestTrue(
			*FString::Printf(TEXT("%s is designer-editable and marked Is Variable"), WidgetName),
			Widget != nullptr && Widget->bIsVariable);
	};
	RequireDesignerVariable(TEXT("Text_Title"), UTextBlock::StaticClass());
	RequireDesignerVariable(TEXT("Text_Summary"), UTextBlock::StaticClass());
	RequireDesignerVariable(TEXT("Image_Commission"), UImage::StaticClass());
	RequireDesignerVariable(TEXT("Button_Select"), UButton::StaticClass());
	if (!CardPanel
		|| !CardArchetype->FindWidget(TEXT("Text_Title"))
		|| !CardArchetype->FindWidget(TEXT("Text_Summary"))
		|| !CardArchetype->FindWidget(TEXT("Image_Commission"))
		|| !CardArchetype->FindWidget(TEXT("Button_Select")))
	{
		return false;
	}

	UCommissionSelectionUIBase* Selection = NewObject<UCommissionSelectionUIBase>(
		GetTransientPackage(), SelectionClass, NAME_None, RF_Transient);
	TestTrue(TEXT("Selection Blueprint instance initializes"), Selection->Initialize());
	Selection->CardWidgetClass = CardClass;
	UHorizontalBox* RuntimePanel = Cast<UHorizontalBox>(
		Selection->WidgetTree->FindWidget(TEXT("Box_CommissionCards")));
	TestNotNull(TEXT("Runtime selection contains the authored card panel"), RuntimePanel);
	if (!RuntimePanel)
	{
		return false;
	}

	TArray<UCommissionDefinition*> Definitions = {
		MakeCommission(Selection, TEXT("Preview.One"), TEXT("委托一")),
		MakeCommission(Selection, TEXT("Preview.Two"), TEXT("委托二")),
		MakeCommission(Selection, TEXT("Preview.Three"), TEXT("委托三")),
		MakeCommission(Selection, TEXT("Preview.Four"), TEXT("不应显示的委托四"))};

	for (int32 RequestedCount = 1; RequestedCount <= 4; ++RequestedCount)
	{
		TArray<UCommissionDefinition*> RequestedDefinitions;
		RequestedDefinitions.Append(Definitions.GetData(), RequestedCount);
		TestTrue(
			*FString::Printf(TEXT("%d commission selection initializes"), RequestedCount),
			Selection->InitializeCommissionSelection(RequestedDefinitions));
		const int32 ExpectedCount = FMath::Min(RequestedCount, 3);
		TestEqual(
			*FString::Printf(TEXT("%d commissions render the expected number of cards"), RequestedCount),
			RuntimePanel->GetChildrenCount(),
			ExpectedCount);
		for (int32 Index = 0; Index < ExpectedCount; ++Index)
		{
			const UCommissionCardWidgetBase* Card =
				Cast<UCommissionCardWidgetBase>(RuntimePanel->GetChildAt(Index));
			TestNotNull(
				*FString::Printf(TEXT("Rendered card %d uses the reusable card Widget"), Index),
				Card);
			TestEqual(
				*FString::Printf(TEXT("Rendered card %d preserves source order"), Index),
				Card ? Card->CommissionDefinition.Get() : nullptr,
				Definitions[Index]);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionCardHoverInteractionTest,
	"Dispatch.Widget.CommissionSelection.HoverInteraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionCardHoverInteractionTest::RunTest(const FString& Parameters)
{
	UClass* CardClass = LoadClass<UCommissionCardWidgetBase>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
	if (!TestNotNull(TEXT("Card class loads"), CardClass)) return false;
	auto* Card = NewObject<UCommissionCardWidgetBase>(GetTransientPackage(), CardClass);
	Card->Initialize();
	Card->InitializeCommissionCard(Dispatch::CommissionSelectionTests::MakeCommission(
		Card, TEXT("Preview.Hover"), TEXT("Hover test")), 0);
	const auto* Property = FindFProperty<FObjectPropertyBase>(CardClass, TEXT("Anim_Hover"));
	auto* Animation = Property ? Cast<UWidgetAnimation>(Property->GetObjectPropertyValue_InContainer(Card)) : nullptr;
	if (!TestNotNull(TEXT("Designer animation binds to the native card instance"), Animation)) return false;
	TSharedRef<SWidget> SlateCard = Card->TakeWidget();
	SlateCard->OnMouseEnter(FGeometry(), FPointerEvent());
	TestTrue(TEXT("Mouse enter starts hover animation"), Card->IsAnimationPlaying(Animation));
	TestTrue(TEXT("Mouse enter plays forward"), Card->IsAnimationPlayingForward(Animation));
	SlateCard->OnMouseLeave(FPointerEvent());
	TestFalse(TEXT("Mouse leave reverses hover animation"), Card->IsAnimationPlayingForward(Animation));
	SlateCard->OnMouseEnter(FGeometry(), FPointerEvent());
	TestTrue(TEXT("Rapid re-entry resumes forward"), Card->IsAnimationPlayingForward(Animation));
	TestTrue(TEXT("Hover preserves commission selection"), Card->RequestSelection());
	Card->StopAllAnimations();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionCardDimPeersTest,
	"Dispatch.Widget.CommissionSelection.HoverDimsPeers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionCardDimPeersTest::RunTest(const FString& Parameters)
{
	UClass* Class = LoadClass<UCommissionSelectionUIBase>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	if (!TestNotNull(TEXT("Selection class"), Class)) return false;
	auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), Class);
	Selection->Initialize();
	Selection->InitializeCommissionSelection({
		Dispatch::CommissionSelectionTests::MakeCommission(Selection, TEXT("One"), TEXT("One")),
		Dispatch::CommissionSelectionTests::MakeCommission(Selection, TEXT("Two"), TEXT("Two")),
		Dispatch::CommissionSelectionTests::MakeCommission(Selection, TEXT("Three"), TEXT("Three"))});
	auto* Panel = Cast<UHorizontalBox>(Selection->WidgetTree->FindWidget(TEXT("Box_CommissionCards")));
	if (!Panel || !TestEqual(TEXT("Three cards created"), Panel->GetChildrenCount(), 3)) return false;
	auto* A = CastChecked<UCommissionCardWidgetBase>(Panel->GetChildAt(0));
	auto* B = CastChecked<UCommissionCardWidgetBase>(Panel->GetChildAt(1));
	auto* C = CastChecked<UCommissionCardWidgetBase>(Panel->GetChildAt(2));
	const auto SlateA = A->TakeWidget();
	const auto SlateB = B->TakeWidget();
	TestTrue(TEXT("All cards initially normal"), !A->bIsDimmed && !B->bIsDimmed && !C->bIsDimmed);
	SlateA->OnMouseEnter(FGeometry(), FPointerEvent());
	TestTrue(TEXT("Only peers dim"), !A->bIsDimmed && B->bIsDimmed && C->bIsDimmed);
	SlateB->OnMouseEnter(FGeometry(), FPointerEvent());
	SlateA->OnMouseLeave(FPointerEvent());
	TestTrue(TEXT("Late leave preserves new hover"), A->bIsDimmed && !B->bIsDimmed && C->bIsDimmed);
	TestEqual(TEXT("New hover tracked"), Selection->HoveredCommissionIndex, 1);
	TestTrue(TEXT("Dimmed card remains selectable"), A->RequestSelection());
	SlateB->OnMouseLeave(FPointerEvent());
	TestTrue(TEXT("Leaving restores all cards"), !A->bIsDimmed && !B->bIsDimmed && !C->bIsDimmed);
	SlateA->OnMouseEnter(FGeometry(), FPointerEvent());
	Selection->InitializeCommissionSelection({});
	TestEqual(TEXT("Reinitialize clears hover"), Selection->HoveredCommissionIndex, INDEX_NONE);
	TestTrue(TEXT("Detached peers reset"), !B->bIsDimmed && !C->bIsDimmed);
	SlateA->OnMouseEnter(FGeometry(), FPointerEvent());
	TestEqual(TEXT("Old card callbacks disconnected"), Selection->HoveredCommissionIndex, INDEX_NONE);
	A->StopAllAnimations();
	B->StopAllAnimations();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionIdleDimOptionTest,
	"Dispatch.Widget.CommissionSelection.IdleDimOption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionIdleDimOptionTest::RunTest(const FString& Parameters)
{
	auto* Option = FindFProperty<FBoolProperty>(UCommissionSelectionUIBase::StaticClass(), TEXT("bDimCardsWhenIdle"));
	if (!TestNotNull(TEXT("Idle dim option exposed"), Option)) return false;
	UClass* Class = LoadClass<UCommissionSelectionUIBase>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	if (!TestNotNull(TEXT("Selection class"), Class)) return false;
	auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), Class);
	Selection->Initialize();
	TestFalse(TEXT("Default preserves normal idle cards"), Option->GetPropertyValue_InContainer(Selection));
	Option->SetPropertyValue_InContainer(Selection, true);
	TArray<UCommissionDefinition*> Definitions = {
		Dispatch::CommissionSelectionTests::MakeCommission(Selection, TEXT("One"), TEXT("One")),
		Dispatch::CommissionSelectionTests::MakeCommission(Selection, TEXT("Two"), TEXT("Two"))};
	Selection->InitializeCommissionSelection(Definitions);
	auto* Panel = Cast<UHorizontalBox>(Selection->WidgetTree->FindWidget(TEXT("Box_CommissionCards")));
	if (!Panel || !TestEqual(TEXT("Two cards"), Panel->GetChildrenCount(), 2)) return false;
	auto* A = CastChecked<UCommissionCardWidgetBase>(Panel->GetChildAt(0));
	auto* B = CastChecked<UCommissionCardWidgetBase>(Panel->GetChildAt(1));
	TestTrue(TEXT("Enabled option starts all dimmed"), A->bIsDimmed && B->bIsDimmed);
	const auto SlateA = A->TakeWidget();
	SlateA->OnMouseEnter(FGeometry(), FPointerEvent());
	TestTrue(TEXT("Hover only brightens target"), !A->bIsDimmed && B->bIsDimmed);
	SlateA->OnMouseLeave(FPointerEvent());
	TestTrue(TEXT("Leave returns all to dim"), A->bIsDimmed && B->bIsDimmed);
	Selection->InitializeCommissionSelection(Definitions);
	TestTrue(TEXT("Reopen starts dimmed"), CastChecked<UCommissionCardWidgetBase>(Panel->GetChildAt(0))->bIsDimmed);
	Selection->InitializeCommissionSelection({});
	A->StopAllAnimations();
	B->StopAllAnimations();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionNavigationStableRasterTest,
	"Dispatch.Widget.CommissionSelection.NavigationStableRaster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionNavigationStableRasterTest::RunTest(const FString& Parameters)
{
	UClass* Class = LoadClass<UCommissionSelectionUIBase>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	if (!TestNotNull(TEXT("Selection class"), Class)) return false;
	auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), Class);
	Selection->Initialize();
	const auto Slate = Selection->TakeWidget();
	for (const TCHAR* Name : {TEXT("Button_ReturnFromSelection"), TEXT("Button_ViewDossier")})
	{
		auto* Button = Cast<UButton>(Selection->GetWidgetFromName(Name));
		if (!TestNotNull(Name, Button)) return false;
		Button->SetIsEnabled(true);
		Button->OnHovered.Broadcast();
		for (int32 Frame = 0; Frame < 15; ++Frame)
		{
			Selection->NativeTick(FGeometry(), 1.f / 60.f);
			TestTrue(TEXT("Hover keeps baked lettering at fixed raster scale"),
				Button->GetRenderTransform().Scale.Equals(FVector2D(1, 1)));
		}
		Button->OnPressed.Broadcast();
		Selection->NativeTick(FGeometry(), .1f);
		TestTrue(TEXT("Press does not resample baked lettering"),
			Button->GetRenderTransform().Scale.Equals(FVector2D(1, 1)));
		TestTrue(TEXT("Press retains downward feedback"), Button->GetRenderTransform().Translation.Y > 0);
		Button->OnReleased.Broadcast();
		Button->OnUnhovered.Broadcast();
		Selection->NativeTick(FGeometry(), .3f);
		TestTrue(TEXT("Release restores position"), Button->GetRenderTransform().Translation.IsNearlyZero());
	}
	return true;
}

#endif
