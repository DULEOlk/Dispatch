#include "AssetTypeActions/StoryCampaignAssetActionRegistration.h"

#include "IAssetTypeActions.h"

void FStoryCampaignAssetActionRegistration::Reconcile(
	UClass* ExactSupportedClass,
	const TSharedRef<IAssetTypeActions>& OwnedAction,
	const FStoryCampaignAssetActionRegistryAccess& Registry)
{
	check(ExactSupportedClass != nullptr);
	check(Registry.FindCurrentForClass);
	check(Registry.Register);
	check(Registry.Unregister);

	const TSharedPtr<IAssetTypeActions> CurrentAction =
		Registry.FindCurrentForClass(ExactSupportedClass);
	if (CurrentAction.Get() == &OwnedAction.Get())
	{
		return;
	}

	// GetAssetTypeActionsForClass may return an action inherited from a parent
	// class. Only an exact Campaign registration belongs to this slot.
	if (CurrentAction.IsValid()
		&& CurrentAction->GetSupportedClass() == ExactSupportedClass)
	{
		Registry.Unregister(CurrentAction.ToSharedRef());
	}

	Registry.Register(OwnedAction);
}

void FStoryCampaignAssetActionRegistration::ReleaseIfOwned(
	UClass* ExactSupportedClass,
	const TSharedRef<IAssetTypeActions>& OwnedAction,
	const FStoryCampaignAssetActionRegistryAccess& Registry)
{
	check(ExactSupportedClass != nullptr);
	check(Registry.FindCurrentForClass);
	check(Registry.Unregister);

	const TSharedPtr<IAssetTypeActions> CurrentAction =
		Registry.FindCurrentForClass(ExactSupportedClass);
	if (CurrentAction.Get() == &OwnedAction.Get())
	{
		Registry.Unregister(OwnedAction);
	}
}
