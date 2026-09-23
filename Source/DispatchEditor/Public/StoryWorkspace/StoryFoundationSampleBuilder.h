#pragma once

#include "CoreMinimal.h"

class UClueDefinition;
class UCommissionDefinition;
class UDayDefinition;
class UDialogueDefinition;
class UInferenceDefinition;
class ULetterDefinition;
class UNPCDefinition;
class UStoryCampaignDefinition;
class UStoryContentCatalog;
class UStoryEpisodeDefinition;

struct FStoryFoundationSampleAssetSpec
{
	FSoftObjectPath ObjectPath;
	UClass* AssetClass = nullptr;
};

struct FStoryFoundationSampleGraph
{
	UStoryCampaignDefinition* Campaign = nullptr;
	UStoryContentCatalog* Catalog = nullptr;
	UStoryEpisodeDefinition* Episode = nullptr;
	UDayDefinition* Day = nullptr;
	TArray<UNPCDefinition*> NPCs;
	UCommissionDefinition* Commission = nullptr;
	TArray<UClueDefinition*> Clues;
	UInferenceDefinition* Inference = nullptr;
	TArray<UDialogueDefinition*> ResultDialogues;
	ULetterDefinition* Letter = nullptr;
};

struct FStoryFoundationSampleBuildOptions
{
	FString RootPackagePath;
	TFunction<bool(const FSoftObjectPath&)> DestinationExists;
};

struct FStoryFoundationSampleApplyOperations
{
	TFunction<UObject*(const FStoryFoundationSampleAssetSpec&, FText&)> CreateAsset;
	TFunction<bool(UObject*, FText&)> SaveAsset;
	TFunction<bool(UObject*, bool, FText&)> RollbackCreatedAsset;
};

struct FStoryFoundationSampleBuildResult
{
	bool bSuccess = false;
	FText Error;
	TArray<FStoryFoundationSampleAssetSpec> Assets;
	FStoryFoundationSampleGraph Graph;
};

/** Guarded builder for the replaceable, development-only data-foundation sample. */
class FStoryFoundationSampleBuilder final
{
public:
	static const TCHAR* DefaultRootPackagePath();
	static const TCHAR* DryRunCommandName();
	static const TCHAR* DryRunCommandHelp();
	static const TCHAR* ApplyCommandName();
	static const TCHAR* ApplyCommandHelp();
	static bool NormalizeDeferredCommand(TArray<FString>& InOutCommands, const TCHAR* CommandName);
	static FStoryFoundationSampleBuildResult DryRun(
		const FStoryFoundationSampleBuildOptions& Options = {});
	static FStoryFoundationSampleBuildResult Apply(
		const FStoryFoundationSampleBuildOptions& Options = {},
		const FStoryFoundationSampleApplyOperations& Operations = {});
	static void ExecuteDryRunCommand();
	static void ExecuteApplyCommand();
};
