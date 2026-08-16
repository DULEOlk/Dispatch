#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/PlayerCharacter.h"
#include "Interface/InteractInterface.h"
#include "Items/Item.h"
#include "Items/Mailbox.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "Quest/LetterDefinition.h"
#include "Widget/LetterWidgetBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailboxDefaultsTest, "Dispatch.Items.Mailbox.Defaults", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxDefaultsTest::RunTest(const FString& Parameters)
{
	const AMailbox* MailboxDefaults = GetDefault<AMailbox>();

	TestTrue(TEXT("Mailbox implements the interaction interface"), MailboxDefaults->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestFalse(TEXT("Mailbox does not tick by default"), MailboxDefaults->PrimaryActorTick.bCanEverTick);
	TestEqual(TEXT("Mailbox interact prompt when it is empty"), MailboxDefaults->GetInteractText_Implementation().ToString(), FString(TEXT("E \u65E0\u90AE\u4EF6")));
	TestNotNull(TEXT("Mailbox has a letter niagara component"), MailboxDefaults->LetterNiagara);
	if (MailboxDefaults->LetterNiagara)
	{
		TestFalse(TEXT("Letter niagara does not auto activate"), MailboxDefaults->LetterNiagara->bAutoActivate);
	}

	const FBoolProperty* HasLetterProperty = FindFProperty<FBoolProperty>(AMailbox::StaticClass(), TEXT("bHasLetter"));
	TestNotNull(TEXT("Mailbox exposes bHasLetter"), HasLetterProperty);
	if (HasLetterProperty)
	{
		TestTrue(TEXT("bHasLetter is blueprint visible"), HasLetterProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
		TestTrue(TEXT("bHasLetter is read-only outside definition delivery"),
			HasLetterProperty->HasAnyPropertyFlags(CPF_BlueprintReadOnly));
		TestFalse(TEXT("Mailbox starts empty"), HasLetterProperty->GetPropertyValue_InContainer(MailboxDefaults));
	}

	TestNull(TEXT("Mailbox exposes no duplicate item payload"),
		FindFProperty<FStructProperty>(AMailbox::StaticClass(), TEXT("LetterItemInfo")));
	TestNull(TEXT("Legacy letter row schema is removed"),
		FindObject<UScriptStruct>(nullptr, TEXT("/Script/Dispatch.MailboxLetterRow")));
	TestNull(TEXT("Mailbox exposes no letter DataTable"),
		FindFProperty<FObjectPropertyBase>(AMailbox::StaticClass(), TEXT("LetterDataTable")));
	TestNull(TEXT("Mailbox exposes no row-ID delivery function"),
		AMailbox::StaticClass()->FindFunctionByName(TEXT("DeliverLetterByID")));
	TestNotNull(TEXT("Mailbox stores a direct letter definition"),
		FindFProperty<FObjectPropertyBase>(AMailbox::StaticClass(), TEXT("CurrentLetter")));
	const FClassProperty* LetterWidgetClassProperty = FindFProperty<FClassProperty>(
		AMailbox::StaticClass(), TEXT("LetterWidgetClass"));
	TestNotNull(TEXT("Mailbox exposes a configurable letter widget class"), LetterWidgetClassProperty);
	if (LetterWidgetClassProperty)
	{
		TestEqual(TEXT("Mailbox restricts letter widgets to the C++ base class"),
			LetterWidgetClassProperty->MetaClass.Get(), ULetterWidgetBase::StaticClass());
	}
	TestNotNull(TEXT("Mailbox exposes direct letter delivery"),
		AMailbox::StaticClass()->FindFunctionByName(TEXT("DeliverLetter")));
	TestNotNull(TEXT("Mailbox exposes read completion"),
		AMailbox::StaticClass()->FindFunctionByName(TEXT("CompleteLetterReading")));
	UFunction* OnLetterOpenedFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("OnLetterOpened"));
	TestNotNull(TEXT("Mailbox exposes the direct-letter Blueprint event"), OnLetterOpenedFunction);
	if (OnLetterOpenedFunction)
	{
		TestTrue(TEXT("Direct-letter presentation is a Blueprint event"),
			OnLetterOpenedFunction->HasAnyFunctionFlags(FUNC_BlueprintEvent));
	}

	TestNull(TEXT("Blueprint cannot create an occupied mailbox without a definition"),
		AMailbox::StaticClass()->FindFunctionByName(TEXT("SetHasLetter")));

	UFunction* RefreshMailboxStateFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("RefreshMailboxState"));
	TestNotNull(TEXT("Mailbox exposes RefreshMailboxState"), RefreshMailboxStateFunction);
	if (RefreshMailboxStateFunction)
	{
		TestTrue(TEXT("RefreshMailboxState is blueprint callable"), RefreshMailboxStateFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	TestNull(TEXT("Mailbox exposes no legacy item-taken event"),
		AMailbox::StaticClass()->FindFunctionByName(TEXT("OnLetterTaken")));

	UFunction* OnMailboxEmptyFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("OnMailboxEmpty"));
	TestNotNull(TEXT("Mailbox exposes OnMailboxEmpty"), OnMailboxEmptyFunction);
	if (OnMailboxEmptyFunction)
	{
		TestTrue(TEXT("OnMailboxEmpty is a blueprint event"), OnMailboxEmptyFunction->HasAnyFunctionFlags(FUNC_BlueprintEvent));
		TestTrue(TEXT("OnMailboxEmpty is implementable in blueprint"), OnMailboxEmptyFunction->HasAnyFunctionFlags(FUNC_Event));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailboxLegacyAssetRemovalTest, "Dispatch.Items.Mailbox.LegacyAssetRemoval", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxLegacyAssetRemovalTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Legacy DT_Letters asset is removed"),
		FPackageName::DoesPackageExist(TEXT("/Game/BluePrints/DataTable/DT_Letters")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMailboxBlueprintPresentationBindingTest,
	"Dispatch.Items.Mailbox.BlueprintPresentationBinding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxBlueprintPresentationBindingTest::RunTest(const FString& Parameters)
{
	const UClass* MailboxBlueprintClass = LoadClass<AMailbox>(
		nullptr, TEXT("/Game/BluePrints/Items/Mailbox/BP_Mailbox.BP_Mailbox_C"));
	const UClass* LetterWidgetBlueprintClass = LoadClass<ULetterWidgetBase>(
		nullptr, TEXT("/Game/BluePrints/Widget/WBP_LetterUI.WBP_LetterUI_C"));

	TestNotNull(TEXT("BP_Mailbox can be loaded"), MailboxBlueprintClass);
	TestNotNull(TEXT("WBP_LetterUI derives from the C++ letter widget base"), LetterWidgetBlueprintClass);
	if (!MailboxBlueprintClass || !LetterWidgetBlueprintClass)
	{
		return false;
	}

	const AMailbox* MailboxDefaults = Cast<AMailbox>(MailboxBlueprintClass->GetDefaultObject());
	TestNotNull(TEXT("BP_Mailbox has valid class defaults"), MailboxDefaults);
	if (MailboxDefaults)
	{
		TestTrue(TEXT("BP_Mailbox opens the project letter UI"),
			MailboxDefaults->LetterWidgetClass.Get() == LetterWidgetBlueprintClass);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMailboxLetterDefinitionDeliveryTest,
	"Dispatch.Items.Mailbox.LetterDefinitionDelivery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxLetterDefinitionDeliveryTest::RunTest(const FString& Parameters)
{
	AMailbox* Mailbox = NewObject<AMailbox>();
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	TestFalse(TEXT("An invalid definition cannot be delivered"), Mailbox->DeliverLetter(Letter));
	TestFalse(TEXT("Rejected direct delivery keeps the mailbox empty"), Mailbox->bHasLetter);
	TestNull(TEXT("Rejected direct delivery stores no definition"), Mailbox->CurrentLetter);

	Letter->LetterID = TEXT("Letter.Day01.Merchant");
	Letter->Title = FText::FromString(TEXT("Merchant's Letter"));
	TestTrue(TEXT("A valid definition can be delivered"), Mailbox->DeliverLetter(Letter));
	TestTrue(TEXT("Direct delivery marks the mailbox occupied"), Mailbox->bHasLetter);
	TestEqual(TEXT("Direct delivery stores the source definition"), Mailbox->CurrentLetter.Get(), Letter);

	ULetterDefinition* InvalidReplacement = NewObject<ULetterDefinition>();
	TestFalse(TEXT("An invalid replacement is rejected"), Mailbox->DeliverLetter(InvalidReplacement));
	TestEqual(TEXT("Rejected replacement preserves the active definition"),
		Mailbox->CurrentLetter.Get(), Letter);

	APlayerCharacter* Player = NewObject<APlayerCharacter>();
	TestTrue(TEXT("Closing the letter completes reading"), Mailbox->CompleteLetterReading(Player));
	TestEqual(TEXT("Read completion collects the definition"),
		Player->FindCollectedLetter(Letter->LetterID), Letter);
	TestFalse(TEXT("Read completion empties the mailbox"), Mailbox->bHasLetter);
	TestNull(TEXT("Read completion clears the active definition"), Mailbox->CurrentLetter);
	TestFalse(TEXT("Reading cannot complete twice"), Mailbox->CompleteLetterReading(Player));
	TestEqual(TEXT("Repeated completion creates no duplicate"), Player->GetInventoryItems().Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailboxInteractStateTest, "Dispatch.Items.Mailbox.InteractState", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMailboxInteractStateTest::RunTest(const FString& Parameters)
{
	AMailbox* TestMailbox = NewObject<AMailbox>();
	TestNotNull(TEXT("Mailbox can be created"), TestMailbox);
	if (!TestMailbox)
	{
		return false;
	}

	FBoolProperty* HasLetterProperty = FindFProperty<FBoolProperty>(AMailbox::StaticClass(), TEXT("bHasLetter"));
	TestNotNull(TEXT("Mailbox stores bHasLetter"), HasLetterProperty);
	if (!HasLetterProperty)
	{
		return false;
	}

	TestNotNull(TEXT("Mailbox has a letter niagara component"), TestMailbox->LetterNiagara);
	if (!TestMailbox->LetterNiagara)
	{
		return false;
	}

	TestMailbox->RefreshMailboxState();
	TestFalse(TEXT("Empty mailbox hides letter niagara"), TestMailbox->LetterNiagara->IsVisible());

	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Letter.Test.Interaction");
	Letter->Title = FText::FromString(TEXT("Interaction Test"));
	TestTrue(TEXT("Definition delivery occupies the mailbox"), TestMailbox->DeliverLetter(Letter));
	TestTrue(TEXT("Mailbox stores delivered-letter state"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));
	TestTrue(TEXT("Mailbox shows letter niagara when a letter arrives"), TestMailbox->LetterNiagara->IsVisible());
	TestEqual(TEXT("Mailbox prompts to open while it has a letter"), TestMailbox->GetInteractText_Implementation().ToString(), FString(TEXT("E \u6253\u5F00\u90AE\u7BB1")));

	TestMailbox->Interact(nullptr);
	TestTrue(TEXT("Opening does not consume a definition before reading completes"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));
	APlayerCharacter* Player = NewObject<APlayerCharacter>();
	TestTrue(TEXT("Completing reading consumes the delivered definition"), TestMailbox->CompleteLetterReading(Player));
	TestFalse(TEXT("Reading completion empties the mailbox"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));
	TestFalse(TEXT("Reading completion hides letter niagara"), TestMailbox->LetterNiagara->IsVisible());
	TestEqual(TEXT("Mailbox prompts as empty after the letter is taken"), TestMailbox->GetInteractText_Implementation().ToString(), FString(TEXT("E \u65E0\u90AE\u4EF6")));

	TestMailbox->Interact(nullptr);
	TestFalse(TEXT("Interacting with an empty mailbox keeps it empty"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));

	return true;
}

#endif

