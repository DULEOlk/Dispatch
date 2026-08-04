#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"
#include "Widget/DialogueOptionEntryWidget.h"
#include "Widget/DialogueScreenWidget.h"
#include "Widget/DialogueUIControllerSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialogueUIPresentationContractTest,
	"Dispatch.Dialogue.UI.PresentationContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDialogueUIPresentationContractTest::RunTest(const FString& Parameters)
{
	TestNotNull(
		TEXT("Screen supports an optional continue button"),
		FindFProperty<FObjectPropertyBase>(UDialogueScreenWidget::StaticClass(), TEXT("Button_Continue")));
	TestNotNull(
		TEXT("Screen supports an optional close button"),
		FindFProperty<FObjectPropertyBase>(UDialogueScreenWidget::StaticClass(), TEXT("Button_Close")));
	TestNotNull(
		TEXT("Screen can synchronize after late creation"),
		UDialogueScreenWidget::StaticClass()->FindFunctionByName(TEXT("SynchronizeFromSubsystem")));
	TestNotNull(
		TEXT("Option entry exposes a C++ activation path"),
		UDialogueOptionEntryWidget::StaticClass()->FindFunctionByName(TEXT("ActivateOption")));
	TestNotNull(
		TEXT("UI controller exposes an explicit refresh path"),
		UDialogueUIControllerSubsystem::StaticClass()->FindFunctionByName(TEXT("RefreshDialogueWidget")));
	return true;
}

#endif
