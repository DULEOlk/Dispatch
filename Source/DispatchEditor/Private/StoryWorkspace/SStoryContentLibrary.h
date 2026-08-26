#pragma once

#include "CoreMinimal.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "Widgets/SCompoundWidget.h"

class IDetailsView;
class SSearchBox;
class UStoryCampaignDefinition;

template <typename ItemType>
class SListView;

DECLARE_DELEGATE_OneParam(FOnStoryContentSelectionChanged, UObject*);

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

	EStoryContentCategory GetSelectedCategory() const { return SelectedCategory; }
	int32 GetDisplayedItemCount() const { return DisplayedItems.Num(); }
	bool AreContentActionsEnabled() const;
	bool IsItemUnavailable() const { return SelectedCategory == EStoryContentCategory::Item; }

#if WITH_DEV_AUTOMATION_TESTS
	void SetSelectedCategoryForTesting(EStoryContentCategory Category);
	void RefreshForTesting();
	bool SelectAssetForTesting(const FSoftObjectPath& AssetPath);
	UObject* GetDetailsObjectForTesting() const { return DetailsObject.Get(); }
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
	void ShowError(const FText& Error) const;

	FReply HandleNew();
	FReply HandleAddExisting();
	FReply HandleScan();
	FReply HandleRemove();
	FReply HandleLocate();
	bool HasSelection() const;

	TWeakObjectPtr<UStoryCampaignDefinition> Campaign;
	TWeakObjectPtr<UObject> SelectedAsset;
	TWeakObjectPtr<UObject> DetailsObject;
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
