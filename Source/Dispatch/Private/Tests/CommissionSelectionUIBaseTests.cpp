#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Commission/CommissionDefinition.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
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
		SelectionArchetype->FindWidget(TEXT("Panel_CommissionCards")));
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
		Selection->WidgetTree->FindWidget(TEXT("Panel_CommissionCards")));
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

#endif
