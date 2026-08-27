#include "StoryWorkspace/StoryWorkspaceBootstrap.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Factories/DataAssetFactory.h"
#include "HAL/IConsoleManager.h"
#include "IAssetTools.h"
#include "Engine/Engine.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogStoryWorkspaceBootstrap, Log, All);
const TCHAR* DemoCatalogPath =
	TEXT("/Game/BluePrints/Story/Definition/Narrative/DA_StoryContentCatalog_Demo.DA_StoryContentCatalog_Demo");
const TCHAR* DemoCampaignPath =
	TEXT("/Game/BluePrints/Story/Definition/Narrative/DA_StoryCampaign_Demo.DA_StoryCampaign_Demo");
const TCHAR* DemoCommand = TEXT("StoryWorkspace.CreateDemoAssets");

void AddWarning(FStoryWorkspaceBootstrapResult& Result, const TCHAR* Message)
{
	Result.Warnings.Add(FText::FromString(Message));
}

UObject* FindExistingObject(const FSoftObjectPath& ObjectPath)
{
	if (UObject* LoadedObject = ObjectPath.ResolveObject())
	{
		return LoadedObject;
	}

	IAssetRegistry& AssetRegistry =
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	const FAssetData AssetData = AssetRegistry.GetAssetByObjectPath(ObjectPath);
	if (AssetData.IsValid())
	{
		return AssetData.GetAsset();
	}

	return StaticFindObject(UObject::StaticClass(), nullptr, *ObjectPath.ToString());
}

bool DestinationHasPackage(const FSoftObjectPath& ObjectPath)
{
	return FPackageName::DoesPackageExist(ObjectPath.GetLongPackageName())
		|| FindPackage(nullptr, *ObjectPath.GetLongPackageName()) != nullptr;
}

bool CreateAssetIfMissing(
	const FSoftObjectPath& ObjectPath,
	UClass* ExpectedClass,
	UObject*& OutAsset,
	bool& bOutCreated,
	FText& OutError)
{
	OutAsset = FindExistingObject(ObjectPath);
	bOutCreated = false;
	if (OutAsset != nullptr)
	{
		if (!OutAsset->IsA(ExpectedClass))
		{
			OutError = FText::Format(
				FText::FromString(TEXT("Demo asset destination {0} contains {1}, expected {2}; it was not replaced.")),
				FText::FromString(ObjectPath.ToString()),
				FText::FromString(OutAsset->GetClass()->GetPathName()),
				FText::FromString(ExpectedClass->GetPathName()));
			return false;
		}
		return true;
	}

	if (DestinationHasPackage(ObjectPath))
	{
		OutError = FText::Format(
			FText::FromString(TEXT("Demo asset destination package {0} already exists without the expected asset; it was not replaced.")),
			FText::FromString(ObjectPath.GetLongPackageName()));
		return false;
	}

	const FString PackagePath = FPackageName::GetLongPackagePath(ObjectPath.GetLongPackageName());
	const FString AssetName = ObjectPath.GetAssetName();
	UDataAssetFactory* Factory = NewObject<UDataAssetFactory>();
	Factory->DataAssetClass = ExpectedClass;
	OutAsset = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"))
		.Get()
		.CreateAsset(AssetName, PackagePath, ExpectedClass, Factory);
	if (OutAsset == nullptr || !OutAsset->IsA(ExpectedClass))
	{
		OutAsset = nullptr;
		OutError = FText::Format(
			FText::FromString(TEXT("Could not create Demo asset at {0}.")),
			FText::FromString(ObjectPath.ToString()));
		return false;
	}

	bOutCreated = true;
	return true;
}

void RollBackCreatedAsset(UObject* Asset, const bool bWasSaved)
{
	if (Asset == nullptr)
	{
		return;
	}

	UPackage* Package = Asset->GetPackage();
	const FString PackageFilename = Package != nullptr
		? FPackageName::LongPackageNameToFilename(
			Package->GetName(), FPackageName::GetAssetPackageExtension())
		: FString();
	if (bWasSaved)
	{
		UPackage::WaitForAsyncFileWrites();
	}
	if (bWasSaved && !PackageFilename.IsEmpty())
	{
		// This path is derived from the exact object that this invocation
		// created. Never delete a package that was not created by us.
		IFileManager::Get().Delete(*PackageFilename, false, true, false);
	}
	FAssetRegistryModule::AssetDeleted(Asset);
	Asset->ClearFlags(RF_Public | RF_Standalone | RF_Transactional);
	Asset->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
	Asset->MarkAsGarbage();
	if (Package != nullptr && Package != GetTransientPackage())
	{
		Package->SetDirtyFlag(false);
		Package->MarkAsGarbage();
	}
}

bool SaveAssetPackage(UObject* Asset, FText& OutError)
{
	if (Asset == nullptr || Asset->GetPackage() == nullptr)
	{
		OutError = FText::FromString(TEXT("Cannot save a missing Demo asset package."));
		return false;
	}

	const FString Filename = FPackageName::LongPackageNameToFilename(
		Asset->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	const FSavePackageResultStruct SaveResult = UPackage::Save(
		Asset->GetPackage(), Asset, *Filename, SaveArgs);
	if (!IsSuccessful(SaveResult.Result))
	{
		OutError = FText::Format(
			FText::FromString(TEXT("Could not save Demo asset package {0}.")),
			FText::FromString(Asset->GetPackage()->GetName()));
		return false;
	}
	return true;
}

FStoryWorkspaceBootstrapOperations MakeDefaultOperations()
{
	FStoryWorkspaceBootstrapOperations Operations;
	Operations.SaveAsset = [](UObject* Asset, FText& OutError)
	{
		return SaveAssetPackage(Asset, OutError);
	};
	return Operations;
}
}

void FStoryWorkspaceConsoleCommandRegistration::Reconcile(
	IConsoleCommand*& OwnedCommand,
	const TCHAR* CommandName,
	const FStoryWorkspaceConsoleCommandRegistryAccess& Registry)
{
	check(CommandName != nullptr);
	check(Registry.FindCurrent);
	check(Registry.Register);
	check(Registry.Unregister);
	IConsoleObject* const CurrentCommand = Registry.FindCurrent(CommandName);
	if (OwnedCommand != nullptr && CurrentCommand == OwnedCommand)
	{
		return;
	}
	if (CurrentCommand != nullptr)
	{
		// A new module instance replaces a stale exact command. An older
		// instance can later see that its pointer is no longer current and
		// therefore will not remove this newer command.
		Registry.Unregister(CurrentCommand);
	}
	OwnedCommand = Registry.Register(CommandName);
}

void FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
	IConsoleCommand*& OwnedCommand,
	const TCHAR* CommandName,
	const FStoryWorkspaceConsoleCommandRegistryAccess& Registry)
{
	check(CommandName != nullptr);
	check(Registry.FindCurrent);
	check(Registry.Unregister);
	if (OwnedCommand != nullptr && Registry.FindCurrent(CommandName) == OwnedCommand)
	{
		Registry.Unregister(OwnedCommand);
	}
	OwnedCommand = nullptr;
}

const TCHAR* FStoryWorkspaceBootstrap::DemoCatalogObjectPath()
{
	return DemoCatalogPath;
}

const TCHAR* FStoryWorkspaceBootstrap::DemoCampaignObjectPath()
{
	return DemoCampaignPath;
}

const TCHAR* FStoryWorkspaceBootstrap::DemoCommandName()
{
	return DemoCommand;
}

FStoryWorkspaceBootstrap::FCreateResult FStoryWorkspaceBootstrap::CreateDemoAssets()
{
	return CreateAssetsAtPaths(
		{FString(DemoCatalogPath), FString(DemoCampaignPath)},
		MakeDefaultOperations());
}

FStoryWorkspaceBootstrap::FCreateResult FStoryWorkspaceBootstrap::CreateAssetsAtPaths(
	const FStoryWorkspaceBootstrapPaths& Paths,
	const FStoryWorkspaceBootstrapOperations& InOperations)
{
	FCreateResult Result;
	FText Error;
	UObject* CatalogObject = nullptr;
	UObject* CampaignObject = nullptr;
	const FStoryWorkspaceBootstrapOperations Operations =
		InOperations.SaveAsset ? InOperations : MakeDefaultOperations();
	UStoryContentCatalog* OriginalCatalog = nullptr;
	bool bOriginalCampaignDirty = false;
	bool bCampaignWasLinked = false;
	bool bCatalogSaveAttempted = false;
	bool bCatalogWasSaved = false;
	bool bCampaignSaveAttempted = false;

	if (!CreateAssetIfMissing(
		FSoftObjectPath(Paths.CatalogObjectPath),
		UStoryContentCatalog::StaticClass(),
		CatalogObject,
		Result.bCreatedCatalog,
		Error))
	{
		Result.Error = Error;
		return Result;
	}
	Result.Catalog = Cast<UStoryContentCatalog>(CatalogObject);

	if (!CreateAssetIfMissing(
		FSoftObjectPath(Paths.CampaignObjectPath),
		UStoryCampaignDefinition::StaticClass(),
		CampaignObject,
		Result.bCreatedCampaign,
		Error))
	{
		if (Result.bCreatedCatalog)
		{
			RollBackCreatedAsset(Result.Catalog, false);
			Result.Catalog = nullptr;
		}
		if (Result.bCreatedCampaign)
		{
			RollBackCreatedAsset(Result.Campaign, false);
			Result.Campaign = nullptr;
		}
		Result.bCreatedCatalog = false;
		Result.bCreatedCampaign = false;
		Result.Error = Error;
		return Result;
	}
	Result.Campaign = Cast<UStoryCampaignDefinition>(CampaignObject);

	const bool bCampaignWasPreExisting = !Result.bCreatedCampaign;
	if (bCampaignWasPreExisting)
	{
		OriginalCatalog = Result.Campaign->ContentCatalog;
		bOriginalCampaignDirty = Result.Campaign->GetPackage() != nullptr
			&& Result.Campaign->GetPackage()->IsDirty();
	}

	// Save a newly created Catalog before changing any pre-existing Campaign.
	// This keeps a catalog-save failure side-effect free for authored Campaigns.
	if (Result.bCreatedCatalog)
	{
		bCatalogSaveAttempted = true;
		if (!Operations.SaveAsset(Result.Catalog, Error))
		{
			RollBackCreatedAsset(Result.Catalog, true);
			if (Result.bCreatedCampaign)
			{
				RollBackCreatedAsset(Result.Campaign, false);
				Result.Campaign = nullptr;
				Result.bCreatedCampaign = false;
			}
			Result.Catalog = nullptr;
			Result.bCreatedCatalog = false;
			Result.Error = Error;
			return Result;
		}
		bCatalogWasSaved = true;
		Result.bModified = true;
	}

	if (Result.bCreatedCampaign)
	{
		Result.Campaign->CampaignID = TEXT("Campaign.Demo");
		Result.Campaign->ContentCatalog = Result.Catalog;
		Result.bModified = true;
	}
	else if (Result.Campaign->ContentCatalog == nullptr)
	{
		Result.Campaign->Modify();
		Result.Campaign->ContentCatalog = Result.Catalog;
		Result.Campaign->MarkPackageDirty();
		bCampaignWasLinked = true;
		Result.bModified = true;
	}
	else if (Result.Campaign->ContentCatalog != Result.Catalog)
	{
		AddWarning(Result, TEXT("Existing Campaign has a different Content Catalog; authored data was preserved."));
	}

	const bool bCampaignNeedsSave = Result.bCreatedCampaign || bCampaignWasLinked;
	if (bCampaignNeedsSave)
	{
		bCampaignSaveAttempted = true;
		if (!Operations.SaveAsset(Result.Campaign, Error))
		{
			if (bCampaignWasPreExisting && bCampaignWasLinked)
			{
				Result.Campaign->ContentCatalog = OriginalCatalog;
				if (Result.Campaign->GetPackage() != nullptr)
				{
					Result.Campaign->GetPackage()->SetDirtyFlag(bOriginalCampaignDirty);
				}
			}
			if (Result.bCreatedCampaign)
			{
				RollBackCreatedAsset(Result.Campaign, bCampaignSaveAttempted);
			}
			if (Result.bCreatedCatalog)
			{
				RollBackCreatedAsset(Result.Catalog, bCatalogSaveAttempted && bCatalogWasSaved);
			}
			Result.Campaign = bCampaignWasPreExisting ? Result.Campaign : nullptr;
			Result.Catalog = Result.bCreatedCatalog ? nullptr : Result.Catalog;
			Result.bCreatedCampaign = false;
			Result.bCreatedCatalog = false;
			Result.bModified = false;
			Result.Error = Error;
			return Result;
		}
	}
	Result.bSuccess = true;
	return Result;
}

bool FStoryWorkspaceBootstrap::SaveAssetPackageForTesting(UObject* Asset, FText& OutError)
{
	return SaveAssetPackage(Asset, OutError);
}

void FStoryWorkspaceBootstrap::CleanupCreatedAssetForTesting(UObject* Asset, const bool bWasSaved)
{
	RollBackCreatedAsset(Asset, bWasSaved);
}

bool FStoryWorkspaceBootstrap::NormalizeDeferredCommands(TArray<FString>& InOutCommands)
{
	bool bNormalized = false;
	for (int32 Index = 0; Index < InOutCommands.Num(); ++Index)
	{
		if (InOutCommands[Index].Equals(TEXT("StoryWorkspace.CreateDemoAssets;Quit"), ESearchCase::IgnoreCase))
		{
			bNormalized = true;
			InOutCommands[Index] = DemoCommand;
			InOutCommands.Insert(TEXT("Quit"), Index + 1);
			++Index;
		}
	}
	return bNormalized;
}

bool FStoryWorkspaceBootstrap::CreateDemoAssets(
	UStoryContentCatalog*& OutCatalog,
	UStoryCampaignDefinition*& OutCampaign,
	FText& OutError,
	TArray<FText>* OutWarnings)
{
	const FCreateResult Result = CreateDemoAssets();
	OutCatalog = Result.Catalog;
	OutCampaign = Result.Campaign;
	OutError = Result.Error;
	if (OutWarnings != nullptr)
	{
		*OutWarnings = Result.Warnings;
	}
	return Result.bSuccess;
}

void FStoryWorkspaceBootstrap::ExecuteConsoleCommand(
	const TArray<FString>& Arguments,
	FOutputDevice& OutputDevice)
{
	const FCreateResult Result = CreateDemoAssets();
	if (Result.bSuccess)
	{
		OutputDevice.Logf(
			TEXT("StoryWorkspace.CreateDemoAssets succeeded: Catalog=%s Campaign=%s %s"),
			Result.Catalog != nullptr ? *Result.Catalog->GetPathName() : TEXT("<null>"),
			Result.Campaign != nullptr ? *Result.Campaign->GetPathName() : TEXT("<null>"),
			Result.bModified ? TEXT("(created/modified)") : TEXT("(reused unchanged)"));
		for (const FText& Warning : Result.Warnings)
		{
			OutputDevice.Logf(TEXT("Warning: %s"), *Warning.ToString());
		}
	}
	else
	{
		OutputDevice.Logf(TEXT("StoryWorkspace.CreateDemoAssets failed: %s"), *Result.Error.ToString());
	}
}

void FStoryWorkspaceBootstrap::ExecuteConsoleCommandNoArgs()
{
	const FCreateResult Result = CreateDemoAssets();
	if (Result.bSuccess)
	{
		UE_LOG(
			LogStoryWorkspaceBootstrap,
			Log,
			TEXT("StoryWorkspace.CreateDemoAssets succeeded: Catalog=%s Campaign=%s %s"),
			Result.Catalog != nullptr ? *Result.Catalog->GetPathName() : TEXT("<null>"),
			Result.Campaign != nullptr ? *Result.Campaign->GetPathName() : TEXT("<null>"),
			Result.bModified ? TEXT("(created/modified)") : TEXT("(reused unchanged)"));
		for (const FText& Warning : Result.Warnings)
		{
			UE_LOG(LogStoryWorkspaceBootstrap, Warning, TEXT("%s"), *Warning.ToString());
		}
	}
	else
	{
		UE_LOG(LogStoryWorkspaceBootstrap, Error, TEXT("StoryWorkspace.CreateDemoAssets failed: %s"), *Result.Error.ToString());
	}
}
