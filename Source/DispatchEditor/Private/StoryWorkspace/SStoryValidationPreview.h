#pragma once

#include "CoreMinimal.h"
#include "StoryWorkspace/StoryContentEditorTypes.h"
#include "StoryWorkspace/StoryUIPreviewCoordinator.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "Widgets/SCompoundWidget.h"

class UClueDefinition;
class UDayDefinition;
class UStoryCampaignDefinition;

template <typename OptionType>
class SComboBox;

template <typename ItemType>
class SListView;

class SStoryValidationPreview : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SStoryValidationPreview)
		: _Campaign(nullptr)
	{
	}
		SLATE_ARGUMENT(UStoryCampaignDefinition*, Campaign)
		SLATE_ARGUMENT(TSharedPtr<FStoryUIPreviewCoordinator>, PreviewCoordinator)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SStoryValidationPreview() override;

#if WITH_DEV_AUTOMATION_TESTS
	int32 GetValidationMessageCountForTesting() const { return ValidationMessages.Num(); }
	int32 GetDayChoiceCountForTesting() const { return DayChoices.Num(); }
	int32 GetClueChoiceCountForTesting() const { return ClueChoices.Num(); }
	int32 GetMatchedInferenceCountForTesting() const { return MatchedInferences.Num(); }
	FSoftObjectPath GetMatchedInferencePathForTesting(int32 Index) const;
	bool SelectDayForTesting(UDayDefinition* Day);
	bool SetClueCheckedForTesting(UClueDefinition* Clue, bool bChecked);
	bool IsClueCheckedForTesting(const UClueDefinition* Clue) const;
	bool CanStartPreviewForTesting() const { return CanStartPreview(); }
	FStoryCluePreviewRequest BuildRequestForTesting() const { return BuildRequest(); }
	FText GetPreviewButtonLabelForTesting() const { return GetPreviewButtonLabel(); }
	FText GetPreviewStatusTextForTesting() const { return GetPreviewStatusText(); }
	void HandlePreviewStateChangedForTesting(EStoryUIPreviewState NewState)
	{
		HandlePreviewStateChanged(NewState);
	}
	bool HasPreviewValidationErrorContainingForTesting(const FString& Needle) const;
	const void* GetPreviewCoordinatorIdentityForTesting() const;
#endif

private:
	using FPathItem = TSharedPtr<FSoftObjectPath>;
	using FTextItem = TSharedPtr<FText>;

	TSharedRef<ITableRow> GenerateValidationRow(
		TSharedPtr<FStoryContentValidationMessage> Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<ITableRow> GenerateClueRow(
		FPathItem Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<ITableRow> GenerateInferenceRow(
		FPathItem Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<ITableRow> GeneratePreviewErrorRow(
		FTextItem Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<SWidget> GenerateDayComboItem(FPathItem Item) const;

	void RefreshValidation();
	void RefreshPreviewData();
	void RefreshRequestValidation();
	void RebuildMatchedInferences();
	void RequestPreviewListRefreshes();
	void HandleObjectPropertyChanged(
		UObject* Object,
		FPropertyChangedEvent& PropertyChangedEvent);
	void HandlePreviewStateChanged(EStoryUIPreviewState NewState);

	bool SelectDayPath(const FSoftObjectPath& DayPath);
	bool SetClueCheckedPath(const FSoftObjectPath& CluePath, bool bChecked);
	bool IsClueCheckedPath(const FSoftObjectPath& CluePath) const;
	FStoryCluePreviewRequest BuildRequest() const;
	bool CanStartPreview() const;
	bool CanUsePreviewButton() const;
	FReply HandlePreviewButtonClicked();
	FText GetPreviewButtonLabel() const;
	FText GetPreviewStatusText() const;
	FText GetSelectedDayText() const;
	FText GetDefinitionLabel(const FSoftObjectPath& Path) const;

	TWeakObjectPtr<UStoryCampaignDefinition> Campaign;
	TWeakPtr<FStoryUIPreviewCoordinator> PreviewCoordinator;
	FDelegateHandle PropertyChangedHandle;
	FDelegateHandle PreviewStateChangedHandle;
	EStoryUIPreviewState PreviewState = EStoryUIPreviewState::Stopped;

	TArray<TSharedPtr<FStoryContentValidationMessage>> ValidationMessages;
	TArray<FPathItem> DayChoices;
	TArray<FPathItem> ClueChoices;
	TArray<FPathItem> InferenceChoices;
	TArray<FPathItem> MatchedInferences;
	TArray<FText> CatalogPreviewErrors;
	TArray<FTextItem> PreviewValidationErrors;
	bool bCurrentRequestValid = false;
	FSoftObjectPath SelectedDayPath;
	TSet<FSoftObjectPath> SelectedCluePaths;

	TSharedPtr<SListView<TSharedPtr<FStoryContentValidationMessage>>> ValidationListView;
	TSharedPtr<SComboBox<FPathItem>> DayComboBox;
	TSharedPtr<SListView<FPathItem>> ClueListView;
	TSharedPtr<SListView<FPathItem>> InferenceListView;
	TSharedPtr<SListView<FTextItem>> PreviewErrorListView;
};
