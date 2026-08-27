#pragma once

#include "Modules/ModuleInterface.h"

class IAssetTypeActions;
struct IConsoleCommand;

class FDispatchEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

#if WITH_DEV_AUTOMATION_TESTS
	TSharedPtr<IAssetTypeActions> GetStoryCampaignAssetActionsForTesting() const
	{
		return StoryCampaignAssetActions;
	}
#endif

private:
	TSharedPtr<IAssetTypeActions> StoryCampaignAssetActions;
	IConsoleCommand* StoryWorkspaceDemoCommand = nullptr;
	IConsoleCommand* StoryWorkspaceDemoCommandWithQuit = nullptr;
};
