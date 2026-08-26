#include "DispatchEditorModule.h"

#include "AssetToolsModule.h"
#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "IAssetTools.h"
#include "Modules/ModuleManager.h"

void FDispatchEditorModule::StartupModule()
{
	if (StoryCampaignAssetActions.IsValid())
	{
		return;
	}

	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(
		TEXT("AssetTools")).Get();
	StoryCampaignAssetActions = MakeShared<FAssetTypeActions_StoryCampaign>();
	AssetTools.RegisterAssetTypeActions(StoryCampaignAssetActions.ToSharedRef());
}

void FDispatchEditorModule::ShutdownModule()
{
	if (StoryCampaignAssetActions.IsValid()
		&& FModuleManager::Get().IsModuleLoaded(TEXT("AssetTools")))
	{
		FModuleManager::GetModuleChecked<FAssetToolsModule>(TEXT("AssetTools"))
			.Get()
			.UnregisterAssetTypeActions(StoryCampaignAssetActions.ToSharedRef());
	}
	StoryCampaignAssetActions.Reset();
}

IMPLEMENT_MODULE(FDispatchEditorModule, DispatchEditor)
