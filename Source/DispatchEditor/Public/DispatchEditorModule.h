#pragma once

#include "Modules/ModuleInterface.h"

class IAssetTypeActions;
struct IConsoleCommand;

struct FStoryWorkspaceDeferredCommandExitRequests
{
	bool bDemoCommand = false;
	bool bPreviewMapCommand = false;
};

class FDispatchEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	static FStoryWorkspaceDeferredCommandExitRequests NormalizeDeferredStoryWorkspaceCommands(
		TArray<FString>& InOutCommands);

#if WITH_DEV_AUTOMATION_TESTS
	TSharedPtr<IAssetTypeActions> GetStoryCampaignAssetActionsForTesting() const
	{
		return StoryCampaignAssetActions;
	}
#endif

private:
	void NormalizeDeferredStoryWorkspaceCommand();

	TSharedPtr<IAssetTypeActions> StoryCampaignAssetActions;
	IConsoleCommand* StoryWorkspaceDemoCommand = nullptr;
	IConsoleCommand* StoryWorkspacePreviewMapCommand = nullptr;
	FDelegateHandle DeferredCommandNormalizationHandle;
	bool bRequestExitAfterStoryWorkspaceDemoCommand = false;
	bool bRequestExitAfterStoryWorkspacePreviewMapCommand = false;
};
