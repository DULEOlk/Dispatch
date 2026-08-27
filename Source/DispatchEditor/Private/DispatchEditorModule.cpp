#include "DispatchEditorModule.h"

#include "AssetToolsModule.h"
#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"
#include "IAssetTools.h"
#include "Modules/ModuleManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryWorkspaceBootstrap.h"
#include "HAL/IConsoleManager.h"

namespace
{
FStoryCampaignAssetActionRegistryAccess MakeRegistryAccess(IAssetTools& AssetTools)
{
	IAssetTools* const AssetToolsPtr = &AssetTools;
	return {
		[AssetToolsPtr](UClass* AssetClass)
		{
			return AssetToolsPtr->GetAssetTypeActionsForClass(AssetClass).Pin();
		},
		[AssetToolsPtr](const TSharedRef<IAssetTypeActions>& Action)
		{
			AssetToolsPtr->RegisterAssetTypeActions(Action);
		},
		[AssetToolsPtr](const TSharedRef<IAssetTypeActions>& Action)
		{
			AssetToolsPtr->UnregisterAssetTypeActions(Action);
		}};
}
}

void FDispatchEditorModule::StartupModule()
{
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(
		TEXT("AssetTools")).Get();
	if (!StoryCampaignAssetActions.IsValid())
	{
		StoryCampaignAssetActions = MakeShared<FAssetTypeActions_StoryCampaign>();
		FStoryCampaignAssetActionRegistration::Reconcile(
			UStoryCampaignDefinition::StaticClass(),
			StoryCampaignAssetActions.ToSharedRef(),
			MakeRegistryAccess(AssetTools));
	}

	const FStoryWorkspaceConsoleCommandRegistryAccess ConsoleRegistry = {
		[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
		[](const TCHAR* Name)
		{
			return IConsoleManager::Get().RegisterConsoleCommand(
				Name,
				TEXT("Create or reuse the canonical Demo Story Workspace assets."),
				FConsoleCommandDelegate::CreateStatic(
					&FStoryWorkspaceBootstrap::ExecuteConsoleCommandNoArgs));
		},
		[](IConsoleObject* Object)
		{
			if (Object != nullptr)
			{
				IConsoleManager::Get().UnregisterConsoleObject(Object);
			}
		}};
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(
		StoryWorkspaceDemoCommand,
		FStoryWorkspaceBootstrap::DemoCommandName(),
		ConsoleRegistry);
	// UE's -ExecCmds parser treats semicolon-separated text as one command.
	// Keep a module-owned compatibility entry so the documented
	// "...;Quit" invocation still creates assets and exits cleanly.
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(
		StoryWorkspaceDemoCommandWithQuit,
		TEXT("StoryWorkspace.CreateDemoAssets;Quit"),
		{
			ConsoleRegistry.FindCurrent,
			[](const TCHAR* Name)
			{
				return IConsoleManager::Get().RegisterConsoleCommand(
					Name,
					TEXT("Create Demo Story Workspace assets and quit."),
					FConsoleCommandDelegate::CreateStatic(
						&FStoryWorkspaceBootstrap::ExecuteConsoleCommandNoArgsAndQuit));
			},
			ConsoleRegistry.Unregister});
}

void FDispatchEditorModule::ShutdownModule()
{
	if (StoryCampaignAssetActions.IsValid()
		&& FModuleManager::Get().IsModuleLoaded(TEXT("AssetTools")))
	{
		IAssetTools& AssetTools =
			FModuleManager::GetModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
		FStoryCampaignAssetActionRegistration::ReleaseIfOwned(
			UStoryCampaignDefinition::StaticClass(),
			StoryCampaignAssetActions.ToSharedRef(),
			MakeRegistryAccess(AssetTools));
	}
	StoryCampaignAssetActions.Reset();

	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		StoryWorkspaceDemoCommand,
		FStoryWorkspaceBootstrap::DemoCommandName(),
		{
			[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
			{},
			[](IConsoleObject* Object)
			{
				if (Object != nullptr)
				{
					IConsoleManager::Get().UnregisterConsoleObject(Object);
				}
			}});
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		StoryWorkspaceDemoCommandWithQuit,
		TEXT("StoryWorkspace.CreateDemoAssets;Quit"),
		{
			[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
			{},
			[](IConsoleObject* Object)
			{
				if (Object != nullptr)
				{
					IConsoleManager::Get().UnregisterConsoleObject(Object);
				}
			}});
}

IMPLEMENT_MODULE(FDispatchEditorModule, DispatchEditor)
