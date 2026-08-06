#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionSubsystem.h"
#include "Commission/CommissionTypes.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "NPC/NPCInteractionTypes.h"
#include "NPC/NPCSceneTypes.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/DispatchDialogueTypes.h"
#include "Quest/QuestContentSubsystem.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDialogueOpenOptionTest,
	"Dispatch.Dialogue.Commission.OpenOption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDialogueOpenOptionTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	ANPCCharacter* NPC = World ? World->SpawnActor<ANPCCharacter>() : nullptr;
	APlayerCharacter* Player = World ? World->SpawnActor<APlayerCharacter>() : nullptr;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	if (!World || !NPC || !Player || !GameInstance)
	{
		return false;
	}
	NPC->NPCInfoComponent->NPCInfo.NPCID = TEXT("NPC.Mara");
	NPC->NPCDialogueComponent->DefaultInteractionSetID = TEXT("Interaction.Mara");

	UDataTable* QuestTable = NewObject<UDataTable>();
	QuestTable->RowStruct = FQuestContentRow::StaticStruct();
	FQuestContentRow Quest;
	Quest.DocumentID = TEXT("Document.Demo");
	Quest.DispatchRuleID = TEXT("Rule.Demo");
	QuestTable->AddRow(TEXT("Quest.Demo"), Quest);
	UDataTable* DocumentTable = NewObject<UDataTable>();
	DocumentTable->RowStruct = FReadableDocumentRow::StaticStruct();
	DocumentTable->AddRow(TEXT("Document.Demo"), FReadableDocumentRow());
	UDataTable* ClueTable = NewObject<UDataTable>();
	ClueTable->RowStruct = FClueDefinitionRow::StaticStruct();
	UDataTable* RuleTable = NewObject<UDataTable>();
	RuleTable->RowStruct = FCommissionRuleSetRow::StaticStruct();
	FCommissionRuleSetRow Rule;
	Rule.QuestID = TEXT("Quest.Demo");
	Rule.MaxPreparationSlots = 3;
	Rule.AllowedPreparationTypes = {ECommissionPreparationType::Item};
	Rule.DefaultOutcomeID = TEXT("Outcome.Default");
	FCommissionBranchRule Default;
	Default.OutcomeID = Rule.DefaultOutcomeID;
	Default.Outcome.OutcomeID = Default.OutcomeID;
	Rule.Branches.Add(Default);
	RuleTable->AddRow(TEXT("Rule.Demo"), Rule);
	UDataTable* DialogueTable = NewObject<UDataTable>();
	DialogueTable->RowStruct = FDialogueNodeRow::StaticStruct();
	UDataTable* SceneTable = NewObject<UDataTable>();
	SceneTable->RowStruct = FNPCSceneRow::StaticStruct();
	UDataTable* InteractionTable = NewObject<UDataTable>();
	InteractionTable->RowStruct = FNPCInteractionSetRow::StaticStruct();
	FNPCInteractionOption Open;
	Open.OptionID = TEXT("Commission");
	Open.ActionType = ENPCInteractionActionType::OpenCommission;
	FNPCInteractionSetRow Interaction;
	Interaction.Options.Add(Open);
	InteractionTable->AddRow(TEXT("Interaction.Mara"), Interaction);

	UQuestContentSubsystem* Content = NewObject<UQuestContentSubsystem>(GameInstance);
	Content->SetTablesForTesting(QuestTable, DocumentTable, ClueTable);
	UClueSubsystem* Clues = NewObject<UClueSubsystem>(GameInstance);
	Clues->SetClueTableForTesting(ClueTable);
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UCommissionSubsystem* Commissions = NewObject<UCommissionSubsystem>(GameInstance);
	Commissions->SetDependenciesForTesting(Content, RuleTable, DialogueTable, SceneTable, Clues, State, Player);
	UDialogueSubsystem* Dialogue = NewObject<UDialogueSubsystem>(GameInstance);
	Dialogue->SetDialogueTableForTesting(DialogueTable);
	Dialogue->SetInteractionTableForTesting(InteractionTable);
	Dialogue->SetCommissionSubsystemForTesting(Commissions);
	Dialogue->OnSpecialInteractionRequested.AddLambda([](ENPCInteractionActionType, ANPCCharacter*) {});

	TestTrue(TEXT("Interaction session opens without a pending commission"), Dialogue->StartNPCInteraction(NPC));
	auto HasOpenCommission = [&]()
	{
		return Dialogue->GetAvailableInteractionOptions().ContainsByPredicate(
			[](const FNPCInteractionOption& Option)
			{
				return Option.ActionType == ENPCInteractionActionType::OpenCommission;
			});
	};
	TestFalse(TEXT("OpenCommission is hidden without a valid pending commission"), HasOpenCommission());
	TestTrue(TEXT("Valid commission can become pending"), Commissions->SetPendingDispatchCommission(TEXT("Quest.Demo")));
	TestTrue(TEXT("OpenCommission appears for an available NPC"), HasOpenCommission());
	NPC->NPCCommissionComponent->SetCommissionState(ENPCCommissionState::Busy);
	TestFalse(TEXT("OpenCommission is hidden when the NPC cannot accept it"), HasOpenCommission());
	NPC->NPCCommissionComponent->SetCommissionState(ENPCCommissionState::Available);
	Dialogue->OnSpecialInteractionRequested.Clear();
	TestFalse(TEXT("OpenCommission is hidden when no UI handler is bound"), HasOpenCommission());
	return true;
}

#endif
