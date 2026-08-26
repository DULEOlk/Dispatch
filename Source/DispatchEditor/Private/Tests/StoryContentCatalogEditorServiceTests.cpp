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

const FStoryContentValidationMessage* FindMessage(
	const TArray<FStoryContentValidationMessage>& Messages,
	const FString& Needle)
{
	return Messages.FindByPredicate([&Needle](const FStoryContentValidationMessage& Message)
	{
		return Message.Message.ToString().Contains(Needle);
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
	Catalog->GetPackage()->SetDirtyFlag(false);
	TestTrue(TEXT("Add accepts matching clue"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, ClueZ, Error));
	TestTrue(TEXT("Successful add dirties the Catalog package"), Catalog->GetPackage()->IsDirty());
	Catalog->GetPackage()->SetDirtyFlag(false);
	TestFalse(TEXT("Add rejects duplicate path"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, ClueZ, Error));
	TestFalse(TEXT("Rejected duplicate does not dirty the Catalog package"), Catalog->GetPackage()->IsDirty());
	TestFalse(TEXT("Add rejects wrong category"),
		Service.AddExisting(Catalog, EStoryContentCategory::Dialogue, ClueA, Error));
	TestFalse(TEXT("Rejected category mismatch does not dirty the Catalog package"), Catalog->GetPackage()->IsDirty());
	TestTrue(TEXT("Second matching clue can be added"),
		Service.AddExisting(Catalog, EStoryContentCategory::Clue, ClueA, Error));
	TestTrue(TEXT("Second successful add dirties the Catalog package"), Catalog->GetPackage()->IsDirty());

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

	Catalog->GetPackage()->SetDirtyFlag(false);
	TestTrue(TEXT("Remove only removes reference"), Service.RemoveReference(Catalog, ClueZ, Error));
	TestTrue(TEXT("Successful remove dirties the Catalog package"), Catalog->GetPackage()->IsDirty());
	TestFalse(TEXT("Removed path is absent from catalog"), Catalog->ContainsContent(ClueZ));
	TestFalse(TEXT("Remove does not destroy asset"), ClueZ->IsUnreachable());
	Catalog->GetPackage()->SetDirtyFlag(false);
	TestFalse(TEXT("Removing an absent reference fails"), Service.RemoveReference(Catalog, ClueZ, Error));
	TestFalse(TEXT("Rejected remove does not dirty the Catalog package"), Catalog->GetPackage()->IsDirty());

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceCreationStaleCatalogPreflightTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.CreationStaleCatalogPreflight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceCreationStaleCatalogPreflightTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	const FString FixtureRoot = MakeFixtureRoot(TEXT("StaleCreate"));
	const FString PackagePath = FixtureRoot / TEXT("Destination");
	const FString AssetName = TEXT("StaleClue");
	const FString LongPackageName = PackagePath / AssetName;
	const FSoftObjectPath DestinationPath(FString::Printf(
		TEXT("%s.%s"), *LongPackageName, *AssetName));
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Clues.Add(TSoftObjectPtr<UClueDefinition>(DestinationPath));

	FStoryContentCatalogEditorService Service;
	FText Error;
	UObject* CreatedAsset = nullptr;
	TestFalse(TEXT("Create rejects a destination already present as a stale Catalog path"),
		Service.CreateAndRegister(
			Catalog,
			EStoryContentCategory::Clue,
			PackagePath,
			AssetName,
			CreatedAsset,
			Error));
	TestNull(TEXT("Rejected stale Catalog destination leaves OutAsset null"), CreatedAsset);
	TestTrue(TEXT("Rejected stale Catalog destination reports the conflict"),
		Error.ToString().Contains(TEXT("already registered")));
	TestFalse(TEXT("Rejected stale Catalog destination is absent from the Asset Registry"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(DestinationPath).IsValid());
	TestNull(TEXT("Rejected stale Catalog destination creates no object"),
		StaticFindObject(UObject::StaticClass(), nullptr, *DestinationPath.ToString()));
	TestNull(TEXT("Rejected stale Catalog destination creates no package"),
		FindPackage(nullptr, *LongPackageName));

	UObject* UnexpectedCreatedAsset = CreatedAsset;
	if (UnexpectedCreatedAsset == nullptr)
	{
		UnexpectedCreatedAsset = StaticFindObject(UObject::StaticClass(), nullptr, *DestinationPath.ToString());
	}
	CleanupFixtureAsset(UnexpectedCreatedAsset);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceCreationExistingDestinationPreflightTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.CreationExistingDestinationPreflight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceCreationExistingDestinationPreflightTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	const FString FixtureRoot = MakeFixtureRoot(TEXT("ExistingCreate"));
	const FString PackagePath = FixtureRoot / TEXT("Destination");
	const FString AssetName = TEXT("ExistingClue");
	const FString LongPackageName = PackagePath / AssetName;
	UClueDefinition* Existing = CreateFixtureAsset<UClueDefinition>(LongPackageName, *AssetName);
	const FSoftObjectPath DestinationPath(Existing);
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();

	FStoryContentCatalogEditorService Service;
	FText Error;
	UObject* CreatedAsset = nullptr;
	TestFalse(TEXT("Create rejects an existing destination before creation"),
		Service.CreateAndRegister(
			Catalog,
			EStoryContentCategory::Clue,
			PackagePath,
			AssetName,
			CreatedAsset,
			Error));
	TestNull(TEXT("Existing destination rejection leaves OutAsset null"), CreatedAsset);
	TestTrue(TEXT("Existing destination rejection reports the conflict"),
		Error.ToString().Contains(TEXT("already exists")));
	TestEqual(TEXT("Existing destination remains registered as the original object"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(DestinationPath).GetAsset(),
		static_cast<UObject*>(Existing));
	TestFalse(TEXT("Existing destination is not added to the Catalog"), Catalog->ContainsContent(Existing));

	CleanupFixtureAsset(Existing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceCreationInputValidationTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.CreationInputValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceCreationInputValidationTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	FStoryContentCatalogEditorService Service;
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	FText Error;
	UObject* CreatedAsset = nullptr;
	TestFalse(TEXT("Create explicitly rejects an invalid object name"),
		Service.CreateAndRegister(
			Catalog,
			EStoryContentCategory::Clue,
			MakeFixtureRoot(TEXT("InvalidName")),
			TEXT("Invalid/Clue"),
			CreatedAsset,
			Error));
	TestNull(TEXT("Invalid object name leaves OutAsset null"), CreatedAsset);
	TestTrue(TEXT("Invalid object name reports an asset-name error"),
		Error.ToString().Contains(TEXT("asset name")));

	const FString RootAssetName = FString::Printf(
		TEXT("StoryWorkspaceRoot_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	Error = FText::GetEmpty();
	TestTrue(TEXT("Create accepts Game as the content-root package path"),
		Service.CreateAndRegister(
			Catalog,
			EStoryContentCategory::Clue,
			TEXT("/Game"),
			RootAssetName,
			CreatedAsset,
			Error));
	TestNotNull(TEXT("Root-package create returns its exact asset"), CreatedAsset);
	if (CreatedAsset != nullptr)
	{
		TestEqual(TEXT("Root-package create uses the requested destination"),
			CreatedAsset->GetPathName(),
			FString::Printf(TEXT("/Game/%s.%s"), *RootAssetName, *RootAssetName));
	}

	CleanupFixtureAsset(CreatedAsset);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentServiceValidationAttributionTest,
	"Dispatch.Editor.StoryWorkspace.ContentService.ValidationAttribution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentServiceValidationAttributionTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::Tests;

	FStoryContentCatalogEditorService Service;
	const TArray<FStoryContentValidationMessage> NullCampaignMessages = Service.ValidateWorkspace(nullptr);
	TestEqual(TEXT("Null Campaign validation emits one message"), NullCampaignMessages.Num(), 1);
	if (NullCampaignMessages.Num() == 1)
	{
		TestEqual(TEXT("Null Campaign validation is an editor warning"),
			NullCampaignMessages[0].Severity,
			EStoryContentValidationSeverity::Warning);
	}

	const FString FixtureRoot = MakeFixtureRoot(TEXT("ValidationPath"));
	UClueDefinition* Original = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("Original"), TEXT("Original"));
	Original->ClueID = TEXT("Clue.Duplicate");
	Original->Title = FText::FromString(TEXT("Original"));
	UClueDefinition* Duplicate = CreateFixtureAsset<UClueDefinition>(
		FixtureRoot / TEXT("Duplicate"), TEXT("Duplicate"));
	Duplicate->ClueID = TEXT("Clue.Duplicate");
	Duplicate->Title = FText::FromString(TEXT("Duplicate"));
	UStoryContentCatalog* Catalog = NewObject<UStoryContentCatalog>();
	Catalog->Clues = {Original, Duplicate};
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->ContentCatalog = Catalog;

	const TArray<FStoryContentValidationMessage> Messages = Service.ValidateWorkspace(Campaign);
	const FStoryContentValidationMessage* DuplicateMessage = FindMessage(
		Messages, TEXT("duplicates content ID"));
	TestNotNull(TEXT("Duplicate ID emits a validation message"), DuplicateMessage);
	if (DuplicateMessage != nullptr)
	{
		TestEqual(TEXT("Duplicate ID message identifies the offending later asset"),
			DuplicateMessage->AssetPath,
			FSoftObjectPath(Duplicate));
	}

	CleanupFixtureAsset(Duplicate);
	CleanupFixtureAsset(Original);
	return true;
}

#endif
