#include "StoryWorkspace/StoryPreviewMapBootstrap.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "DirectoryWatcherModule.h"
#include "Engine/World.h"
#include "Factories/WorldFactory.h"
#include "IAssetTools.h"
#include "IDirectoryWatcher.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogStoryPreviewMapBootstrap, Log, All);

const TCHAR* PreviewMapPath = TEXT("/Game/Developers/StoryPreview/L_StoryUIPreview.L_StoryUIPreview");
const TCHAR* PreviewMapCommand = TEXT("StoryWorkspace.CreatePreviewMap");
const TCHAR* PreviewMapCommandHelpText =
	TEXT("DispatchEditor StoryWorkspace preview-map bootstrap command [preview-map-owned-marker]");

void SettleAssetRegistry()
{
	if (FDirectoryWatcherModule* DirectoryWatcher =
		FModuleManager::GetModulePtr<FDirectoryWatcherModule>(TEXT("DirectoryWatcher")))
	{
		if (IDirectoryWatcher* Watcher = DirectoryWatcher->Get())
		{
			Watcher->Tick(-1.0f);
		}
	}
	FAssetRegistryModule::TickAssetRegistry(-1.0f);
	FAssetRegistryModule::GetRegistry().WaitForCompletion();
	FAssetRegistryModule::TickAssetRegistry(-1.0f);
}

UObject* FindDestinationObject(const FSoftObjectPath& ObjectPath)
{
	if (UObject* LoadedObject = ObjectPath.ResolveObject())
	{
		return LoadedObject;
	}
	IAssetRegistry& AssetRegistry =
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	if (const FAssetData AssetData = AssetRegistry.GetAssetByObjectPath(ObjectPath); AssetData.IsValid())
	{
		return AssetData.GetAsset();
	}
	return StaticFindObject(UObject::StaticClass(), nullptr, *ObjectPath.ToString());
}

bool DestinationPackageExists(const FSoftObjectPath& ObjectPath)
{
	return FPackageName::DoesPackageExist(ObjectPath.GetLongPackageName())
		|| FindPackage(nullptr, *ObjectPath.GetLongPackageName()) != nullptr;
}

bool SaveWorldPackage(UWorld* World, FText& OutError)
{
	if (World == nullptr || World->GetPackage() == nullptr)
	{
		OutError = FText::FromString(TEXT("Cannot save a missing preview map world."));
		return false;
	}
	const FString Filename = FPackageName::LongPackageNameToFilename(
		World->GetPackage()->GetName(), FPackageName::GetMapPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	const FSavePackageResultStruct SaveResult = UPackage::Save(World->GetPackage(), World, *Filename, SaveArgs);
	if (!IsSuccessful(SaveResult.Result))
	{
		OutError = FText::Format(
			FText::FromString(TEXT("Could not save preview map package {0}.")),
			FText::FromString(World->GetPackage()->GetName()));
		return false;
	}
	return true;
}

FStoryPreviewMapBootstrapOperations MakeDefaultOperations()
{
	FStoryPreviewMapBootstrapOperations Operations;
	Operations.SaveWorld = [](UWorld* World, FText& OutError)
	{
		return SaveWorldPackage(World, OutError);
	};
	Operations.DeleteMapFile = [](const FString& Filename, FText& OutError)
	{
		if (!IFileManager::Get().Delete(*Filename, false, true, false))
		{
			OutError = FText::Format(
				FText::FromString(TEXT("Could not delete exact preview map file {0}.")),
				FText::FromString(Filename));
			return false;
		}
		return true;
	};
	return Operations;
}

bool RollBackCreatedWorld(
	UWorld* World,
	const bool bWasSaved,
	const TFunction<bool(const FString&, FText&)>& DeleteMapFile,
	FText& OutError)
{
	if (World == nullptr)
	{
		return true;
	}

	UPackage* const Package = World->GetPackage();
	const FSoftObjectPath OriginalObjectPath(World);
	const FString OriginalPackageName = Package != nullptr ? Package->GetName() : FString();
	const FString Filename = Package != nullptr
		? FPackageName::LongPackageNameToFilename(OriginalPackageName, FPackageName::GetMapPackageExtension())
		: FString();
	if (bWasSaved)
	{
		UPackage::WaitForAsyncFileWrites();
		SettleAssetRegistry();
		// The filename is derived only from this invocation's newly created UWorld.
		// Never delete an existing or unrelated map package.
		if (!Filename.IsEmpty() && FPaths::FileExists(Filename)
			&& (!DeleteMapFile(Filename, OutError) || FPaths::FileExists(Filename)))
		{
			if (OutError.IsEmpty())
			{
				OutError = FText::Format(
					FText::FromString(TEXT("Could not clean up exact preview map file {0}.")),
					FText::FromString(Filename));
			}
			return false;
		}
	}

	// AssetTools initializes newly-created UWorld assets. Tear that lifecycle down
	// before detaching the object/package so rollback does not leave live world
	// subsystems behind. This world was never installed in an engine world context.
	if (World->IsInitialized())
	{
		World->DestroyWorld(false);
	}

	FAssetRegistryModule::AssetDeleted(World);
	if (Package != nullptr && Package != GetTransientPackage())
	{
		FAssetRegistryModule::PackageDeleted(Package);
	}
	World->ClearFlags(RF_Public | RF_Standalone | RF_Transactional);
	World->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
	World->MarkAsGarbage();
	if (Package != nullptr && Package != GetTransientPackage())
	{
		Package->SetDirtyFlag(false);
		const ERenameFlags PackageRenameFlags =
			REN_ForceNoResetLoaders | REN_DoNotDirty | REN_DontCreateRedirectors
			| REN_NonTransactional | REN_SkipGeneratedClasses;
		const FName DetachedPackageName = MakeUniqueObjectName(
			nullptr,
			UPackage::StaticClass(),
			*FString::Printf(TEXT("%s_ROLLBACK"), *OriginalPackageName));
		if (!Package->Rename(*DetachedPackageName.ToString(), nullptr, PackageRenameFlags))
		{
			OutError = FText::Format(
				FText::FromString(TEXT("Could not detach exact preview map package {0} during rollback.")),
				FText::FromString(OriginalPackageName));
			return false;
		}
		Package->MarkAsGarbage();
	}
	if (bWasSaved && !Filename.IsEmpty())
	{
		FAssetRegistryModule::GetRegistry().ScanModifiedAssetFiles({Filename});
	}
	SettleAssetRegistry();
	if (FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(OriginalObjectPath).IsValid())
	{
		OutError = FText::Format(
			FText::FromString(TEXT("Asset Registry retained exact preview map {0} after rollback.")),
			FText::FromString(OriginalObjectPath.ToString()));
		return false;
	}
	return true;
}
}

const TCHAR* FStoryPreviewMapBootstrap::PreviewMapObjectPath()
{
	return PreviewMapPath;
}

const TCHAR* FStoryPreviewMapBootstrap::PreviewMapCommandName()
{
	return PreviewMapCommand;
}

const TCHAR* FStoryPreviewMapBootstrap::PreviewMapCommandHelp()
{
	return PreviewMapCommandHelpText;
}

UWorld* FStoryPreviewMapBootstrap::EnsurePreviewMap(FText& OutError)
{
	return EnsurePreviewMapAtPath(PreviewMapPath, OutError);
}

UWorld* FStoryPreviewMapBootstrap::EnsurePreviewMapAtPath(
	const FString& ObjectPathString,
	FText& OutError,
	const FStoryPreviewMapBootstrapOperations& InOperations)
{
	OutError = FText::GetEmpty();
	const FSoftObjectPath ObjectPath(ObjectPathString);
	if (!ObjectPath.IsValid())
	{
		OutError = FText::Format(FText::FromString(TEXT("Preview map path {0} is invalid.")),
			FText::FromString(ObjectPathString));
		return nullptr;
	}
	if (UObject* ExistingObject = FindDestinationObject(ObjectPath))
	{
		if (UWorld* ExistingWorld = Cast<UWorld>(ExistingObject))
		{
			return ExistingWorld;
		}
		OutError = FText::Format(
			FText::FromString(TEXT("Preview map destination {0} contains {1}, expected UWorld; it was not replaced.")),
			FText::FromString(ObjectPath.ToString()),
			FText::FromString(ExistingObject->GetClass()->GetPathName()));
		return nullptr;
	}
	if (DestinationPackageExists(ObjectPath))
	{
		OutError = FText::Format(
			FText::FromString(TEXT("Preview map package {0} already exists without its expected UWorld; it was not replaced.")),
			FText::FromString(ObjectPath.GetLongPackageName()));
		return nullptr;
	}

	FStoryPreviewMapBootstrapOperations Operations = MakeDefaultOperations();
	if (InOperations.SaveWorld)
	{
		Operations.SaveWorld = InOperations.SaveWorld;
	}
	if (InOperations.DeleteMapFile)
	{
		Operations.DeleteMapFile = InOperations.DeleteMapFile;
	}
	UWorldFactory* const Factory = NewObject<UWorldFactory>();
	UWorld* const CreatedWorld = Cast<UWorld>(
		FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().CreateAsset(
			ObjectPath.GetAssetName(),
			FPackageName::GetLongPackagePath(ObjectPath.GetLongPackageName()),
			UWorld::StaticClass(),
			Factory));
	if (CreatedWorld == nullptr || CreatedWorld->GetPathName() != ObjectPath.ToString())
	{
		OutError = FText::Format(FText::FromString(TEXT("Could not create preview map at {0}.")),
			FText::FromString(ObjectPath.ToString()));
		return nullptr;
	}
	CreatedWorld->MarkPackageDirty();
	if (!Operations.SaveWorld(CreatedWorld, OutError))
	{
		const FString Filename = FPackageName::LongPackageNameToFilename(
			CreatedWorld->GetPackage()->GetName(), FPackageName::GetMapPackageExtension());
		FText CleanupError;
		const bool bSavedFileExists = FPaths::FileExists(Filename);
		if (!RollBackCreatedWorld(CreatedWorld, bSavedFileExists, Operations.DeleteMapFile, CleanupError))
		{
			OutError = CleanupError;
		}
		return nullptr;
	}
	return CreatedWorld;
}

void FStoryPreviewMapBootstrap::CleanupCreatedWorldForTesting(UWorld* World, const bool bWasSaved)
{
	FText IgnoredError;
	RollBackCreatedWorld(World, bWasSaved, MakeDefaultOperations().DeleteMapFile, IgnoredError);
}

bool FStoryPreviewMapBootstrap::NormalizeDeferredCommands(TArray<FString>& InOutCommands)
{
	bool bNormalized = false;
	for (int32 Index = 0; Index < InOutCommands.Num(); ++Index)
	{
		if (InOutCommands[Index].Equals(TEXT("StoryWorkspace.CreatePreviewMap;Quit"), ESearchCase::IgnoreCase))
		{
			bNormalized = true;
			InOutCommands[Index] = PreviewMapCommand;
			InOutCommands.Insert(TEXT("Quit"), Index + 1);
			++Index;
		}
	}
	return bNormalized;
}

void FStoryPreviewMapBootstrap::ExecuteConsoleCommandNoArgs()
{
	FText Error;
	if (UWorld* const World = EnsurePreviewMap(Error))
	{
		UE_LOG(LogStoryPreviewMapBootstrap, Log,
			TEXT("StoryWorkspace.CreatePreviewMap succeeded: World=%s"), *World->GetPathName());
	}
	else
	{
		UE_LOG(LogStoryPreviewMapBootstrap, Error,
			TEXT("StoryWorkspace.CreatePreviewMap failed: %s"), *Error.ToString());
	}
}
