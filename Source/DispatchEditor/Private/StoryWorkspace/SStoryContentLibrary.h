#pragma once

#include "CoreMinimal.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "Widgets/SCompoundWidget.h"

class IDetailsView;
class SSearchBox;
class SWindow;
class UStoryCampaignDefinition;

template <typename ItemType>
class SListView;

DECLARE_DELEGATE_OneParam(FOnStoryContentSelectionChanged, UObject*);

class FStoryContentLibraryCommandTransaction
{
public:
	static bool Execute(UObject* PrimaryObject, const FText& TransactionText, TFunctionRef<bool()> Mutation);
};

struct FStoryContentCategoryListEntry;
struct FStoryContentValidationListEntry;

class SStoryContentLibrary : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SStoryContentLibrary)
		: _Campaign(nullptr)
	{
	}
		SLATE_ARGUMENT(UStoryCampaignDefinition*, Campaign)
		SLATE_EVENT(FOnStoryContentSelectionChanged, OnSelectionChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SStoryContentLibrary() override;

	UObject* GetSelectedAsset() const;
	const FSoftObjectPath& GetSelectedAssetPath() const { return SelectedAssetPath; }

	EStoryContentCategory GetSelectedCategory() const { return SelectedCategory; }
	int32 GetDisplayedItemCount() const { return DisplayedItems.Num(); }
	bool AreContentActionsEnabled() const;
	bool IsItemUnavailable() const { return SelectedCategory == EStoryContentCategory::Item; }

#if WITH_DEV_AUTOMATION_TESTS
	void SetSelectedCategoryForTesting(EStoryContentCategory Category);
	void RefreshForTesting();
	bool SelectAssetForTesting(const FSoftObjectPath& AssetPath);
	void SetSearchTextForTesting(const FString& InSearchText);
	bool IsRemoveEnabledForTesting() const { return HasSelectedPath(); }
	bool IsLocateEnabledForTesting() const { return HasLoadedSelection(); }
	bool RemoveSelectedReferenceForTesting();
	bool CreateNewAtPathForTesting(
		const FString& PackagePath,
		const FString& AssetName,
		UObject*& OutAsset,
		FText& OutError);
	UObject* GetDetailsObjectForTesting() const;
	TSharedPtr<SWindow> GetDialogParentWindowForTesting() const;
#endif

private:
	TSharedRef<ITableRow> GenerateCategoryRow(
		TSharedPtr<FStoryContentCategoryListEntry> Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<ITableRow> GenerateContentRow(
		TSharedPtr<FStoryContentListItem> Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<ITableRow> GenerateValidationRow(
		TSharedPtr<FStoryContentValidationListEntry> Item,
		const TSharedRef<STableViewBase>& OwnerTable);

	void HandleCategorySelectionChanged(
		TSharedPtr<FStoryContentCategoryListEntry> Item,
		ESelectInfo::Type SelectInfo);
	void HandleContentSelectionChanged(
		TSharedPtr<FStoryContentListItem> Item,
		ESelectInfo::Type SelectInfo);
	void HandleSearchChanged(const FText& SearchText);
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent);

	void RefreshContent(const FSoftObjectPath& PreferredSelection = FSoftObjectPath());
	void RefreshValidation();
	void SetSelectedContent(TSharedPtr<FStoryContentListItem> Item, bool bNotify);
	bool CreateNewAtPath(
		const FString& PackagePath,
		const FString& AssetName,
		UObject*& OutAsset,
		FText& OutError);
	void ShowError(const FText& Error) const;
	TSharedPtr<SWindow> ResolveDialogParentWindow() const;
	bool RemoveSelectedReference(FText& OutError);

	FReply HandleNew();
	FReply HandleAddExisting();
	FReply HandleScan();
	FReply HandleRemove();
	FReply HandleLocate();
	bool HasSelectedPath() const;
	bool HasLoadedSelection() const;

	TWeakObjectPtr<UStoryCampaignDefinition> Campaign;
	TWeakObjectPtr<UObject> SelectedAsset;
	FSoftObjectPath SelectedAssetPath;
	FStoryContentCatalogEditorService Service;
	FOnStoryContentSelectionChanged OnSelectionChanged;
	EStoryContentCategory SelectedCategory = EStoryContentCategory::Letter;
	FString SearchText;
	FDelegateHandle PropertyChangedHandle;

	TArray<TSharedPtr<FStoryContentCategoryListEntry>> Categories;
	TArray<TSharedPtr<FStoryContentListItem>> DisplayedItems;
	TArray<TSharedPtr<FStoryContentValidationListEntry>> ValidationMessages;
	TSharedPtr<SListView<TSharedPtr<FStoryContentCategoryListEntry>>> CategoryListView;
	TSharedPtr<SListView<TSharedPtr<FStoryContentListItem>>> ContentListView;
	TSharedPtr<SListView<TSharedPtr<FStoryContentValidationListEntry>>> ValidationListView;
	TSharedPtr<IDetailsView> DetailsView;
};
