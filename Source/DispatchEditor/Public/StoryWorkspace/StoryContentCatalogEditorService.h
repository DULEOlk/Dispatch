#pragma once

#include "CoreMinimal.h"
#include "StoryWorkspace/StoryContentEditorTypes.h"

class UStoryCampaignDefinition;
class UStoryContentCatalog;

class DISPATCHEDITOR_API FStoryContentCatalogEditorService
{
public:
	TArray<FStoryContentListItem> GetItems(
		const UStoryContentCatalog* Catalog,
		EStoryContentCategory Category,
		const FString& SearchText = FString(),
		FText* OutError = nullptr) const;

	bool AddExisting(
		UStoryContentCatalog* Catalog,
		EStoryContentCategory Category,
		UObject* Asset,
		FText& OutError) const;

	bool RemoveReference(
		UStoryContentCatalog* Catalog,
		const UObject* Asset,
		FText& OutError) const;

	bool RemoveReference(
		UStoryContentCatalog* Catalog,
		const FSoftObjectPath& AssetPath,
		FText& OutError) const;

	TArray<FStoryContentListItem> ScanUnregistered(
		const UStoryContentCatalog* Catalog,
		EStoryContentCategory Category,
		FText& OutError) const;

	bool CreateUnregisteredAsset(
		EStoryContentCategory Category,
		const FString& PackagePath,
		const FString& AssetName,
		UObject*& OutAsset,
		FText& OutError) const;

	/** Discards only the exact unsaved asset returned by CreateUnregisteredAsset. */
	void RollBackCreatedUnregisteredAsset(UObject*& InOutAsset) const;

	bool CreateAndRegister(
		UStoryContentCatalog* Catalog,
		EStoryContentCategory Category,
		const FString& PackagePath,
		const FString& AssetName,
		UObject*& OutAsset,
		FText& OutError) const;

	TArray<FStoryContentValidationMessage> ValidateWorkspace(
		const UStoryCampaignDefinition* Campaign,
		TOptional<EStoryContentCategory> SelectedCategory = TOptional<EStoryContentCategory>()) const;
};
