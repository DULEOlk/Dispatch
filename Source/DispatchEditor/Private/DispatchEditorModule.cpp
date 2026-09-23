#include "DispatchEditorModule.h"

#include "AssetToolsModule.h"
#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"
#include "IAssetTools.h"
#include "Modules/ModuleManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryFoundationSampleBuilder.h"
#include "StoryWorkspace/StoryPreviewMapBootstrap.h"
#include "StoryWorkspace/StoryLegacyMigrationReport.h"
#include "StoryWorkspace/StoryWorkspaceBootstrap.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"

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

FStoryWorkspaceDeferredCommandExitRequests FDispatchEditorModule::NormalizeDeferredStoryWorkspaceCommands(
	TArray<FString>& InOutCommands)
{
	FStoryWorkspaceDeferredCommandExitRequests ExitRequests;
	ExitRequests.bDemoCommand = FStoryWorkspaceBootstrap::NormalizeDeferredCommands(InOutCommands);
	ExitRequests.bPreviewMapCommand = FStoryPreviewMapBootstrap::NormalizeDeferredCommands(InOutCommands);
	ExitRequests.bFoundationSampleDryRunCommand = FStoryFoundationSampleBuilder::NormalizeDeferredCommand(
		InOutCommands, FStoryFoundationSampleBuilder::DryRunCommandName());
	ExitRequests.bFoundationSampleApplyCommand = FStoryFoundationSampleBuilder::NormalizeDeferredCommand(
		InOutCommands, FStoryFoundationSampleBuilder::ApplyCommandName());
	return ExitRequests;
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
		[](const IConsoleObject* Object)
		{
			return Object != nullptr
				&& FCString::Strcmp(Object->GetHelp(), FStoryWorkspaceBootstrap::DemoCommandHelp()) == 0;
		},
		[this](const TCHAR* Name)
		{
			return IConsoleManager::Get().RegisterConsoleCommand(
				Name,
				FStoryWorkspaceBootstrap::DemoCommandHelp(),
				FConsoleCommandDelegate::CreateLambda([this]()
				{
					FStoryWorkspaceBootstrap::ExecuteConsoleCommandNoArgs();
					if (bRequestExitAfterStoryWorkspaceDemoCommand)
					{
						FPlatformMisc::RequestExit(false);
					}
				}));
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
	const FStoryWorkspaceConsoleCommandRegistryAccess PreviewMapConsoleRegistry = {
		[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
		[](const IConsoleObject* Object)
		{
			return Object != nullptr
				&& FCString::Strcmp(Object->GetHelp(), FStoryPreviewMapBootstrap::PreviewMapCommandHelp()) == 0;
		},
		[this](const TCHAR* Name)
		{
			return IConsoleManager::Get().RegisterConsoleCommand(
				Name,
				FStoryPreviewMapBootstrap::PreviewMapCommandHelp(),
				FConsoleCommandDelegate::CreateLambda([this]()
				{
					FStoryPreviewMapBootstrap::ExecuteConsoleCommandNoArgs();
					if (bRequestExitAfterStoryWorkspacePreviewMapCommand)
					{
						FPlatformMisc::RequestExit(false);
					}
				}));
		},
		[](IConsoleObject* Object)
		{
			if (Object != nullptr)
			{
				IConsoleManager::Get().UnregisterConsoleObject(Object);
			}
		}};
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(
		StoryWorkspacePreviewMapCommand,
		FStoryPreviewMapBootstrap::PreviewMapCommandName(),
		PreviewMapConsoleRegistry);
	const auto MakeFoundationSampleRegistry = [](const TCHAR* Help, const TFunction<void()>& Execute, bool* ExitAfter)
	{
		return FStoryWorkspaceConsoleCommandRegistryAccess{
			[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
			[Help](const IConsoleObject* Object)
			{
				return Object != nullptr && FCString::Strcmp(Object->GetHelp(), Help) == 0;
			},
			[Execute, ExitAfter, Help](const TCHAR* Name)
			{
				return IConsoleManager::Get().RegisterConsoleCommand(
					Name,
					Help,
					FConsoleCommandDelegate::CreateLambda([Execute, ExitAfter]()
					{
						Execute();
						if (*ExitAfter)
						{
							FPlatformMisc::RequestExit(false);
						}
					}));
			},
			[](IConsoleObject* Object)
			{
				if (Object != nullptr) IConsoleManager::Get().UnregisterConsoleObject(Object);
			}};
	};
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(
		StoryFoundationSampleDryRunCommand,
		FStoryFoundationSampleBuilder::DryRunCommandName(),
		MakeFoundationSampleRegistry(
			FStoryFoundationSampleBuilder::DryRunCommandHelp(),
			[]() { FStoryFoundationSampleBuilder::ExecuteDryRunCommand(); },
			&bRequestExitAfterFoundationSampleDryRunCommand));
	FStoryWorkspaceConsoleCommandRegistration::Reconcile(
		StoryFoundationSampleApplyCommand,
		FStoryFoundationSampleBuilder::ApplyCommandName(),
		MakeFoundationSampleRegistry(
			FStoryFoundationSampleBuilder::ApplyCommandHelp(),
			[]() { FStoryFoundationSampleBuilder::ExecuteApplyCommand(); },
			&bRequestExitAfterFoundationSampleApplyCommand));
	if (IConsoleManager::Get().FindConsoleObject(
		FStoryLegacyMigrationReportService::ReportCommandName()) == nullptr)
	{
		StoryMigrationReportCommand = IConsoleManager::Get().RegisterConsoleCommand(
			FStoryLegacyMigrationReportService::ReportCommandName(),
			FStoryLegacyMigrationReportService::ReportCommandHelp(),
			FConsoleCommandWithArgsAndOutputDeviceDelegate::CreateStatic(
				&FStoryLegacyMigrationReportService::ExecuteReportCommand));
	}
	DeferredCommandNormalizationHandle = FCoreDelegates::OnFEngineLoopInitComplete.AddRaw(
		this, &FDispatchEditorModule::NormalizeDeferredStoryWorkspaceCommand);
}

void FDispatchEditorModule::ShutdownModule()
{
	if (DeferredCommandNormalizationHandle.IsValid())
	{
		FCoreDelegates::OnFEngineLoopInitComplete.Remove(DeferredCommandNormalizationHandle);
		DeferredCommandNormalizationHandle.Reset();
	}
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
			[](const IConsoleObject* Object)
			{
				return Object != nullptr
					&& FCString::Strcmp(Object->GetHelp(), FStoryWorkspaceBootstrap::DemoCommandHelp()) == 0;
			},
			{},
			[](IConsoleObject* Object)
			{
				if (Object != nullptr)
				{
					IConsoleManager::Get().UnregisterConsoleObject(Object);
				}
			}});
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		StoryWorkspacePreviewMapCommand,
		FStoryPreviewMapBootstrap::PreviewMapCommandName(),
		{
			[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
			[](const IConsoleObject* Object)
			{
				return Object != nullptr
					&& FCString::Strcmp(Object->GetHelp(), FStoryPreviewMapBootstrap::PreviewMapCommandHelp()) == 0;
			},
			{},
			[](IConsoleObject* Object)
			{
				if (Object != nullptr)
				{
					IConsoleManager::Get().UnregisterConsoleObject(Object);
				}
			}});
	const auto MakeFoundationSampleReleaseRegistry = [](const TCHAR* Help)
	{
		return FStoryWorkspaceConsoleCommandRegistryAccess{
			[](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleObject(Name); },
			[Help](const IConsoleObject* Object)
			{
				return Object != nullptr && FCString::Strcmp(Object->GetHelp(), Help) == 0;
			},
			{},
			[](IConsoleObject* Object)
			{
				if (Object != nullptr) IConsoleManager::Get().UnregisterConsoleObject(Object);
			}};
	};
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		StoryFoundationSampleDryRunCommand,
		FStoryFoundationSampleBuilder::DryRunCommandName(),
		MakeFoundationSampleReleaseRegistry(FStoryFoundationSampleBuilder::DryRunCommandHelp()));
	FStoryWorkspaceConsoleCommandRegistration::ReleaseIfOwned(
		StoryFoundationSampleApplyCommand,
		FStoryFoundationSampleBuilder::ApplyCommandName(),
		MakeFoundationSampleReleaseRegistry(FStoryFoundationSampleBuilder::ApplyCommandHelp()));
	if (StoryMigrationReportCommand != nullptr)
	{
		IConsoleManager::Get().UnregisterConsoleObject(StoryMigrationReportCommand);
		StoryMigrationReportCommand = nullptr;
	}
}

void FDispatchEditorModule::NormalizeDeferredStoryWorkspaceCommand()
{
	if (GEngine != nullptr)
	{
		const FStoryWorkspaceDeferredCommandExitRequests ExitRequests =
			NormalizeDeferredStoryWorkspaceCommands(GEngine->DeferredCommands);
		bRequestExitAfterStoryWorkspaceDemoCommand = ExitRequests.bDemoCommand;
		bRequestExitAfterStoryWorkspacePreviewMapCommand = ExitRequests.bPreviewMapCommand;
		bRequestExitAfterFoundationSampleDryRunCommand = ExitRequests.bFoundationSampleDryRunCommand;
		bRequestExitAfterFoundationSampleApplyCommand = ExitRequests.bFoundationSampleApplyCommand;
	}
}

IMPLEMENT_MODULE(FDispatchEditorModule, DispatchEditor)
