#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/DataAsset.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryWorkspaceBootstrap.h"
#include "UObject/UObjectGlobals.h"

namespace
{
struct FConsoleRegistrationFixture
{
	IConsoleObject* Current = nullptr;
	IConsoleCommand* Created = nullptr;
	bool bCurrentRecognized = true;
	int32 RegisterCount = 0;
	int32 UnregisterCount = 0;
};

FString MakeBootstrapFixtureRoot(const TCHAR* Label)
{
	return FString::Printf(
		TEXT("/Game/Developers/StoryWorkspaceTests/%s_%s"),
		Label,
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
}

template <typename AssetType>
AssetType* MakeBootstrapFixtureAsset(const FString& PackageName, const TCHAR* AssetName)
{
	UPackage* Package = CreatePackage(*PackageName);
	AssetType* Asset = NewObject<AssetType>(
		Package, AssetName, RF_Public | RF_Standalone | RF_Transactional);
	FAssetRegistryModule::AssetCreated(Asset);
	return Asset;
}

void CleanupBootstrapFixtureAsset(UObject* Asset)
{
	if (Asset != nullptr)
	{
		FStoryWorkspaceBootstrap::CleanupCreatedAssetForTesting(Asset, false);
	}
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceBootstrapCreatesCanonicalAssetsTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.CreatesCanonicalAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceBootstrapCreatesCanonicalAssetsTest::RunTest(const FString& Parameters)
{
	const FStoryWorkspaceBootstrap::FCreateResult FirstResult =
		FStoryWorkspaceBootstrap::CreateDemoAssets();
	const FStoryWorkspaceBootstrap::FCreateResult SecondResult =
		FStoryWorkspaceBootstrap::CreateDemoAssets();
	const FStoryWorkspaceBootstrap::FCreateResult& Result = FirstResult;
	TestTrue(TEXT("Demo bootstrap succeeds"), Result.bSuccess);
	TestNotNull(TEXT("Demo Catalog is returned"), Result.Catalog);
	TestNotNull(TEXT("Demo Campaign is returned"), Result.Campaign);
	if (Result.Catalog != nullptr)
	{
		TestEqual(TEXT("Demo Catalog uses the exact object path"),
			Result.Catalog->GetPathName(),
			FString(FStoryWorkspaceBootstrap::DemoCatalogObjectPath()));
		TestTrue(TEXT("Demo Catalog has the exact runtime class"),
			Result.Catalog->IsA(UStoryContentCatalog::StaticClass()));
	}
	if (Result.Campaign != nullptr)
	{
		TestEqual(TEXT("Demo Campaign uses the exact object path"),
			Result.Campaign->GetPathName(),
			FString(FStoryWorkspaceBootstrap::DemoCampaignObjectPath()));
		TestTrue(TEXT("Demo Campaign has the exact runtime class"),
			Result.Campaign->IsA(UStoryCampaignDefinition::StaticClass()));
		TestEqual(TEXT("Demo Campaign receives the stable identity"),
			Result.Campaign->CampaignID, FName(TEXT("Campaign.Demo")));
		TestTrue(TEXT("Demo Campaign links the returned Catalog"),
			Result.Campaign->ContentCatalog == Result.Catalog);
		TestTrue(TEXT("Demo Campaign has no invented Episodes"), Result.Campaign->Episodes.IsEmpty());
		TestNull(TEXT("Demo Campaign has no invented StartingEpisode"), Result.Campaign->StartingEpisode);
		TestTrue(TEXT("Demo Campaign has no invented RootStateTree"), Result.Campaign->RootStateTree.IsNull());
	}
	if (Result.Catalog != nullptr)
	{
		TArray<TSoftObjectPtr<UObject>> Content;
		Result.Catalog->GetAllContent(Content);
		TestTrue(TEXT("Demo Catalog has no invented content"), Content.IsEmpty());
	}
	TestTrue(TEXT("Second bootstrap succeeds"), SecondResult.bSuccess);
	TestTrue(TEXT("Second bootstrap returns the same Catalog pointer"),
		SecondResult.Catalog == Result.Catalog);
	TestTrue(TEXT("Second bootstrap returns the same Campaign pointer"),
		SecondResult.Campaign == Result.Campaign);
	TestFalse(TEXT("Second bootstrap performs no modification"), SecondResult.bModified);
	return Result.bSuccess;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceConsoleCommandOwnershipTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.ConsoleCommandOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceConsoleCommandOwnershipTest::RunTest(const FString& Parameters)
{
	FConsoleRegistrationFixture Fixture;
	IConsoleCommand* Owned = nullptr;
	IConsoleCommand* Created = reinterpret_cast<IConsoleCommand*>(static_cast<UPTRINT>(1));
	IConsoleCommand* Newer = reinterpret_cast<IConsoleCommand*>(static_cast<UPTRINT>(2));
	Fixture.Created = Created;
	const FStoryWorkspaceConsoleCommandRegistryAccess Access = {
		[&Fixture](const TCHAR*) { return Fixture.Current; },
		[&Fixture](const IConsoleObject*) { return Fixture.bCurrentRecognized; },
		[&Fixture](const TCHAR*)
		{
			++Fixture.RegisterCount;
			Fixture.Current = Fixture.Created;
			return Fixture.Created;
		},
		[&Fixture](IConsoleObject* Object)
		{
			++Fixture.UnregisterCount;
			if (Fixture.Current == Object)
			{
				Fixture.Current = nullptr;
			}
		}};

	FStoryWorkspaceConsoleCommandRegistration::Reconcile(Owned, TEXT("StoryWorkspace.Tests"), Access);
	TestTrue(TEXT("Registration claims the command it created"), Owned == Created);
	TestEqual(TEXT("First reconcile registers once"), Fixture.RegisterCount, 1);

	// Simulate a hot reload: the new module replaces the stale exact command,
	// then the old module shuts down after the handoff.
	IConsoleCommand* OldOwned = Owned;
	IConsoleCommand* NewOwned = nullptr;
	Fixture.Created = Newer;
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(NewOwned, TEXT("StoryWorkspace.Tests"), Access);
	TestTrue(TEXT("A new module replaces the stale command"), NewOwned == Newer);
	TestEqual(TEXT("Hot reload unregisters the stale command once"), Fixture.UnregisterCount, 1);
	TestEqual(TEXT("Hot reload registers the new command once"), Fixture.RegisterCount, 2);
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(OldOwned, TEXT("StoryWorkspace.Tests"), Access);
	TestEqual(TEXT("Old shutdown does not remove the newer command"), Fixture.UnregisterCount, 1);
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(NewOwned, TEXT("StoryWorkspace.Tests"), Access);
	TestEqual(TEXT("New owner unregisters exactly once"), Fixture.UnregisterCount, 2);
	TestNull(TEXT("Release clears the module-owned pointer"), NewOwned);

	IConsoleCommand* ForeignOwned = nullptr;
	Fixture.Current = reinterpret_cast<IConsoleObject*>(static_cast<UPTRINT>(3));
	Fixture.bCurrentRecognized = false;
	Fixture.Created = Created;
	const bool bForeignReconciled = FStoryWorkspaceConsoleCommandRegistration::Reconcile(
		ForeignOwned, TEXT("StoryWorkspace.Tests"), Access);
	TestFalse(TEXT("Foreign command is rejected by reconciliation"), bForeignReconciled);
	TestNull(TEXT("Foreign command leaves the new module unowned"), ForeignOwned);
	TestEqual(TEXT("Foreign command is not unregistered"), Fixture.UnregisterCount, 2);
	TestEqual(TEXT("Foreign command does not trigger registration"), Fixture.RegisterCount, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceDeferredCommandNormalizationTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.DeferredCommandNormalization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceDeferredCommandNormalizationTest::RunTest(const FString& Parameters)
{
	TArray<FString> Commands = { TEXT("StoryWorkspace.CreateDemoAssets;Quit") };
	FStoryWorkspaceBootstrap::NormalizeDeferredCommands(Commands);
	TestEqual(TEXT("Semicolon invocation is normalized to the exact command"), Commands.Num(), 2);
	if (Commands.Num() == 2)
	{
		TestEqual(TEXT("Normalized command keeps the exact registered name"),
			Commands[0], FString(TEXT("StoryWorkspace.CreateDemoAssets")));
		TestEqual(TEXT("Normalized command preserves Quit"), Commands[1], FString(TEXT("Quit")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceParameterizedBootstrapTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.ParameterizedOrchestration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceParameterizedBootstrapTest::RunTest(const FString& Parameters)
{
	const FString Root = MakeBootstrapFixtureRoot(TEXT("Orchestration"));
	const FStoryWorkspaceBootstrapPaths Paths = {
		Root / TEXT("Catalog.Catalog"),
		Root / TEXT("Campaign.Campaign")};
	int32 SaveCount = 0;
	FStoryWorkspaceBootstrapOperations Operations;
	Operations.SaveAsset = [&SaveCount](UObject*, FText&)
	{
		++SaveCount;
		return true;
	};

	const FStoryWorkspaceBootstrap::FCreateResult First =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths, Operations);
	TestTrue(TEXT("Parameterized bootstrap creates both fixture assets"), First.bSuccess);
	TestTrue(TEXT("Parameterized bootstrap creates the Catalog"), First.bCreatedCatalog);
	TestTrue(TEXT("Parameterized bootstrap creates the Campaign"), First.bCreatedCampaign);
	TestEqual(TEXT("New Campaign receives the stable identity"),
		First.Campaign != nullptr ? First.Campaign->CampaignID : NAME_None,
		FName(TEXT("Campaign.Demo")));
	TestTrue(TEXT("New Campaign links the Catalog"),
		First.Campaign != nullptr && First.Campaign->ContentCatalog == First.Catalog);
	TestTrue(TEXT("New Campaign has no invented Episodes"),
		First.Campaign != nullptr && First.Campaign->Episodes.IsEmpty());
	TestNull(TEXT("New Campaign has no invented StartingEpisode"),
		First.Campaign != nullptr ? First.Campaign->StartingEpisode.Get() : nullptr);
	TestTrue(TEXT("New Campaign has no invented RootStateTree"),
		First.Campaign != nullptr && First.Campaign->RootStateTree.IsNull());
	if (First.Catalog != nullptr)
	{
		TArray<TSoftObjectPtr<UObject>> Content;
		First.Catalog->GetAllContent(Content);
		TestTrue(TEXT("New Catalog has no invented content"), Content.IsEmpty());
	}

	const int32 SaveCountAfterFirst = SaveCount;
	const FStoryWorkspaceBootstrap::FCreateResult Second =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths, Operations);
	TestTrue(TEXT("Second parameterized bootstrap succeeds"), Second.bSuccess);
	TestTrue(TEXT("Second run returns the same Catalog"), Second.Catalog == First.Catalog);
	TestTrue(TEXT("Second run returns the same Campaign"), Second.Campaign == First.Campaign);
	TestFalse(TEXT("Second run reports no modification"), Second.bModified);
	TestEqual(TEXT("Second run performs no save"), SaveCount, SaveCountAfterFirst);

	CleanupBootstrapFixtureAsset(First.Campaign);
	CleanupBootstrapFixtureAsset(First.Catalog);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceBootstrapPreservesExistingCampaignTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.PreservesExistingCampaign",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceBootstrapPreservesExistingCampaignTest::RunTest(const FString& Parameters)
{
	const FString Root = MakeBootstrapFixtureRoot(TEXT("Existing"));
	const FStoryWorkspaceBootstrapPaths Paths = {
		Root / TEXT("Catalog.Catalog"),
		Root / TEXT("Campaign.Campaign")};
	UStoryContentCatalog* Catalog = MakeBootstrapFixtureAsset<UStoryContentCatalog>(Root / TEXT("Catalog"), TEXT("Catalog"));
	UStoryCampaignDefinition* Campaign = MakeBootstrapFixtureAsset<UStoryCampaignDefinition>(Root / TEXT("Campaign"), TEXT("Campaign"));
	Campaign->CampaignID = TEXT("Campaign.Authored");
	Campaign->StartingEntryID = TEXT("Authored.Entry");
	Campaign->ContentCatalog = nullptr;
	Campaign->GetPackage()->SetDirtyFlag(true);
	FStoryWorkspaceBootstrapOperations FailingOperations;
	FailingOperations.SaveAsset = [](UObject* Asset, FText& Error)
	{
		if (Asset->IsA(UStoryCampaignDefinition::StaticClass()))
		{
			Error = FText::FromString(TEXT("forced campaign save failure"));
			return false;
		}
		return true;
	};

	const FStoryWorkspaceBootstrap::FCreateResult Failed =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths, FailingOperations);
	TestFalse(TEXT("Forced Campaign save failure is reported"), Failed.bSuccess);
	TestTrue(TEXT("Existing Catalog remains untouched"), Campaign->ContentCatalog == nullptr);
	TestEqual(TEXT("Existing Campaign ID survives failure"), Campaign->CampaignID, FName(TEXT("Campaign.Authored")));
	TestEqual(TEXT("Existing Campaign entry survives failure"), Campaign->StartingEntryID, FName(TEXT("Authored.Entry")));
	TestTrue(TEXT("Already-dirty Campaign dirty state is restored"), Campaign->GetPackage()->IsDirty());

	FStoryWorkspaceBootstrapOperations NoOpOperations;
	NoOpOperations.SaveAsset = [](UObject*, FText&) { return true; };
	const FStoryWorkspaceBootstrap::FCreateResult Filled =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths, NoOpOperations);
	TestTrue(TEXT("Existing null Catalog can be filled"), Filled.bSuccess && Campaign->ContentCatalog == Catalog);

	UStoryContentCatalog* DifferentCatalog = MakeBootstrapFixtureAsset<UStoryContentCatalog>(Root / TEXT("Different"), TEXT("Different"));
	Campaign->ContentCatalog = DifferentCatalog;
	const FStoryWorkspaceBootstrap::FCreateResult Preserved =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths, NoOpOperations);
	TestTrue(TEXT("Existing different Catalog is preserved"), Preserved.bSuccess && Campaign->ContentCatalog == DifferentCatalog);
	TestTrue(TEXT("Different Catalog produces a warning"), Preserved.Warnings.Num() == 1);

	CleanupBootstrapFixtureAsset(DifferentCatalog);
	CleanupBootstrapFixtureAsset(Campaign);
	CleanupBootstrapFixtureAsset(Catalog);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceBootstrapRollbackCleanupTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.RollbackCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceBootstrapRollbackCleanupTest::RunTest(const FString& Parameters)
{
	const FString Root = MakeBootstrapFixtureRoot(TEXT("Rollback"));
	const FStoryWorkspaceBootstrapPaths Paths = {
		Root / TEXT("Catalog.Catalog"),
		Root / TEXT("Campaign.Campaign")};
	FStoryWorkspaceBootstrapOperations Operations;
	Operations.SaveAsset = [](UObject* Asset, FText& Error)
	{
		if (Asset->IsA(UStoryCampaignDefinition::StaticClass()))
		{
			Error = FText::FromString(TEXT("forced campaign save failure after Catalog save"));
			return false;
		}
		return FStoryWorkspaceBootstrap::SaveAssetPackageForTesting(Asset, Error);
	};

	const FStoryWorkspaceBootstrap::FCreateResult Result =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths, Operations);
	TestFalse(TEXT("Forced failure returns no success"), Result.bSuccess);
	const FString CatalogPackage = FPackageName::ObjectPathToPackageName(Paths.CatalogObjectPath);
	const FString CatalogFilename = FPackageName::LongPackageNameToFilename(
		CatalogPackage, FPackageName::GetAssetPackageExtension());
	TestFalse(TEXT("Saved new Catalog file is removed on rollback"), FPaths::FileExists(CatalogFilename));
	TestFalse(TEXT("Rolled-back Catalog is absent from the Asset Registry"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(
			FSoftObjectPath(Paths.CatalogObjectPath)).IsValid());
	CollectGarbage(RF_NoFlags);
	TestNull(TEXT("Rolled-back Catalog package is not loaded"), FindPackage(nullptr, *CatalogPackage));

	const FString CatalogFailureRoot = MakeBootstrapFixtureRoot(TEXT("CatalogSaveFailure"));
	const FStoryWorkspaceBootstrapPaths CatalogFailurePaths = {
		CatalogFailureRoot / TEXT("Catalog.Catalog"),
		CatalogFailureRoot / TEXT("Campaign.Campaign")};
	FStoryWorkspaceBootstrapOperations CatalogFailingOperations;
	CatalogFailingOperations.SaveAsset = [](UObject*, FText& Error)
	{
		Error = FText::FromString(TEXT("forced Catalog save failure"));
		return false;
	};
	const FStoryWorkspaceBootstrap::FCreateResult CatalogFailure =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(CatalogFailurePaths, CatalogFailingOperations);
	TestFalse(TEXT("Forced Catalog save failure is reported"), CatalogFailure.bSuccess);
	const FString CatalogFailurePackage = FPackageName::ObjectPathToPackageName(
		CatalogFailurePaths.CatalogObjectPath);
	const FString CatalogFailureFilename = FPackageName::LongPackageNameToFilename(
		CatalogFailurePackage, FPackageName::GetAssetPackageExtension());
	TestFalse(TEXT("Catalog-save failure leaves no Catalog file"), FPaths::FileExists(CatalogFailureFilename));
	TestFalse(TEXT("Catalog-save failure leaves no registry Catalog"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(
			FSoftObjectPath(CatalogFailurePaths.CatalogObjectPath)).IsValid());
	CollectGarbage(RF_NoFlags);
	TestNull(TEXT("Catalog-save failure unloads the exact Catalog package"),
		FindPackage(nullptr, *CatalogFailurePackage));

	const FString DeleteFailureRoot = MakeBootstrapFixtureRoot(TEXT("DeleteFailure"));
	const FStoryWorkspaceBootstrapPaths DeleteFailurePaths = {
		DeleteFailureRoot / TEXT("Catalog.Catalog"),
		DeleteFailureRoot / TEXT("Campaign.Campaign")};
	FStoryWorkspaceBootstrapOperations DeleteFailingOperations;
	DeleteFailingOperations.SaveAsset = Operations.SaveAsset;
	DeleteFailingOperations.DeletePackageFile = [](const FString&, FText& Error)
	{
		Error = FText::FromString(TEXT("forced exact package delete failure"));
		return false;
	};
	const FStoryWorkspaceBootstrap::FCreateResult DeleteFailure =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(DeleteFailurePaths, DeleteFailingOperations);
	TestFalse(TEXT("Exact delete failure is reported"), DeleteFailure.bSuccess);
	TestTrue(TEXT("Delete failure reports cleanup details"),
		DeleteFailure.Error.ToString().Contains(TEXT("delete failure")));
	const FString DeleteFailureCatalogPackage = FPackageName::ObjectPathToPackageName(
		DeleteFailurePaths.CatalogObjectPath);
	const FString DeleteFailureCatalogFilename = FPackageName::LongPackageNameToFilename(
		DeleteFailureCatalogPackage, FPackageName::GetAssetPackageExtension());
	TestTrue(TEXT("Delete failure preserves the exact saved file"),
		FPaths::FileExists(DeleteFailureCatalogFilename));
	TestTrue(TEXT("Delete failure preserves the in-memory Catalog"), DeleteFailure.Catalog != nullptr);
	FAssetRegistryModule::TickAssetRegistry(-1.0f);
	FAssetRegistryModule::GetRegistry().WaitForCompletion();
	FAssetRegistryModule::TickAssetRegistry(-1.0f);
	TestTrue(TEXT("Delete failure preserves the registry Catalog"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(
			FSoftObjectPath(DeleteFailurePaths.CatalogObjectPath)).IsValid());
	FStoryWorkspaceBootstrap::CleanupCreatedAssetForTesting(DeleteFailure.Campaign, false);
	FStoryWorkspaceBootstrap::CleanupCreatedAssetForTesting(DeleteFailure.Catalog, true);
	IFileManager::Get().Delete(*DeleteFailureCatalogFilename, false, true, false);
	CollectGarbage(RF_NoFlags);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceBootstrapWrongClassDestinationTest,
	"Dispatch.Editor.StoryWorkspace.Bootstrap.WrongClassDestination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceBootstrapWrongClassDestinationTest::RunTest(const FString& Parameters)
{
	const FString Root = MakeBootstrapFixtureRoot(TEXT("WrongClass"));
	const FStoryWorkspaceBootstrapPaths Paths = {
		Root / TEXT("Catalog.Catalog"),
		Root / TEXT("Campaign.Campaign")};
	UStoryContentCatalog* Wrong = MakeBootstrapFixtureAsset<UStoryContentCatalog>(Root / TEXT("Campaign"), TEXT("Campaign"));
	const FStoryWorkspaceBootstrap::FCreateResult Result =
		FStoryWorkspaceBootstrap::CreateAssetsAtPaths(Paths);
	TestFalse(TEXT("Wrong-class destination fails clearly"), Result.bSuccess);
	TestTrue(TEXT("Wrong-class destination is not replaced"),
		StaticFindObject(UObject::StaticClass(), nullptr, *Paths.CampaignObjectPath) == Wrong);
	CleanupBootstrapFixtureAsset(Wrong);
	return true;
}

#endif
