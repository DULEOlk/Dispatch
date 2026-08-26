#pragma once

#include "CoreMinimal.h"
#include "StoryWorkspace/StoryContentEditorTypes.h"
#include "Widgets/SCompoundWidget.h"

class UStoryCampaignDefinition;
class SBorder;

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
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SStoryValidationPreview() override;

#if WITH_DEV_AUTOMATION_TESTS
	int32 GetValidationMessageCountForTesting() const { return ValidationMessages.Num(); }
	FText GetPreviewPromptForTesting() const;
	bool IsPreviewEnabledForTesting() const;
	void SetPreviewEnabledForTesting(bool bEnabled);
#endif

private:
	TSharedRef<ITableRow> GenerateValidationRow(
		TSharedPtr<FStoryContentValidationMessage> Item,
		const TSharedRef<STableViewBase>& OwnerTable);
	void RefreshValidation();
	void HandleObjectPropertyChanged(
		UObject* Object,
		FPropertyChangedEvent& PropertyChangedEvent);

	TWeakObjectPtr<UStoryCampaignDefinition> Campaign;
	FDelegateHandle PropertyChangedHandle;
	TArray<TSharedPtr<FStoryContentValidationMessage>> ValidationMessages;
	TSharedPtr<SListView<TSharedPtr<FStoryContentValidationMessage>>> ValidationListView;
	TSharedPtr<SBorder> PreviewArea;
};
