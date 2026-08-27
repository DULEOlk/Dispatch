#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class UClueDefinition;
class UDayDefinition;
class UPlayerNotebookWidget;
class UStoryCampaignDefinition;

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

	bool Validate(TArray<FText>& OutErrors) const;
};
