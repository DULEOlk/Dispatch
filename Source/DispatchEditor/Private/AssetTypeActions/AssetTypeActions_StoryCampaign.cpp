#include "AssetTypeActions/AssetTypeActions_StoryCampaign.h"

#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryWorkspaceEditor.h"

#define LOCTEXT_NAMESPACE "AssetTypeActions_StoryCampaign"

FText FAssetTypeActions_StoryCampaign::GetName() const
{
	return LOCTEXT("Name", "Story Campaign");
}

FColor FAssetTypeActions_StoryCampaign::GetTypeColor() const
{
	return FColor(104, 67, 160);
}

UClass* FAssetTypeActions_StoryCampaign::GetSupportedClass() const
{
	return UStoryCampaignDefinition::StaticClass();
}

uint32 FAssetTypeActions_StoryCampaign::GetCategories()
{
	return EAssetTypeCategories::Gameplay;
}

void FAssetTypeActions_StoryCampaign::OpenAssetEditor(
	const TArray<UObject*>& InObjects,
	TSharedPtr<IToolkitHost> EditWithinLevelEditor)
{
	for (UObject* Object : InObjects)
	{
		if (UStoryCampaignDefinition* Campaign = Cast<UStoryCampaignDefinition>(Object))
		{
			FStoryWorkspaceEditor::OpenEditor(Campaign, EditWithinLevelEditor);
		}
	}
}

#undef LOCTEXT_NAMESPACE
