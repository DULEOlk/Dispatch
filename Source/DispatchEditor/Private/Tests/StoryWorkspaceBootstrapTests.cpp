#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryWorkspaceBootstrap.h"

namespace
{
struct FConsoleRegistrationFixture
{
	IConsoleObject* Current = nullptr;
	IConsoleCommand* Created = nullptr;
	int32 RegisterCount = 0;
	int32 UnregisterCount = 0;
};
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
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(Owned, TEXT("StoryWorkspace.Tests"), Access);
	TestEqual(TEXT("Repeated reconcile does not duplicate registration"), Fixture.RegisterCount, 1);

	Fixture.Current = Newer;
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(Owned, TEXT("StoryWorkspace.Tests"), Access);
	TestEqual(TEXT("Stale shutdown does not remove a newer command"), Fixture.UnregisterCount, 0);

	Owned = Newer;
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(Owned, TEXT("StoryWorkspace.Tests"), Access);
	TestEqual(TEXT("Current owner unregisters exactly once"), Fixture.UnregisterCount, 1);
	TestNull(TEXT("Release clears the module-owned pointer"), Owned);
	return true;
}

#endif
