#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "StoryWorkspace/StoryCommissionPreviewSession.h"
#include "StoryWorkspace/StoryNotebookPreviewData.h"
#include "Items/Item.h"
#include "Widget/NotebookCommissionData.h"

class UClueDefinition;
class UCommissionCardWidgetBase;
class UCommissionSelectionUIBase;
class UDayDefinition;
class UPlayerNotebookWidget;
class UStoryCampaignDefinition;
class UUserWidget;

/**
 * An editor-memory value describing the formal content to seed into a Story UI preview.
 * Validation only loads and inspects the referenced assets; it never writes them or this request.
 */
struct DISPATCHEDITOR_API FStoryCluePreviewRequest
{
	TSoftObjectPtr<UStoryCampaignDefinition> Campaign;
	TSoftObjectPtr<UDayDefinition> Day;
	TArray<TSoftObjectPtr<UClueDefinition>> CollectedClues;
	TSoftClassPtr<UPlayerNotebookWidget> NotebookWidgetClass;
	FSoftObjectPath PreviewMap;

	bool Validate(TArray<FText>& OutErrors, int32 MinimumClues = 2) const;
};

/** Whole-notebook quick preview; all three pages share one isolated UI session. */
struct DISPATCHEDITOR_API FStoryNotebookPreviewRequest : FStoryCluePreviewRequest
{
	TArray<FStoryNotebookQuestPreviewEntry> Quests;
	TArray<FStoryNotebookItemPreviewEntry> Items;
	bool BuildAssociatedRecords(TArray<FNotebookCommissionRecord>& OutRecords, TArray<FText>& OutErrors) const;
	bool Validate(TArray<FText>& OutErrors) const;
	bool BuildContents(TArray<FQuestInfo>& OutQuests, TArray<FDispatchItemInfo>& OutItems, TArray<FText>& OutErrors) const;
};

/**
 * A self-contained commission UI preview request. It deliberately references no
 * Campaign, Day, inventory, save, or runtime commission state.
 */
struct DISPATCHEDITOR_API FStoryCommissionPreviewRequest
{
	bool bUseAssets = false;
	TArray<FStoryCommissionPreviewAssetEntry> Assets;
	TSoftClassPtr<UCommissionSelectionUIBase> SelectionWidgetClass;
	TSoftClassPtr<UCommissionCardWidgetBase> CardWidgetClass;
	TSoftClassPtr<UUserWidget> DispatchWidgetClass;
	FSoftObjectPath PreviewMap;

	bool Validate(TArray<FText>& OutErrors) const;
};
