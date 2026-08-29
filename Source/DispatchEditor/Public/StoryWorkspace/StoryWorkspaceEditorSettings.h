#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "StoryWorkspaceEditorSettings.generated.h"

class UPlayerNotebookWidget;

UCLASS(Config = EditorPerProjectUserSettings, DefaultConfig, meta = (DisplayName = "Story Workspace"))
class DISPATCHEDITOR_API UStoryWorkspaceEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static FSoftObjectPath GetDefaultPreviewMapPath()
	{
		return FSoftObjectPath(TEXT(
			"/Game/Developers/StoryPreview/L_StoryUIPreview.L_StoryUIPreview"));
	}

	static FSoftObjectPath GetDefaultNotebookWidgetClassPath()
	{
		return FSoftObjectPath(TEXT(
			"/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook_C"));
	}

	UStoryWorkspaceEditorSettings()
	{
		ContentScanRoot.Path = TEXT("/Game");
		PreviewMap = GetDefaultPreviewMapPath();
		NotebookWidgetClass = TSoftClassPtr<UPlayerNotebookWidget>(
			GetDefaultNotebookWidgetClassPath());
	}

	UPROPERTY(Config, EditAnywhere, Category = "Content Library")
	FDirectoryPath ContentScanRoot;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview")
	FSoftObjectPath PreviewMap;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview")
	TSoftClassPtr<UPlayerNotebookWidget> NotebookWidgetClass;
};
