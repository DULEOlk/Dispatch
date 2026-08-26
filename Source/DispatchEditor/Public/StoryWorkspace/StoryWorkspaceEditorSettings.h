#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "StoryWorkspaceEditorSettings.generated.h"

UCLASS(Config = EditorPerProjectUserSettings, DefaultConfig, meta = (DisplayName = "Story Workspace"))
class DISPATCHEDITOR_API UStoryWorkspaceEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UStoryWorkspaceEditorSettings()
	{
		ContentScanRoot.Path = TEXT("/Game");
	}

	UPROPERTY(Config, EditAnywhere, Category = "Content Library")
	FDirectoryPath ContentScanRoot;
};
