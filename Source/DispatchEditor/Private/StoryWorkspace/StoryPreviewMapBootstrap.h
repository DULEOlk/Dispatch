#pragma once

#include "CoreMinimal.h"

class UWorld;

/** Test seam for failure handling; production uses the default exact-map operations. */
struct FStoryPreviewMapBootstrapOperations
{
	TFunction<bool(UWorld*, FText&)> SaveWorld;
	TFunction<bool(const FString&, FText&)> DeleteMapFile;
};

/** Creates one editor-only, empty preview UWorld without changing the editor's current world. */
class FStoryPreviewMapBootstrap final
{
public:
	static const TCHAR* PreviewMapObjectPath();
	static const TCHAR* PreviewMapCommandName();
	static const TCHAR* PreviewMapCommandHelp();

	static UWorld* EnsurePreviewMap(FText& OutError);
	static UWorld* EnsurePreviewMapAtPath(
		const FString& ObjectPath,
		FText& OutError,
		const FStoryPreviewMapBootstrapOperations& Operations = {});
	static void CleanupCreatedWorldForTesting(UWorld* World, bool bWasSaved);
	static bool NormalizeDeferredCommands(TArray<FString>& InOutCommands);
	static void ExecuteConsoleCommandNoArgs();
};
