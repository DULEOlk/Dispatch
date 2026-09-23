#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Items/NoticeBoard.h"
#include "Misc/AutomationTest.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/LetterDefinition.h"
#include "UObject/UnrealType.h"

namespace Dispatch::CommissionDataAssetTests
{
FCommissionBranchRule MakeDefaultBranch(const FName OutcomeID)
{
	FCommissionBranchRule Branch;
	Branch.OutcomeID = OutcomeID;
	Branch.Outcome.OutcomeID = OutcomeID;
	Branch.Outcome.ResultGrade = ECommissionResultGrade::Failure;
	return Branch;
}

UCommissionDefinition* MakeValidDefinition()
{
	UCommissionDefinition* Definition = NewObject<UCommissionDefinition>();
	Definition->CommissionID = TEXT("Commission.Test");
	Definition->Display.QuestTitle = FText::FromString(TEXT("Test Commission"));
	Definition->Display.QuestSummary = FText::FromString(TEXT("Summary"));
	Definition->Display.QuestDescription = FText::FromString(TEXT("Description"));
	Definition->MaxPreparationSlots = 3;
	Definition->AllowedPreparationTypes = {
		ECommissionPreparationType::Item,
		ECommissionPreparationType::Clue,
		ECommissionPreparationType::Evidence
	};
	Definition->DefaultOutcomeID = TEXT("Outcome.Default");
	Definition->Branches.Add(MakeDefaultBranch(Definition->DefaultOutcomeID));
	return Definition;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDataAssetValidationTest,
	"Dispatch.Commission.DataAsset.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDataAssetValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionDataAssetTests;

	TestTrue(TEXT("Commission definitions are Primary DataAssets"),
		UCommissionDefinition::StaticClass()->IsChildOf(UPrimaryDataAsset::StaticClass()));

	UCommissionDefinition* Definition = MakeValidDefinition();
	FString Error;
	TestTrue(TEXT("Complete commission asset validates"), Definition->ValidateDefinition(Error));
	TestTrue(TEXT("Successful validation has no diagnostic"), Error.IsEmpty());

	const FCommissionRuleSetRow Rules = Definition->BuildRuleSet();
	TestEqual(TEXT("Rule set keeps the authoritative commission ID"), Rules.QuestID, Definition->CommissionID);
	TestEqual(TEXT("Rule set keeps the default outcome"), Rules.DefaultOutcomeID, Definition->DefaultOutcomeID);
	TestEqual(TEXT("Rule set keeps configured branches"), Rules.Branches.Num(), 1);

	Definition->Branches.Add(MakeDefaultBranch(Definition->DefaultOutcomeID));
	TestFalse(TEXT("Duplicate outcome IDs are rejected"), Definition->ValidateDefinition(Error));
	TestFalse(TEXT("Validation failure contains a diagnostic"), Error.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDataAssetPresentationBoundaryTest,
	"Dispatch.Commission.DataAsset.PresentationBoundary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDataAssetPresentationBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionDataAssetTests;

	const UScriptStruct* PresentationStruct = FCommissionPresentation::StaticStruct();
	TestNotNull(TEXT("Commission presentation is a reflected authoring type"), PresentationStruct);
	TestNull(
		TEXT("Commission presentation does not contain runtime quest state"),
		PresentationStruct
			? FindFProperty<FProperty>(PresentationStruct, TEXT("QuestState"))
			: nullptr);

	UCommissionDefinition* LegacyDefinition = MakeValidDefinition();
	LegacyDefinition->Display.QuestTitle = FText::FromString(TEXT("Legacy title"));
	LegacyDefinition->Display.QuestSummary = FText::FromString(TEXT("Legacy summary"));
	const FCommissionPresentation LegacyPresentation = LegacyDefinition->GetResolvedPresentation();
	TestEqual(
		TEXT("Legacy-only assets retain their visible title during migration"),
		LegacyPresentation.Title.ToString(),
		FString(TEXT("Legacy title")));
	TestEqual(
		TEXT("Legacy-only assets retain their visible summary during migration"),
		LegacyPresentation.Summary.ToString(),
		FString(TEXT("Legacy summary")));

	UCommissionDefinition* FormalDefinition = MakeValidDefinition();
	FormalDefinition->Display.QuestTitle = FText::FromString(TEXT("Stale legacy title"));
	FormalDefinition->Presentation.Title = FText::FromString(TEXT("Formal title"));
	FormalDefinition->Presentation.Summary = FText::FromString(TEXT("Formal summary"));
	FormalDefinition->Presentation.Description = FText::FromString(TEXT("Formal description"));
	const FCommissionPresentation FormalPresentation = FormalDefinition->GetResolvedPresentation();
	TestEqual(
		TEXT("Formal presentation wins when both formats are populated"),
		FormalPresentation.Title.ToString(),
		FString(TEXT("Formal title")));
	TestEqual(
		TEXT("Formal presentation keeps its own description"),
		FormalPresentation.Description.ToString(),
		FString(TEXT("Formal description")));
	TestEqual(
		TEXT("Story content display name uses the resolved formal presentation"),
		FormalDefinition->GetStoryContentDisplayName().ToString(),
		FString(TEXT("Formal title")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDataAssetNoticeBoardTest,
	"Dispatch.Commission.DataAsset.NoticeBoard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDataAssetNoticeBoardTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionDataAssetTests;

	ANoticeBoard* Board = NewObject<ANoticeBoard>();
	UCommissionDefinition* Definition = MakeValidDefinition();
	TestTrue(TEXT("Notice board accepts a direct commission asset"),
		Board->SetCommissionSlot(0, Definition, EQuestState::Available));
	TestEqual(TEXT("Notice derives the stable ID from the asset"),
		Board->QuestList[0].QuestID, Definition->CommissionID);
	TestEqual(TEXT("Notice derives the title from the asset"),
		Board->QuestList[0].Title.ToString(), FString(TEXT("Test Commission")));
	TestFalse(TEXT("Notice rejects a missing commission asset"),
		Board->SetCommissionSlot(1, nullptr, EQuestState::Available));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCommissionDataAssetTypedOutcomeReferencesTest,
	"Dispatch.Commission.DataAsset.TypedOutcomeReferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionDataAssetTypedOutcomeReferencesTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::CommissionDataAssetTests;
	UCommissionDefinition* Definition = MakeValidDefinition();
	FCommissionOutcome& Outcome = Definition->Branches[0].Outcome;
	Outcome.GrantedClueIDs.Add(TEXT("Clue.Legacy"));
	TArray<FName> ResolvedIDs;
	Outcome.GetResolvedGrantedClueIDs(ResolvedIDs);
	TestEqual(TEXT("Legacy granted clue IDs remain readable during migration"),
		ResolvedIDs, TArray<FName>({TEXT("Clue.Legacy")}));

	UClueDefinition* FormalClue = NewObject<UClueDefinition>();
	FormalClue->ClueID = TEXT("Clue.Formal");
	FormalClue->Title = FText::FromString(TEXT("Formal clue"));
	Outcome.GrantedClues.Add(FormalClue);
	Outcome.GetResolvedGrantedClueIDs(ResolvedIDs);
	TestEqual(TEXT("Typed clue asset identity overrides stale legacy granted IDs"),
		ResolvedIDs, TArray<FName>({FormalClue->ClueID}));

	TArray<TSoftObjectPtr<UObject>> DirectReferences;
	Definition->GetDirectStoryContentReferences(DirectReferences);
	TestTrue(TEXT("Commission exposes typed outcome clues to Catalog discovery"),
		DirectReferences.ContainsByPredicate([FormalClue](const TSoftObjectPtr<UObject>& Reference)
		{
			return Reference.Get() == FormalClue;
		}));

	Outcome.GrantedClues.Add(nullptr);
	FString Error;
	TestFalse(TEXT("Null entries in the authoritative typed clue list are rejected"),
		Definition->ValidateDefinition(Error));

	UDialogueDefinition* LegacyDialogue = NewObject<UDialogueDefinition>();
	UDialogueDefinition* FormalDialogue = NewObject<UDialogueDefinition>();
	ULetterDefinition* LegacyLetter = NewObject<ULetterDefinition>();
	ULetterDefinition* FormalLetter = NewObject<ULetterDefinition>();
	Outcome.ReturnDialogue = LegacyDialogue;
	Outcome.ResultLetter = LegacyLetter;
	Outcome.ReturnDialogueReference = FormalDialogue;
	Outcome.ResultLetterReference = FormalLetter;
	TestEqual(TEXT("Formal soft dialogue reference overrides the deprecated hard reference"),
		Outcome.LoadResolvedReturnDialogue(), FormalDialogue);
	TestEqual(TEXT("Formal soft letter reference overrides the deprecated hard reference"),
		Outcome.LoadResolvedResultLetter(), FormalLetter);
	return true;
}

#endif
