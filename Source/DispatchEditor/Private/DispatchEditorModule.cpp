#include "DispatchEditorModule.h"

#include "AssetToolsModule.h"
#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"
#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"
#include "IAssetTools.h"
#include "Modules/ModuleManager.h"
#include "Story/Narrative/StoryCampaignDefinition.h"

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
	if (StoryCampaignAssetActions.IsValid())
	{
		return;
	}

	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(
		TEXT("AssetTools")).Get();
	StoryCampaignAssetActions = MakeShared<FAssetTypeActions_StoryCampaign>();
	FStoryCampaignAssetActionRegistration::Reconcile(
		UStoryCampaignDefinition::StaticClass(),
		StoryCampaignAssetActions.ToSharedRef(),
		MakeRegistryAccess(AssetTools));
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
}

IMPLEMENT_MODULE(FDispatchEditorModule, DispatchEditor)
