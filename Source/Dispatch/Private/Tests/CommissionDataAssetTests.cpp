#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Items/NoticeBoard.h"
#include "Misc/AutomationTest.h"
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

#endif
