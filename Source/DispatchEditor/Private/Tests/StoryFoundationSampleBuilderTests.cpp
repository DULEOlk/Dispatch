#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionRuleEvaluator.h"
#include "NPC/NPCDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryCommissionPreviewSession.h"
#include "StoryWorkspace/StoryFoundationSampleBuilder.h"

namespace
{
FString MakeSampleFixtureRoot(const TCHAR* Label)
{
	return FString::Printf(
		TEXT("/Game/Developers/StoryFoundationSampleTests/%s_%s"),
		Label,
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleDryRunGraphTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.DryRunGraph",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleDryRunGraphTest::RunTest(const FString& Parameters)
{
	FStoryFoundationSampleBuildOptions Options;
	Options.RootPackagePath = MakeSampleFixtureRoot(TEXT("Graph"));
	Options.DestinationExists = [](const FSoftObjectPath&) { return false; };

	const FStoryFoundationSampleBuildResult Result =
		FStoryFoundationSampleBuilder::DryRun(Options);

	TestTrue(TEXT("Dry run succeeds without saving"), Result.bSuccess);
	TestTrue(TEXT("Dry run has no error"), Result.Error.IsEmpty());
	TestEqual(TEXT("Plan contains the complete thirteen-asset sample"), Result.Assets.Num(), 13);
	TestNotNull(TEXT("Campaign exists"), Result.Graph.Campaign);
	TestNotNull(TEXT("Catalog exists"), Result.Graph.Catalog);
	TestNotNull(TEXT("Episode exists"), Result.Graph.Episode);
	TestNotNull(TEXT("Day exists"), Result.Graph.Day);
	TestEqual(TEXT("Two NPC definitions exist"), Result.Graph.NPCs.Num(), 2);
	TestNotNull(TEXT("Commission exists"), Result.Graph.Commission);
	TestEqual(TEXT("Two clues exist"), Result.Graph.Clues.Num(), 2);
	TestNotNull(TEXT("Inference exists"), Result.Graph.Inference);
	TestEqual(TEXT("Two result dialogues exist"), Result.Graph.ResultDialogues.Num(), 2);
	TestNotNull(TEXT("Letter exists"), Result.Graph.Letter);

	TSet<FSoftObjectPath> UniquePaths;
	for (const FStoryFoundationSampleAssetSpec& Asset : Result.Assets)
	{
		TestTrue(TEXT("Every planned asset has an exact class"), Asset.AssetClass != nullptr);
		TestTrue(TEXT("Every planned asset remains under the requested root"),
			Asset.ObjectPath.ToString().StartsWith(Options.RootPackagePath + TEXT("/")));
		UniquePaths.Add(Asset.ObjectPath);
	}
	TestEqual(TEXT("All planned paths are unique"), UniquePaths.Num(), Result.Assets.Num());

	if (Result.Graph.Catalog != nullptr)
	{
		TArray<TSoftObjectPtr<UObject>> Content;
		Result.Graph.Catalog->GetAllContent(Content);
		TestEqual(TEXT("Catalog registers the ten formal content assets"), Content.Num(), 10);
		TArray<FText> Errors;
		TestTrue(TEXT("Transient Catalog graph validates"), Result.Graph.Catalog->ValidateDefinition(Errors));
	}
	if (Result.Graph.Campaign != nullptr)
	{
		TestTrue(TEXT("Campaign points at the transient Catalog"),
			Result.Graph.Campaign->ContentCatalog == Result.Graph.Catalog);
		TestTrue(TEXT("Campaign starts the sample Episode"),
			Result.Graph.Campaign->StartingEpisode == Result.Graph.Episode);
	}
	if (Result.Graph.Day != nullptr)
	{
		TestEqual(TEXT("Day contains exactly three writing sections"),
			Result.Graph.Day->DailyWriting.Sections.Num(), 3);
		for (const FDailyWritingSection& Section : Result.Graph.Day->DailyWriting.Sections)
		{
			int32 UnconditionalDefaultCount = 0;
			for (const FDailyWritingOption& Option : Section.Options)
			{
				if (Option.bDefaultOption && !Option.Conditions.HasRequirements())
				{
					++UnconditionalDefaultCount;
				}
			}
			TestEqual(TEXT("Each section has exactly one unconditional default"),
				UnconditionalDefaultCount, 1);
		}
	}
	return Result.bSuccess;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleCollisionRefusalTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.CollisionRefusal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleCollisionRefusalTest::RunTest(const FString& Parameters)
{
	FStoryFoundationSampleBuildOptions Options;
	Options.RootPackagePath = MakeSampleFixtureRoot(TEXT("Collision"));
	const FString OccupiedPath = Options.RootPackagePath +
		TEXT("/Commission/DA_Commission_FoundationSample.DA_Commission_FoundationSample");
	Options.DestinationExists = [&OccupiedPath](const FSoftObjectPath& Path)
	{
		return Path.ToString() == OccupiedPath;
	};

	const FStoryFoundationSampleBuildResult Result =
		FStoryFoundationSampleBuilder::DryRun(Options);

	TestFalse(TEXT("Any occupied destination rejects the whole dry run"), Result.bSuccess);
	TestTrue(TEXT("Collision error names the exact occupied path"),
		Result.Error.ToString().Contains(OccupiedPath));
	TestNull(TEXT("Rejected dry run does not build a transient Campaign"), Result.Graph.Campaign);
	TestNull(TEXT("Rejected dry run does not build a transient Catalog"), Result.Graph.Catalog);
	return !Result.bSuccess;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleIntendedDestinationDryRunTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.IntendedDestinationDryRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleIntendedDestinationDryRunTest::RunTest(const FString& Parameters)
{
	const FStoryFoundationSampleBuildResult Result =
		FStoryFoundationSampleBuilder::DryRun();
	TestEqual(TEXT("The intended destination plans all thirteen assets"), Result.Assets.Num(), 13);
	if (Result.bSuccess)
	{
		TestTrue(TEXT("Collision-free intended destination has no error"), Result.Error.IsEmpty());
		return true;
	}
	TestTrue(TEXT("An already-applied destination is refused rather than overwritten"),
		Result.Error.ToString().Contains(TEXT("collision")));
	return !Result.Error.IsEmpty();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleApplyOrchestrationTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.ApplyOrchestration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleApplyOrchestrationTest::RunTest(const FString& Parameters)
{
	FStoryFoundationSampleBuildOptions Options;
	Options.RootPackagePath = MakeSampleFixtureRoot(TEXT("Apply"));
	Options.DestinationExists = [](const FSoftObjectPath&) { return false; };
	int32 CreateCount = 0;
	int32 SaveCount = 0;
	int32 RollbackCount = 0;
	FStoryFoundationSampleApplyOperations Operations;
	Operations.CreateAsset = [&CreateCount](const FStoryFoundationSampleAssetSpec& Spec, FText&)
	{
		++CreateCount;
		return NewObject<UObject>(
			GetTransientPackage(),
			Spec.AssetClass,
			MakeUniqueObjectName(GetTransientPackage(), Spec.AssetClass),
			RF_Transient);
	};
	Operations.SaveAsset = [&SaveCount](UObject*, FText&)
	{
		++SaveCount;
		return true;
	};
	Operations.RollbackCreatedAsset = [&RollbackCount](UObject*, bool, FText&)
	{
		++RollbackCount;
		return true;
	};

	const FStoryFoundationSampleBuildResult Result =
		FStoryFoundationSampleBuilder::Apply(Options, Operations);
	TestTrue(TEXT("Validated plan applies"), Result.bSuccess);
	TestEqual(TEXT("Apply creates exactly thirteen assets"), CreateCount, 13);
	TestEqual(TEXT("Apply saves exactly thirteen assets"), SaveCount, 13);
	TestEqual(TEXT("Successful apply does not roll back"), RollbackCount, 0);
	TestNotNull(TEXT("Applied graph returns the Commission"), Result.Graph.Commission);
	return Result.bSuccess;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleApplyRollbackTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.ApplyRollback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleApplyRollbackTest::RunTest(const FString& Parameters)
{
	FStoryFoundationSampleBuildOptions Options;
	Options.RootPackagePath = MakeSampleFixtureRoot(TEXT("Rollback"));
	Options.DestinationExists = [](const FSoftObjectPath&) { return false; };
	int32 CreateCount = 0;
	int32 SaveCount = 0;
	int32 RollbackCount = 0;
	int32 SavedRollbackCount = 0;
	FStoryFoundationSampleApplyOperations Operations;
	Operations.CreateAsset = [&CreateCount](const FStoryFoundationSampleAssetSpec& Spec, FText&)
	{
		++CreateCount;
		return NewObject<UObject>(
			GetTransientPackage(),
			Spec.AssetClass,
			MakeUniqueObjectName(GetTransientPackage(), Spec.AssetClass),
			RF_Transient);
	};
	Operations.SaveAsset = [&SaveCount](UObject*, FText& Error)
	{
		++SaveCount;
		if (SaveCount == 5)
		{
			Error = FText::FromString(TEXT("forced sample save failure"));
			return false;
		}
		return true;
	};
	Operations.RollbackCreatedAsset = [&RollbackCount, &SavedRollbackCount](UObject*, const bool bWasSaved, FText&)
	{
		++RollbackCount;
		SavedRollbackCount += bWasSaved ? 1 : 0;
		return true;
	};

	const FStoryFoundationSampleBuildResult Result =
		FStoryFoundationSampleBuilder::Apply(Options, Operations);
	TestFalse(TEXT("Save failure rejects the apply"), Result.bSuccess);
	TestEqual(TEXT("All assets are created before the first save"), CreateCount, 13);
	TestEqual(TEXT("Saving stops at the failing asset"), SaveCount, 5);
	TestEqual(TEXT("Every newly created asset is rolled back"), RollbackCount, 13);
	TestEqual(TEXT("Rollback knows exactly which packages were saved"), SavedRollbackCount, 4);
	TestTrue(TEXT("Apply reports the original save failure"),
		Result.Error.ToString().Contains(TEXT("forced sample save failure")));
	return !Result.bSuccess;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleCommandContractTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.CommandContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleCommandContractTest::RunTest(const FString& Parameters)
{
	TArray<FString> ApplyCommands = {
		FString(FStoryFoundationSampleBuilder::ApplyCommandName()) + TEXT(";Quit")};
	TestTrue(TEXT("Deferred Apply command requests exit normalization"),
		FStoryFoundationSampleBuilder::NormalizeDeferredCommand(
			ApplyCommands, FStoryFoundationSampleBuilder::ApplyCommandName()));
	TestEqual(TEXT("Apply normalization preserves the exact command and Quit"), ApplyCommands.Num(), 2);
	if (ApplyCommands.Num() == 2)
	{
		TestEqual(TEXT("Apply command remains exact"), ApplyCommands[0],
			FString(FStoryFoundationSampleBuilder::ApplyCommandName()));
		TestEqual(TEXT("Apply normalization preserves Quit"), ApplyCommands[1], FString(TEXT("Quit")));
	}

	TArray<FString> DryRunCommands = {
		FString(FStoryFoundationSampleBuilder::DryRunCommandName()) + TEXT(";Quit")};
	TestTrue(TEXT("Deferred dry-run command requests exit normalization"),
		FStoryFoundationSampleBuilder::NormalizeDeferredCommand(
			DryRunCommands, FStoryFoundationSampleBuilder::DryRunCommandName()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleReloadedAssetsTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.ReloadedAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleReloadedAssetsTest::RunTest(const FString& Parameters)
{
	UStoryCampaignDefinition* Campaign = LoadObject<UStoryCampaignDefinition>(
		nullptr,
		TEXT("/Game/Developers/StoryDataFoundationSample/Campaign/DA_Campaign_FoundationSample.DA_Campaign_FoundationSample"));
	UStoryContentCatalog* Catalog = LoadObject<UStoryContentCatalog>(
		nullptr,
		TEXT("/Game/Developers/StoryDataFoundationSample/Catalog/DA_Catalog_FoundationSample.DA_Catalog_FoundationSample"));
	UCommissionDefinition* Commission = LoadObject<UCommissionDefinition>(
		nullptr,
		TEXT("/Game/Developers/StoryDataFoundationSample/Commission/DA_Commission_FoundationSample.DA_Commission_FoundationSample"));
	UNPCDefinition* NPC = LoadObject<UNPCDefinition>(
		nullptr,
		TEXT("/Game/Developers/StoryDataFoundationSample/NPC/DA_NPC_FoundationScout.DA_NPC_FoundationScout"));
	if (!TestNotNull(TEXT("Fresh process loads the sample Campaign"), Campaign)
		|| !TestNotNull(TEXT("Fresh process loads the sample Catalog"), Catalog)
		|| !TestNotNull(TEXT("Fresh process loads the sample Commission"), Commission)
		|| !TestNotNull(TEXT("Fresh process loads the sample NPC"), NPC))
	{
		return false;
	}

	TArray<FText> Errors;
	TestTrue(TEXT("Reloaded Catalog validates"), Catalog->ValidateDefinition(Errors));
	Errors.Reset();
	TestTrue(TEXT("Reloaded Campaign validates"), Campaign->ValidateDefinition(Errors));
	TestTrue(TEXT("Reloaded Campaign owns the reloaded Catalog"), Campaign->ContentCatalog == Catalog);

	Commission->GetPackage()->SetDirtyFlag(false);
	NPC->GetPackage()->SetDirtyFlag(false);
	FStoryCommissionPreviewAssetEntry Entry;
	Entry.Commission = Commission;
	Entry.NPC = NPC;
	UStoryCommissionPreviewSession* Session = NewObject<UStoryCommissionPreviewSession>();
	FText PreviewError;
	TestTrue(TEXT("Reloaded formal DA pair initializes isolated Commission preview"),
		Session->Initialize(true, {Entry}, PreviewError));
	TestEqual(TEXT("Reloaded preview exposes one transient Commission"),
		Session->GetCommissions().Num(), 1);
	Session->Reset();
	TestFalse(TEXT("Reloaded preview never dirties the Commission source package"),
		Commission->GetPackage()->IsDirty());
	TestFalse(TEXT("Reloaded preview never dirties the NPC source package"),
		NPC->GetPackage()->IsDirty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryFoundationSampleDispatchBranchesTest,
	"Dispatch.Editor.StoryWorkspace.FoundationSample.DispatchBranches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryFoundationSampleDispatchBranchesTest::RunTest(const FString& Parameters)
{
	FStoryFoundationSampleBuildOptions Options;
	Options.RootPackagePath = MakeSampleFixtureRoot(TEXT("Branches"));
	Options.DestinationExists = [](const FSoftObjectPath&) { return false; };
	const FStoryFoundationSampleBuildResult Result =
		FStoryFoundationSampleBuilder::DryRun(Options);
	if (!TestTrue(TEXT("Sample graph is available"), Result.bSuccess)
		|| !TestNotNull(TEXT("Sample Commission is available"), Result.Graph.Commission)
		|| !TestNotNull(TEXT("Sample Inference is available"), Result.Graph.Inference))
	{
		return false;
	}

	const FCommissionRuleSetRow Rules = Result.Graph.Commission->BuildRuleSet();
	FCommissionEvaluationContext Context;
	Context.CommissionID = Result.Graph.Commission->CommissionID;
	Context.NPCID = Result.Graph.NPCs[0]->NPCID;
	Context.BodyState = Result.Graph.NPCs[0]->InitialBodyState;
	Context.TrustLevel = Result.Graph.NPCs[0]->InitialTrustLevel;
	FCommissionEvaluation Evaluation;
	FString Error;
	TestTrue(TEXT("Dispatch without investigation still evaluates"),
		FCommissionRuleEvaluator::Evaluate(Rules, Context, Evaluation, Error));
	TestEqual(TEXT("Dispatch without investigation uses the default outcome"),
		Evaluation.OutcomeID, Result.Graph.Commission->DefaultOutcomeID);

	Context.ClueIDs.Add(Result.Graph.Clues[0]->ClueID);
	Context.ClueIDs.Add(Result.Graph.Clues[1]->ClueID);
	Context.LeadIDs.Add(Result.Graph.Inference->InferenceID);
	FCommissionPreparationRef InferencePreparation;
	InferencePreparation.Type = ECommissionPreparationType::Clue;
	InferencePreparation.ContentID = Result.Graph.Inference->InferenceID;
	Context.Preparations.Add(InferencePreparation);
	Evaluation = FCommissionEvaluation();
	Error.Reset();
	TestTrue(TEXT("Dispatch after inference and preparation evaluates"),
		FCommissionRuleEvaluator::Evaluate(Rules, Context, Evaluation, Error));
	TestEqual(TEXT("Inference and preparation select the alternate outcome"),
		Evaluation.OutcomeID, FName(TEXT("Outcome.Foundation.Prepared")));
	return true;
}

#endif
