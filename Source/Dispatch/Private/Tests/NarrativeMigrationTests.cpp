#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Commission/CommissionSubsystem.h"
#include "Items/NoticeBoard.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/QuestSubsystem.h"
#include "UObject/UnrealType.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::NarrativeMigrationTests
{
void ExpectDeprecatedFunction(FAutomationTestBase& Test, const UClass* Class, const FName Name)
{
	const UFunction* Function = Class->FindFunctionByName(Name);
	Test.TestNotNull(*FString::Printf(TEXT("Legacy function %s remains available"), *Name.ToString()), Function);
	if (Function)
	{
		Test.TestTrue(*FString::Printf(TEXT("Legacy function %s is explicitly deprecated"), *Name.ToString()),
			Function->HasMetaData(TEXT("DeprecatedFunction")));
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeMigrationApiTest,
	"Dispatch.Narrative.Migration.LegacyApis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeMigrationApiTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeMigrationTests;
	TestNotNull(TEXT("Daily writing runtime is authoritative"), UDailyWritingSubsystem::StaticClass());
	TestNotNull(TEXT("Legacy quest subsystem remains loadable during migration"), UQuestSubsystem::StaticClass());

	ExpectDeprecatedFunction(*this, UQuestSubsystem::StaticClass(), TEXT("PublishQuestByID"));
	ExpectDeprecatedFunction(*this, UQuestSubsystem::StaticClass(), TEXT("SelectWritingOption"));
	ExpectDeprecatedFunction(*this, UQuestSubsystem::StaticClass(), TEXT("SealActiveReport"));
	ExpectDeprecatedFunction(*this, UDialogueSubsystem::StaticClass(), TEXT("StartDialogue"));
	ExpectDeprecatedFunction(*this, UDialogueSubsystem::StaticClass(), TEXT("StartDialogueForNPC"));
	ExpectDeprecatedFunction(*this, UCommissionSubsystem::StaticClass(), TEXT("SetPendingDispatchCommission"));
	ExpectDeprecatedFunction(*this, UCommissionSubsystem::StaticClass(), TEXT("BeginDraft"));
	ExpectDeprecatedFunction(*this, ANoticeBoard::StaticClass(), TEXT("SetQuestSlotByID"));

	for (const FName PropertyName : {
		FName(TEXT("QuestTable")), FName(TEXT("WritingDefinitionTable")),
		FName(TEXT("DialogueTable")), FName(TEXT("CommissionRulesTable"))})
	{
		const FProperty* Property = UDispatchContentSettings::StaticClass()->FindPropertyByName(PropertyName);
		TestNotNull(*FString::Printf(TEXT("Legacy setting %s remains available"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(*FString::Printf(TEXT("Legacy setting %s is marked for migration"), *PropertyName.ToString()),
				Property->HasMetaData(TEXT("DeprecatedProperty")));
		}
	}
	return true;
}

#endif
