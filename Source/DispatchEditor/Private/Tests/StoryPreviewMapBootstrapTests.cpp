#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "DispatchEditorModule.h"
#include "Editor.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Guid.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryPreviewMapBootstrap.h"
#include "StoryWorkspace/StoryWorkspaceBootstrap.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace Dispatch::StoryWorkspace::PreviewMapBootstrapTests
{
FString MakeFixtureObjectPath(const TCHAR* Label)
{
	return FString::Printf(
		TEXT("/Game/Developers/StoryWorkspaceTests/PreviewMap/%s_%s/L_Preview.L_Preview"),
		Label,
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
}

bool IsGeneratedFixtureLeafName(const FString& LeafName)
{
	int32 SeparatorIndex = INDEX_NONE;
	if (!LeafName.FindLastChar(TEXT('_'), SeparatorIndex) || SeparatorIndex <= 0)
	{
		return false;
	}

	const FString GuidDigits = LeafName.Mid(SeparatorIndex + 1);
	if (GuidDigits.Len() != 32)
	{
		return false;
	}
	for (const TCHAR Character : GuidDigits)
	{
		if (!FChar::IsHexDigit(Character))
		{
			return false;
		}
	}
	return true;
}

void CleanupFixtureWorld(UWorld* World, const bool bWasSaved)
{
	FString FixtureLeafDirectory;
	if (World != nullptr && World->GetPackage() != nullptr)
	{
		const FString MapFilename = FPackageName::LongPackageNameToFilename(
			World->GetPackage()->GetName(), FPackageName::GetMapPackageExtension());
		FixtureLeafDirectory = FPaths::ConvertRelativePathToFull(FPaths::GetPath(MapFilename));
	}

	if (World != nullptr)
	{
		FStoryPreviewMapBootstrap::CleanupCreatedWorldForTesting(World, bWasSaved);
	}

	const FString FixtureRoot = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectContentDir() / TEXT("Developers/StoryWorkspaceTests/PreviewMap"));
	const FString FixtureLeafParent = FPaths::GetPath(FixtureLeafDirectory);
	const FString FixtureLeafName = FPaths::GetCleanFilename(FixtureLeafDirectory);
	if (!FixtureLeafDirectory.IsEmpty()
		&& FPaths::IsUnderDirectory(FixtureLeafDirectory, FixtureRoot)
		&& FixtureLeafParent.Equals(FixtureRoot, ESearchCase::IgnoreCase)
		&& IsGeneratedFixtureLeafName(FixtureLeafName)
		&& IFileManager::Get().DirectoryExists(*FixtureLeafDirectory))
	{
		TArray<FString> DirectChildren;
		IFileManager::Get().FindFiles(
			DirectChildren,
			*(FixtureLeafDirectory / TEXT("*")),
			true,
			true);
		if (DirectChildren.IsEmpty())
		{
			IFileManager::Get().DeleteDirectory(*FixtureLeafDirectory, false, false);
		}
	}
}

struct FConsoleFixture
{
	TMap<FString, IConsoleObject*> Current;
	TSet<IConsoleObject*> Recognized;
	int32 RegisterCount = 0;
	int32 UnregisterCount = 0;

	FStoryWorkspaceConsoleCommandRegistryAccess MakeAccess()
	{
		return {
			[this](const TCHAR* Name)
			{
				return Current.FindRef(Name);
			},
			[this](const IConsoleObject* Object)
			{
				return Recognized.Contains(const_cast<IConsoleObject*>(Object));
			},
			[this](const TCHAR* Name)
			{
				++RegisterCount;
				IConsoleCommand* Command = reinterpret_cast<IConsoleCommand*>(
					static_cast<UPTRINT>(100 + RegisterCount));
				Current.Add(Name, Command);
				Recognized.Add(Command);
				return Command;
			},
			[this](IConsoleObject* Object)
			{
				++UnregisterCount;
				for (auto It = Current.CreateIterator(); It; ++It)
				{
					if (It.Value() == Object)
					{
						It.RemoveCurrent();
						break;
					}
				}
			}};
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryPreviewMapBootstrapTest,
	"Dispatch.Editor.StoryWorkspace.PreviewMap.Bootstrap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryPreviewMapBootstrapTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewMapBootstrapTests;

	UWorld* const EditorWorld = GEditor != nullptr ? GEditor->GetEditorWorldContext().World() : nullptr;
	UPackage* const EditorPackage = EditorWorld != nullptr ? EditorWorld->GetPackage() : nullptr;
	const bool bEditorPackageDirty = EditorPackage != nullptr && EditorPackage->IsDirty();
	const FString ObjectPath = MakeFixtureObjectPath(TEXT("Idempotent"));
	FText Error;
	UWorld* const First = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(ObjectPath, Error);
	TestNotNull(TEXT("First call creates a UWorld"), First);
	TestTrue(TEXT("First call has no error"), Error.IsEmpty());
	TestEqual(TEXT("Created world has the exact object path"),
		First != nullptr ? First->GetPathName() : FString(), ObjectPath);
	TestNotNull(TEXT("Created world has a persistent level"),
		First != nullptr ? First->PersistentLevel.Get() : nullptr);
	TestNotNull(TEXT("Created world has WorldSettings"), First != nullptr ? First->GetWorldSettings() : nullptr);
	const FString Filename = FPackageName::LongPackageNameToFilename(
		FPackageName::ObjectPathToPackageName(ObjectPath), FPackageName::GetMapPackageExtension());
	TestTrue(TEXT("Created map saves to its exact .umap filename"), FPaths::FileExists(Filename));
	const UPackage* const FirstPackage = First != nullptr ? First->GetPackage() : nullptr;
	const ULevel* const FirstPersistentLevel = First != nullptr ? First->PersistentLevel.Get() : nullptr;
	const int32 FirstActorCount = FirstPersistentLevel != nullptr ? FirstPersistentLevel->Actors.Num() : INDEX_NONE;
	const bool bFirstPackageDirty = FirstPackage != nullptr && FirstPackage->IsDirty();

	Error = FText::GetEmpty();
	UWorld* const Second = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(ObjectPath, Error);
	TestTrue(TEXT("Second call returns the same world"), Second == First);
	TestTrue(TEXT("Second call has no error"), Error.IsEmpty());
	TestTrue(TEXT("Second call preserves the package"), Second != nullptr && Second->GetPackage() == FirstPackage);
	TestTrue(TEXT("Second call preserves the persistent level"), Second != nullptr && Second->PersistentLevel == FirstPersistentLevel);
	TestEqual(TEXT("Second call preserves actor count"),
		Second != nullptr && Second->PersistentLevel != nullptr ? Second->PersistentLevel->Actors.Num() : INDEX_NONE,
		FirstActorCount);
	TestEqual(TEXT("Second call does not dirty the existing map"),
		Second != nullptr && Second->GetPackage() != nullptr ? Second->GetPackage()->IsDirty() : false,
		bFirstPackageDirty);
	TestTrue(TEXT("Bootstrap leaves the current editor world unchanged"),
		GEditor == nullptr || GEditor->GetEditorWorldContext().World() == EditorWorld);
	TestTrue(TEXT("Bootstrap leaves the current editor package unchanged"),
		EditorWorld == nullptr || EditorWorld->GetPackage() == EditorPackage);
	TestEqual(TEXT("Bootstrap leaves current editor package dirty state unchanged"),
		EditorPackage != nullptr && EditorPackage->IsDirty(), bEditorPackageDirty);

	CleanupFixtureWorld(First, true);
	TestFalse(TEXT("Fixture cleanup shuts down the created world's subsystems"),
		First != nullptr && First->IsInitialized());
	TestFalse(TEXT("Fixture cleanup removes only the exact map file"), FPaths::FileExists(Filename));
	TestFalse(TEXT("Fixture cleanup removes the exact empty GUID leaf directory"),
		FPaths::DirectoryExists(FPaths::GetPath(Filename)));

	const FString ReservedObjectPath =
		TEXT("/Game/Developers/StoryWorkspaceTests/PreviewMap/ReservedEmptyLeaf/L_Preview.L_Preview");
	Error = FText::GetEmpty();
	UWorld* const ReservedWorld = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(ReservedObjectPath, Error);
	TestNotNull(TEXT("Reserved non-GUID fixture world can be created for cleanup safety"), ReservedWorld);
	const FString ReservedFilename = FPackageName::LongPackageNameToFilename(
		FPackageName::ObjectPathToPackageName(ReservedObjectPath), FPackageName::GetMapPackageExtension());
	const FString ReservedLeafDirectory = FPaths::ConvertRelativePathToFull(FPaths::GetPath(ReservedFilename));
	CleanupFixtureWorld(ReservedWorld, true);
	TestFalse(TEXT("Reserved cleanup still removes its exact map file"), FPaths::FileExists(ReservedFilename));
	TestTrue(TEXT("Cleanup preserves an empty leaf that is not a generated GUID fixture"),
		FPaths::DirectoryExists(ReservedLeafDirectory));
	IFileManager::Get().DeleteDirectory(*ReservedLeafDirectory, false, false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryPreviewMapBootstrapRefusalAndRollbackTest,
	"Dispatch.Editor.StoryWorkspace.PreviewMap.RefusalAndRollback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryPreviewMapBootstrapRefusalAndRollbackTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewMapBootstrapTests;

	const FString WrongClassPath = MakeFixtureObjectPath(TEXT("WrongClass"));
	const FString WrongClassPackage = FPackageName::ObjectPathToPackageName(WrongClassPath);
	UStoryContentCatalog* const WrongObject = NewObject<UStoryContentCatalog>(
		CreatePackage(*WrongClassPackage), UStoryContentCatalog::StaticClass(), FName(TEXT("L_Preview")), RF_Public | RF_Standalone);
	UPackage* const WrongObjectPackage = WrongObject->GetPackage();
	FText Error;
	UWorld* const Refused = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(WrongClassPath, Error);
	TestNull(TEXT("Wrong-class destination is refused"), Refused);
	TestTrue(TEXT("Wrong-class error names the destination"), Error.ToString().Contains(WrongClassPath));
	TestTrue(TEXT("Wrong-class object is never replaced"),
		StaticFindObject(UObject::StaticClass(), nullptr, *WrongClassPath) == WrongObject);
	WrongObject->ClearFlags(RF_Public | RF_Standalone | RF_Transactional);
	WrongObject->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
	WrongObject->MarkAsGarbage();
	WrongObjectPackage->MarkAsGarbage();

	const FString SaveFailurePath = MakeFixtureObjectPath(TEXT("SaveFailure"));
	FStoryPreviewMapBootstrapOperations SaveFailureOperations;
	SaveFailureOperations.SaveWorld = [](UWorld*, FText& OutError)
	{
		OutError = FText::FromString(TEXT("forced exact map save failure"));
		return false;
	};
	Error = FText::GetEmpty();
	UWorld* const SaveFailure = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(
		SaveFailurePath, Error, SaveFailureOperations);
	const FString SaveFailureFilename = FPackageName::LongPackageNameToFilename(
		FPackageName::ObjectPathToPackageName(SaveFailurePath), FPackageName::GetMapPackageExtension());
	TestNull(TEXT("Save failure rolls back the newly-created world"), SaveFailure);
	TestTrue(TEXT("Save failure reports the exact error"), Error.ToString().Contains(TEXT("save failure")));
	TestFalse(TEXT("Save failure leaves no exact map file"), FPaths::FileExists(SaveFailureFilename));
	TestFalse(TEXT("Save failure leaves no exact registry entry"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(FSoftObjectPath(SaveFailurePath)).IsValid());
	TestNull(TEXT("Save failure leaves no exact in-memory object"),
		StaticFindObject(UObject::StaticClass(), nullptr, *SaveFailurePath));
	TestNull(TEXT("Save failure leaves no exact in-memory package"),
		FindPackage(nullptr, *FPackageName::ObjectPathToPackageName(SaveFailurePath)));
	Error = FText::GetEmpty();
	UWorld* const SaveFailureRetry = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(SaveFailurePath, Error);
	TestNotNull(TEXT("Save failure permits an immediate retry at the same object path"), SaveFailureRetry);
	TestTrue(TEXT("Immediate retry has no stale rollback error"), Error.IsEmpty());
	TestEqual(TEXT("Immediate retry owns the exact object path"),
		SaveFailureRetry != nullptr ? SaveFailureRetry->GetPathName() : FString(),
		SaveFailurePath);
	CleanupFixtureWorld(SaveFailureRetry, true);
	TestFalse(TEXT("Immediate retry cleanup removes the exact map file"),
		FPaths::FileExists(SaveFailureFilename));

	const FString DeleteFailurePath = MakeFixtureObjectPath(TEXT("DeleteFailure"));
	UWorld* SavedWorld = nullptr;
	FStoryPreviewMapBootstrapOperations DeleteFailureOperations;
	DeleteFailureOperations.SaveWorld = [&SavedWorld](UWorld* World, FText& OutError)
	{
		SavedWorld = World;
		const FString Filename = FPackageName::LongPackageNameToFilename(
			World->GetPackage()->GetName(), FPackageName::GetMapPackageExtension());
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		const FSavePackageResultStruct SaveResult = UPackage::Save(World->GetPackage(), World, *Filename, SaveArgs);
		OutError = FText::FromString(IsSuccessful(SaveResult.Result)
			? TEXT("forced post-save failure")
			: TEXT("forced map save failure"));
		return false;
	};
	DeleteFailureOperations.DeleteMapFile = [](const FString&, FText& OutError)
	{
		OutError = FText::FromString(TEXT("forced exact map delete failure"));
		return false;
	};
	Error = FText::GetEmpty();
	UWorld* const DeleteFailure = FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(
		DeleteFailurePath, Error, DeleteFailureOperations);
	const FString DeleteFailureFilename = FPackageName::LongPackageNameToFilename(
		FPackageName::ObjectPathToPackageName(DeleteFailurePath), FPackageName::GetMapPackageExtension());
	TestNull(TEXT("Delete failure reports no successful bootstrap result"), DeleteFailure);
	TestNotNull(TEXT("Delete failure preserves the exact in-memory map"), SavedWorld);
	TestTrue(TEXT("Delete failure reports cleanup details"), Error.ToString().Contains(TEXT("delete failure")));
	TestTrue(TEXT("Delete failure preserves only the exact saved map file"), FPaths::FileExists(DeleteFailureFilename));
	TestTrue(TEXT("Delete failure preserves the exact registry map"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(FSoftObjectPath(DeleteFailurePath)).IsValid());
	CleanupFixtureWorld(SavedWorld, true);
	TestFalse(TEXT("Exact cleanup removes the preserved delete-failure map file"), FPaths::FileExists(DeleteFailureFilename));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryPreviewMapCommandOwnershipTest,
	"Dispatch.Editor.StoryWorkspace.PreviewMap.CommandOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryPreviewMapCommandOwnershipTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewMapBootstrapTests;
	FConsoleFixture Fixture;
	const FStoryWorkspaceConsoleCommandRegistryAccess Access = Fixture.MakeAccess();
	IConsoleCommand* DemoCommand = nullptr;
	IConsoleCommand* PreviewCommand = nullptr;
	TestTrue(TEXT("Demo command can be independently registered"),
		FStoryWorkspaceConsoleCommandRegistration::Reconcile(
			DemoCommand, FStoryWorkspaceBootstrap::DemoCommandName(), Access));
	TestTrue(TEXT("Preview command can be independently registered"),
		FStoryWorkspaceConsoleCommandRegistration::Reconcile(
			PreviewCommand, FStoryPreviewMapBootstrap::PreviewMapCommandName(), Access));
	TestTrue(TEXT("Preview command does not replace Demo command"),
		Fixture.Current.FindRef(FStoryWorkspaceBootstrap::DemoCommandName()) == DemoCommand);
	IConsoleCommand* OldPreviewCommand = PreviewCommand;
	PreviewCommand = nullptr;
	TestTrue(TEXT("Preview hot reload replaces only its recognized stale command"),
		FStoryWorkspaceConsoleCommandRegistration::Reconcile(
			PreviewCommand, FStoryPreviewMapBootstrap::PreviewMapCommandName(), Access));
	TestTrue(TEXT("Preview hot reload creates a new command"), PreviewCommand != OldPreviewCommand);
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		OldPreviewCommand, FStoryPreviewMapBootstrap::PreviewMapCommandName(), Access);
	TestTrue(TEXT("Old Preview owner cannot remove new Preview command"),
		Fixture.Current.FindRef(FStoryPreviewMapBootstrap::PreviewMapCommandName()) == PreviewCommand);
	IConsoleObject* const ForeignPreviewCommand = reinterpret_cast<IConsoleObject*>(static_cast<UPTRINT>(999));
	Fixture.Current.Add(FStoryPreviewMapBootstrap::PreviewMapCommandName(), ForeignPreviewCommand);
	IConsoleCommand* ForeignPreviewOwner = nullptr;
	TestFalse(TEXT("Foreign Preview command is never replaced"),
		FStoryWorkspaceConsoleCommandRegistration::Reconcile(
			ForeignPreviewOwner, FStoryPreviewMapBootstrap::PreviewMapCommandName(), Access));
	TestNull(TEXT("Foreign Preview command remains unowned"), ForeignPreviewOwner);
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		PreviewCommand, FStoryPreviewMapBootstrap::PreviewMapCommandName(), Access);
	TestTrue(TEXT("Preview owner never unregisters a foreign replacement"),
		Fixture.Current.FindRef(FStoryPreviewMapBootstrap::PreviewMapCommandName()) == ForeignPreviewCommand);
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		DemoCommand, FStoryWorkspaceBootstrap::DemoCommandName(), Access);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryPreviewMapDeferredCommandNormalizationTest,
	"Dispatch.Editor.StoryWorkspace.PreviewMap.DeferredCommandNormalization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryPreviewMapDeferredCommandNormalizationTest::RunTest(const FString& Parameters)
{
	TArray<FString> Commands = {
		TEXT("StoryWorkspace.CreateDemoAssets;Quit"),
		TEXT("StoryWorkspace.CreatePreviewMap;Quit")};
	const bool bNormalizedDemo = FStoryWorkspaceBootstrap::NormalizeDeferredCommands(Commands);
	const bool bNormalizedPreview = FStoryPreviewMapBootstrap::NormalizeDeferredCommands(Commands);
	TestTrue(TEXT("Demo command normalizes independently"), bNormalizedDemo);
	TestTrue(TEXT("Preview command normalizes independently"), bNormalizedPreview);
	TestTrue(TEXT("Normalized list retains the exact Preview command"),
		Commands.Contains(FStoryPreviewMapBootstrap::PreviewMapCommandName()));
	TestTrue(TEXT("Normalized list retains the exact Demo command"),
		Commands.Contains(FStoryWorkspaceBootstrap::DemoCommandName()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryPreviewMapDeferredCommandExitOwnershipTest,
	"Dispatch.Editor.StoryWorkspace.PreviewMap.DeferredCommandExitOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryPreviewMapDeferredCommandExitOwnershipTest::RunTest(const FString& Parameters)
{
	TArray<FString> PreviewOwnedCommands = {
		TEXT("StoryWorkspace.CreateDemoAssets"),
		TEXT("StoryWorkspace.CreatePreviewMap;Quit")};
	const FStoryWorkspaceDeferredCommandExitRequests PreviewOwned =
		FDispatchEditorModule::NormalizeDeferredStoryWorkspaceCommands(PreviewOwnedCommands);
	TestFalse(TEXT("Plain earlier Demo command does not own Preview command exit"),
		PreviewOwned.bDemoCommand);
	TestTrue(TEXT("Preview command owns its normalized exit"), PreviewOwned.bPreviewMapCommand);

	TArray<FString> DemoOwnedCommands = {
		TEXT("StoryWorkspace.CreatePreviewMap"),
		TEXT("StoryWorkspace.CreateDemoAssets;Quit")};
	const FStoryWorkspaceDeferredCommandExitRequests DemoOwned =
		FDispatchEditorModule::NormalizeDeferredStoryWorkspaceCommands(DemoOwnedCommands);
	TestFalse(TEXT("Plain earlier Preview command does not own Demo command exit"),
		DemoOwned.bPreviewMapCommand);
	TestTrue(TEXT("Demo command owns its normalized exit"), DemoOwned.bDemoCommand);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryPreviewMapFinalAssetTest,
	"Dispatch.Editor.StoryWorkspace.PreviewMap.FinalAsset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryPreviewMapFinalAssetTest::RunTest(const FString& Parameters)
{
	UStoryCampaignDefinition* const DemoCampaign = LoadObject<UStoryCampaignDefinition>(
		nullptr, FStoryWorkspaceBootstrap::DemoCampaignObjectPath());
	TestNotNull(TEXT("Demo Campaign exists before preview-map bootstrap"), DemoCampaign);
	UPackage* const DemoCampaignPackage = DemoCampaign != nullptr ? DemoCampaign->GetPackage() : nullptr;
	const bool bDemoCampaignWasDirty = DemoCampaignPackage != nullptr && DemoCampaignPackage->IsDirty();
	const TSoftObjectPtr<UStateTree> OriginalRootStateTree = DemoCampaign != nullptr
		? DemoCampaign->RootStateTree
		: TSoftObjectPtr<UStateTree>();
	UStoryContentCatalog* const OriginalCatalog = DemoCampaign != nullptr
		? DemoCampaign->ContentCatalog.Get()
		: nullptr;

	FText Error;
	UWorld* const PreviewWorld = FStoryPreviewMapBootstrap::EnsurePreviewMap(Error);
	TestNotNull(TEXT("Required shared preview map reloads as UWorld"), PreviewWorld);
	TestTrue(TEXT("Required shared preview map reload has no error"), Error.IsEmpty());
	TestEqual(TEXT("Required shared preview map retains exact object path"),
		PreviewWorld != nullptr ? PreviewWorld->GetPathName() : FString(),
		FString(FStoryPreviewMapBootstrap::PreviewMapObjectPath()));
	TestTrue(TEXT("Preview bootstrap never replaces the Demo Campaign package"),
		DemoCampaign == nullptr || DemoCampaign->GetPackage() == DemoCampaignPackage);
	TestEqual(TEXT("Preview bootstrap preserves Demo Campaign dirty state"),
		DemoCampaignPackage != nullptr && DemoCampaignPackage->IsDirty(), bDemoCampaignWasDirty);
	TestTrue(TEXT("Preview bootstrap preserves the Demo Campaign Catalog"),
		DemoCampaign == nullptr || DemoCampaign->ContentCatalog == OriginalCatalog);
	TestTrue(TEXT("Preview bootstrap preserves the Demo Campaign RootStateTree"),
		DemoCampaign == nullptr || DemoCampaign->RootStateTree == OriginalRootStateTree);
	TestFalse(TEXT("Demo Campaign RootStateTree never references the preview map"),
		DemoCampaign != nullptr
		&& DemoCampaign->RootStateTree.ToSoftObjectPath().ToString()
			.Equals(FStoryPreviewMapBootstrap::PreviewMapObjectPath(), ESearchCase::CaseSensitive));
	return true;
}

#endif
