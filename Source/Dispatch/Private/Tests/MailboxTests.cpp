#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Interface/InteractInterface.h"
#include "Items/Item.h"
#include "Items/Mailbox.h"
#include "NiagaraComponent.h"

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
		TestFalse(TEXT("Mailbox starts empty"), HasLetterProperty->GetPropertyValue_InContainer(MailboxDefaults));
	}

	const FStructProperty* LetterItemInfoProperty = FindFProperty<FStructProperty>(AMailbox::StaticClass(), TEXT("LetterItemInfo"));
	TestNotNull(TEXT("Mailbox exposes LetterItemInfo"), LetterItemInfoProperty);
	if (LetterItemInfoProperty)
	{
		TestEqual(TEXT("LetterItemInfo uses dispatch item info"), LetterItemInfoProperty->Struct.Get(), FDispatchItemInfo::StaticStruct());
		TestTrue(TEXT("LetterItemInfo is blueprint visible"), LetterItemInfoProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
	}

	UFunction* SetHasLetterFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("SetHasLetter"));
	TestNotNull(TEXT("Mailbox exposes SetHasLetter"), SetHasLetterFunction);
	if (SetHasLetterFunction)
	{
		TestTrue(TEXT("SetHasLetter is blueprint callable"), SetHasLetterFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	UFunction* RefreshMailboxStateFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("RefreshMailboxState"));
	TestNotNull(TEXT("Mailbox exposes RefreshMailboxState"), RefreshMailboxStateFunction);
	if (RefreshMailboxStateFunction)
	{
		TestTrue(TEXT("RefreshMailboxState is blueprint callable"), RefreshMailboxStateFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	UFunction* OnLetterTakenFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("OnLetterTaken"));
	TestNotNull(TEXT("Mailbox exposes OnLetterTaken"), OnLetterTakenFunction);
	if (OnLetterTakenFunction)
	{
		TestTrue(TEXT("OnLetterTaken is a blueprint event"), OnLetterTakenFunction->HasAnyFunctionFlags(FUNC_BlueprintEvent));
		TestTrue(TEXT("OnLetterTaken is implementable in blueprint"), OnLetterTakenFunction->HasAnyFunctionFlags(FUNC_Event));
	}

	UFunction* OnMailboxEmptyFunction = AMailbox::StaticClass()->FindFunctionByName(TEXT("OnMailboxEmpty"));
	TestNotNull(TEXT("Mailbox exposes OnMailboxEmpty"), OnMailboxEmptyFunction);
	if (OnMailboxEmptyFunction)
	{
		TestTrue(TEXT("OnMailboxEmpty is a blueprint event"), OnMailboxEmptyFunction->HasAnyFunctionFlags(FUNC_BlueprintEvent));
		TestTrue(TEXT("OnMailboxEmpty is implementable in blueprint"), OnMailboxEmptyFunction->HasAnyFunctionFlags(FUNC_Event));
	}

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

	TestMailbox->SetHasLetter(true);
	TestTrue(TEXT("Mailbox stores new letter state"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));
	TestTrue(TEXT("Mailbox shows letter niagara when a letter arrives"), TestMailbox->LetterNiagara->IsVisible());
	TestEqual(TEXT("Mailbox prompts to open while it has a letter"), TestMailbox->GetInteractText_Implementation().ToString(), FString(TEXT("E \u6253\u5F00\u90AE\u7BB1")));

	TestMailbox->Interact(nullptr);
	TestFalse(TEXT("Taking a letter empties the mailbox"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));
	TestFalse(TEXT("Taking a letter hides letter niagara"), TestMailbox->LetterNiagara->IsVisible());
	TestEqual(TEXT("Mailbox prompts as empty after the letter is taken"), TestMailbox->GetInteractText_Implementation().ToString(), FString(TEXT("E \u65E0\u90AE\u4EF6")));

	TestMailbox->Interact(nullptr);
	TestFalse(TEXT("Interacting with an empty mailbox keeps it empty"), HasLetterProperty->GetPropertyValue_InContainer(TestMailbox));

	return true;
}

#endif

