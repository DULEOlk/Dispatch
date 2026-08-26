#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Modules/ModuleManager.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace Dispatch::StoryWorkspace::Tests
{
const FString ItemUnavailableMessage = TEXT("物品尚未迁移为正式 Definition");

FString MakeFixtureRoot(const TCHAR* TestName)
{
	return FString::Printf(
		TEXT("/Game/Developers/StoryWorkspaceTests/%s_%s"),
		TestName,
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
}

template <typename AssetType>
AssetType* CreateFixtureAsset(const FString& PackageName, const TCHAR* AssetName)
{
	UPackage* Package = CreatePackage(*PackageName);
	AssetType* Asset = NewObject<AssetType>(Package, AssetName, RF_Public | RF_Standalone | RF_Transactional);
	FAssetRegistryModule::AssetCreated(Asset);
	return Asset;
}

void CleanupFixtureAsset(UObject* Asset)
{
	if (Asset == nullptr)
	{
		return;
	}

	UPackage* Package = Asset->GetPackage();
	FAssetRegistryModule::AssetDeleted(Asset);
	Asset->ClearFlags(RF_Public | RF_Standalone);
	Asset->MarkAsGarbage();
	Package->MarkAsGarbage();
}

bool ContainsMessage(
	const TArray<FStoryContentValidationMessage>& Messages,
	const EStoryContentValidationSeverity Severity,
	const FString& Needle)
{
	return Messages.ContainsByPredicate([Severity, &Needle](const FStoryContentValidationMessage& Message)
	{
		return Message.Severity == Severity && Message.Message.ToString().Contains(Needle);
	});
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceMutationAndQueryTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.MutationAndQuery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceMutationAndQueryTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	const FString FixtureRoot = MakeFixtureRoot(TEXT("Mutation"));
	UStoryContentCatalog* Catalog = CreateFixtureAsset<UStoryContentCatalog>(
		FixtureRoot / TEXT("Catalog"), TEXT("Catalog"));
	UClueDefinition* ClueZ = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("Mutation_Clue_Z"), TEXT("Mutation_Clue_Z"));
	ClueZ->ClueID = TEXT("Clue.Z");
	ClueZ->Title = FText::FromString(TEXT("Catalog Alpha"));
	UClueDefinition* ClueA = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("Mutation_Clue_A"), TEXT("Mutation_Clue_A"));
	ClueA->ClueID = TEXT("Clue.A");
	ClueA->Title = FText::FromString(TEXT("Catalog Beta"));

	FStoryContentCatalogEditorService Service;
	FText Error;
	TestTrue(TEXT("Add accepts matching clue"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, ClueZ, Error));
	TestFalse(TEXT("Add rejects duplicate path"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, ClueZ, Error));
	TestFalse(TEXT("Add rejects wrong category"),
		Service.AddExisting(Catalog, EStoryContentCategory::Dialogue, ClueA, Error));
	TestTrue(TEXT("Second matching clue can be added"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, ClueA, Error));
	TestTrue(TEXT("Catalog package is dirty after mutation"), Catalog->GetPackage()->IsDirty());

	TestEqual(TEXT("Search filters display name case-insensitively"),
		Service.GetItems(Catalog, EStoryContentCategory::Clue, TEXT("CATALOG A")).Num(), 1);
	TestEqual(TEXT("Search filters content ID case-insensitively"),
		Service.GetItems(Catalog, EStoryContentCategory::Clue, TEXT("clue.z")).Num(), 1);
	TestEqual(TEXT("Search filters asset path case-insensitively"),
		Service.GetItems(Catalog, EStoryContentCategory::Clue, TEXT("mutation_clue_z")).Num(), 1);

	const TArray<FStoryContentListItem> Items = Service.GetItems(
		Catalog, EStoryContentCategory::Clue, FString());
	TestEqual(TEXT("Enumeration returns both registered clues"), Items.Num(), 2);
	if (Items.Num() == 2)
	{
		TestEqual(TEXT("Items sort by content ID before path"), Items[0].ContentID, FName(TEXT("Clue.A")));
		TestEqual(TEXT("Second sorted ID is stable"), Items[1].ContentID, FName(TEXT("Clue.Z")));
	}

	TestTrue(TEXT("Remove only removes reference"), Service.RemoveReference(Catalog, ClueZ, Error));
	TestFalse(TEXT("Removed path is absent from catalog"), Catalog->ContainsContent(ClueZ));
	TestFalse(TEXT("Remove does not destroy asset"), ClueZ->IsUnreachable());
	TestFalse(TEXT("Removing an absent reference fails"), Service.RemoveReference(Catalog, ClueZ, Error));

	CleanupFixtureAsset(ClueA);
	CleanupFixtureAsset(ClueZ);
	CleanupFixtureAsset(Catalog);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceItemDisabledTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.ItemDisabled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceItemDisabledTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	UClueDefinition* Clue = NewObject<UClueDefinition>();
	FStoryContentCatalogEditorService Service;
	FText Error;

	TestFalse(TEXT("Item add is disabled"),
		Service.AddExisting(Catalog, EStoryContentCategory::Item, Clue, Error));
	TestEqual(TEXT("Item add gives the exact unavailable message"), Error.ToString(), ItemUnavailableMessage);

	Error = FText::GetEmpty();
	TestEqual(TEXT("Item enumeration is empty"),
		Service.GetItems(Catalog, EStoryContentCategory::Item, FString(), &Error).Num(), 0);
	TestEqual(TEXT("Item enumeration gives the exact unavailable message"), Error.ToString(), ItemUnavailableMessage);

	Error = FText::GetEmpty();
	TestEqual(TEXT("Item scan is empty"),
		Service.ScanUnregistered(Catalog, EStoryContentCategory::Item, Error).Num(), 0);
	TestEqual(TEXT("Item scan gives the exact unavailable message"), Error.ToString(), ItemUnavailableMessage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceScanTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.Scan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceScanTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	const FString FixtureRoot = MakeFixtureRoot(TEXT("Scan"));
	const FString OutsideRoot = MakeFixtureRoot(TEXT("Outside"));
	UStoryContentCatalog* Catalog = CreateFixtureAsset<UStoryContentCatalog>(
		FixtureRoot / TEXT("Catalog"), TEXT("Catalog"));
	UClueDefinition* Registered = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("Registered"), TEXT("Registered"));
	Registered->ClueID = TEXT("Clue.Registered");
	Registered->Title = FText::FromString(TEXT("Registered"));
	UClueDefinition* Candidate = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("Nested") / TEXT("Candidate"), TEXT("Candidate"));
	Candidate->ClueID = TEXT("Clue.Candidate");
	Candidate->Title = FText::FromString(TEXT("Candidate"));
	UDialogueDefinition* WrongClass = CreateFixtureAsset<UDialogueDefinition>(
		FixtureRoot / TEXT("WrongClass"), TEXT("WrongClass"));
	WrongClass->DialogueID = TEXT("Dialogue.WrongClass");
	UClueDefinition* Outside = CreateFixtureAsset<UClueDefinition>(
		OutsideRoot / TEXT("Outside"), TEXT("Outside"));
	Outside->ClueID = TEXT("Clue.Outside");
	Outside->Title = FText::FromString(TEXT("Outside"));

	FStoryContentCatalogEditorService Service;
	FText Error;
	TestTrue(TEXT("Registered scan fixture can be added"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, Registered, Error));

	UStoryWorkspaceEditorSettings* Settings = GetMutableDefault<UStoryWorkspaceEditorSettings>();
	const FString PreviousScanRoot = Settings->ContentScanRoot.Path;
	Settings->ContentScanRoot.Path = FixtureRoot;
	const TArray<FStoryContentListItem> Candidates = Service.ScanUnregistered(
		Catalog, EStoryContentCategory::Clue, Error);
	Settings->ContentScanRoot.Path = PreviousScanRoot;

	TestTrue(TEXT("Scan completes without an error"), Error.IsEmpty());
	TestEqual(TEXT("Scan finds only the unregistered matching in-root asset"), Candidates.Num(), 1);
	if (Candidates.Num() == 1)
	{
		TestEqual(TEXT("Scan returns the nested clue"), Candidates[0].AssetPath, FSoftObjectPath(Candidate));
	}
	TestFalse(TEXT("Scan discovery does not mutate the authoritative catalog"), Catalog->ContainsContent(Candidate));

	CleanupFixtureAsset(Outside);
	CleanupFixtureAsset(WrongClass);
	CleanupFixtureAsset(Candidate);
	CleanupFixtureAsset(Registered);
	CleanupFixtureAsset(Catalog);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceCreationAndValidationTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.CreationAndValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceCreationAndValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	const FString FixtureRoot = MakeFixtureRoot(TEXT("Create"));
	UStoryContentCatalog* Catalog = CreateFixtureAsset<UStoryContentCatalog>(
		FixtureRoot / TEXT("Catalog"), TEXT("Catalog"));
	FStoryContentCatalogEditorService Service;
	FText Error;
	UObject* CreatedAsset = nullptr;

	TestFalse(TEXT("Create rejects paths outside Game"), Service.CreateAndRegister(
		Catalog,
		EStoryContentCategory::Clue,
		TEXT("/DispatchTests/Invalid"),
		TEXT("InvalidClue"),
		CreatedAsset,
		Error));
	TestNull(TEXT("Invalid create path produces no asset"), CreatedAsset);

	Error = FText::GetEmpty();
	TestTrue(TEXT("Create produces and registers a matching Definition"), Service.CreateAndRegister(
		Catalog,
		EStoryContentCategory::Clue,
		FixtureRoot / TEXT("Created"),
		TEXT("CreatedClue"),
		CreatedAsset,
		Error));
	TestNotNull(TEXT("Valid create returns an asset"), CreatedAsset);
	TestTrue(TEXT("Created asset is registered in the catalog"), Catalog->ContainsContent(CreatedAsset));

	UStoryCampaignDefinition* MissingCatalogCampaign = NewObject<UStoryCampaignDefinition>();
	const TArray<FStoryContentValidationMessage> MissingMessages = Service.ValidateWorkspace(MissingCatalogCampaign);
	TestTrue(TEXT("Validation warns when the Campaign has no Catalog"), ContainsMessage(
		MissingMessages, EStoryContentValidationSeverity::Warning, TEXT("Catalog")));
	TestTrue(TEXT("Validation warns when the Campaign has no RootStateTree"), ContainsMessage(
		MissingMessages, EStoryContentValidationSeverity::Warning, TEXT("RootStateTree")));

	UClueDefinition* InvalidClue = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("InvalidClue"), TEXT("InvalidClue"));
	InvalidClue->Title = FText::FromString(TEXT("Missing ID"));
	Catalog->Clues.Add(InvalidClue);
	UStoryCampaignDefinition* InvalidCatalogCampaign = NewObject<UStoryCampaignDefinition>();
	InvalidCatalogCampaign->ContentCatalog = Catalog;
	const TArray<FStoryContentValidationMessage> InvalidMessages = Service.ValidateWorkspace(
		InvalidCatalogCampaign, EStoryContentCategory::Item);
	TestTrue(TEXT("Validation surfaces runtime Catalog errors"), ContainsMessage(
		InvalidMessages, EStoryContentValidationSeverity::Error, TEXT("empty content ID")));
	TestTrue(TEXT("Validation warns when Item is selected"), ContainsMessage(
		InvalidMessages, EStoryContentValidationSeverity::Warning, ItemUnavailableMessage));

	CleanupFixtureAsset(InvalidClue);
	CleanupFixtureAsset(CreatedAsset);
	CleanupFixtureAsset(Catalog);
	return true;
}

#endif
