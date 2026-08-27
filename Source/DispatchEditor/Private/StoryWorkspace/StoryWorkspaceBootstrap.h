#pragma once

#include "CoreMinimal.h"

struct IConsoleCommand;
class IConsoleObject;
class FOutputDevice;
class UObject;
class UStoryCampaignDefinition;
class UStoryContentCatalog;

/** Result of creating or reusing the canonical Demo Story Workspace assets. */
struct FStoryWorkspaceBootstrapResult
{
	UStoryContentCatalog* Catalog = nullptr;
	UStoryCampaignDefinition* Campaign = nullptr;
	FText Error;
	TArray<FText> Warnings;
	bool bSuccess = false;
	bool bModified = false;
	bool bCreatedCatalog = false;
	bool bCreatedCampaign = false;
};

struct FStoryWorkspaceBootstrapPaths
{
	FString CatalogObjectPath;
	FString CampaignObjectPath;
};

struct FStoryWorkspaceBootstrapOperations
{
	TFunction<bool(UObject*, FText&)> SaveAsset;
	TFunction<bool(const FString&, FText&)> DeletePackageFile;
};

/** Small seam which keeps console-command ownership testable without touching the global manager. */
struct FStoryWorkspaceConsoleCommandRegistryAccess
{
	TFunction<IConsoleObject*(const TCHAR*)> FindCurrent;
	TFunction<bool(const IConsoleObject*)> IsRecognized;
	TFunction<IConsoleCommand*(const TCHAR*)> Register;
	TFunction<void(IConsoleObject*)> Unregister;
};

class FStoryWorkspaceConsoleCommandRegistration
{
public:
	static bool Reconcile(
		IConsoleCommand*& OwnedCommand,
		const TCHAR* CommandName,
		const FStoryWorkspaceConsoleCommandRegistryAccess& Registry);

	static void ReleaseIfOwned(
		IConsoleCommand*& OwnedCommand,
		const TCHAR* CommandName,
		const FStoryWorkspaceConsoleCommandRegistryAccess& Registry);
};

class FStoryWorkspaceBootstrap final
{
public:
	using FCreateResult = FStoryWorkspaceBootstrapResult;

	static const TCHAR* DemoCatalogObjectPath();
	static const TCHAR* DemoCampaignObjectPath();
	static const TCHAR* DemoCommandName();
	static const TCHAR* DemoCommandHelp();

	static FCreateResult CreateDemoAssets();
	static FCreateResult CreateAssetsAtPaths(
		const FStoryWorkspaceBootstrapPaths& Paths,
		const FStoryWorkspaceBootstrapOperations& Operations = {});
	static bool SaveAssetPackageForTesting(UObject* Asset, FText& OutError);
	static void CleanupCreatedAssetForTesting(UObject* Asset, bool bWasSaved);
	static bool NormalizeDeferredCommands(TArray<FString>& InOutCommands);

	static bool CreateDemoAssets(
		UStoryContentCatalog*& OutCatalog,
		UStoryCampaignDefinition*& OutCampaign,
		FText& OutError,
		TArray<FText>* OutWarnings = nullptr);

	static void ExecuteConsoleCommand(
		const TArray<FString>& Arguments,
		FOutputDevice& OutputDevice);
	static void ExecuteConsoleCommandNoArgs();
};
