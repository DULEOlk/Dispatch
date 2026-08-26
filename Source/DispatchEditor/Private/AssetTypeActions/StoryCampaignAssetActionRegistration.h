#pragma once

#include "CoreMinimal.h"

class IAssetTypeActions;

struct FStoryCampaignAssetActionRegistryAccess
{
	TFunction<TSharedPtr<IAssetTypeActions>(UClass*)> FindCurrentForClass;
	TFunction<void(const TSharedRef<IAssetTypeActions>&)> Register;
	TFunction<void(const TSharedRef<IAssetTypeActions>&)> Unregister;
};

class FStoryCampaignAssetActionRegistration
{
public:
	static void Reconcile(
		UClass* ExactSupportedClass,
		const TSharedRef<IAssetTypeActions>& OwnedAction,
		const FStoryCampaignAssetActionRegistryAccess& Registry);

	static void ReleaseIfOwned(
		UClass* ExactSupportedClass,
		const TSharedRef<IAssetTypeActions>& OwnedAction,
		const FStoryCampaignAssetActionRegistryAccess& Registry);
};
