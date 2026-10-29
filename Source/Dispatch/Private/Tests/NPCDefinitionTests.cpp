#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "NPC/NPCDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCDefinitionTest,
	"Dispatch.Story.Content.Definitions.NPC",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCDefinitionTest::RunTest(const FString& Parameters)
{
	UNPCDefinition* NPC = NewObject<UNPCDefinition>();
	NPC->NPCID = TEXT("NPC.Merchant");
	NPC->DisplayName = FText::FromString(TEXT("Merchant"));
	NPC->Description = FText::FromString(TEXT("A dependable trader."));
	NPC->InitialBodyState = ENPCBodyState::Fatigued;
	NPC->InitialCurrentState = ENPCCurrentState::Working;
	NPC->InitialMoodState = ENPCMoodState::Alert;
	NPC->InitialTrustLevel = ENPCTrustLevel::Friendly;

	TArray<FText> Errors;
	TestTrue(TEXT("Complete NPC validates"), NPC->ValidateStoryContent(Errors));
	TestTrue(TEXT("Complete NPC emits no validation errors"), Errors.IsEmpty());

	const FNPCInfo InitialInfo = NPC->MakeInitialInfo();
	TestEqual(TEXT("Initial info keeps ID"), InitialInfo.NPCID, NPC->NPCID);
	TestEqual(TEXT("Initial info keeps name"), InitialInfo.DisplayName.ToString(), NPC->DisplayName.ToString());
	TestEqual(TEXT("Initial info keeps description"), InitialInfo.Description.ToString(), NPC->Description.ToString());
	TestEqual(TEXT("Initial info keeps body state"), InitialInfo.BodyState, NPC->InitialBodyState);
	TestEqual(TEXT("Initial info keeps work state"), InitialInfo.CurrentState, NPC->InitialCurrentState);
	TestEqual(TEXT("Initial info keeps mood state"), InitialInfo.MoodState, NPC->InitialMoodState);
	TestEqual(TEXT("Initial info keeps trust"), InitialInfo.TrustLevel, NPC->InitialTrustLevel);

	UNPCDefinition* MissingID = NewObject<UNPCDefinition>();
	MissingID->DisplayName = FText::FromString(TEXT("Unnamed"));
	TestFalse(TEXT("NPC without an ID is rejected"), MissingID->ValidateStoryContent(Errors));

	UNPCDefinition* MissingDisplayName = NewObject<UNPCDefinition>();
	MissingDisplayName->NPCID = TEXT("NPC.NoDisplayName");
	TestFalse(TEXT("NPC without a display name is rejected"), MissingDisplayName->ValidateStoryContent(Errors));
	return true;
}

#endif
