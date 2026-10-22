#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "StoryWorkspace/StoryCommissionPreviewSession.h"
#include "StoryWorkspace/StoryNotebookPreviewData.h"
#include "StoryWorkspaceEditorSettings.generated.h"

class UPlayerNotebookWidget;
class UCommissionCardWidgetBase;
class UCommissionSelectionUIBase;
class UUserWidget;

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

	static FSoftObjectPath GetDefaultCommissionSelectionWidgetClassPath()
	{
		return FSoftObjectPath(TEXT(
			"/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
	}

	static FSoftObjectPath GetDefaultCommissionCardWidgetClassPath()
	{
		return FSoftObjectPath(TEXT(
			"/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
	}

	static FSoftObjectPath GetDefaultCommissionDispatchWidgetClassPath()
	{
		return FSoftObjectPath(TEXT(
			"/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
	}

	UStoryWorkspaceEditorSettings()
	{
		ContentScanRoot.Path = TEXT("/Game");
		PreviewMap = GetDefaultPreviewMapPath();
		NotebookWidgetClass = TSoftClassPtr<UPlayerNotebookWidget>(
			GetDefaultNotebookWidgetClassPath());
		CommissionSelectionWidgetClass = TSoftClassPtr<UCommissionSelectionUIBase>(
			GetDefaultCommissionSelectionWidgetClassPath());
		CommissionCardWidgetClass = TSoftClassPtr<UCommissionCardWidgetBase>(
			GetDefaultCommissionCardWidgetClassPath());
		CommissionDispatchWidgetClass = TSoftClassPtr<UUserWidget>(
			GetDefaultCommissionDispatchWidgetClassPath());
	}

	UPROPERTY(Config, EditAnywhere, Category = "Content Library")
	FDirectoryPath ContentScanRoot;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview")
	FSoftObjectPath PreviewMap;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview")
	TSoftClassPtr<UPlayerNotebookWidget> NotebookWidgetClass;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview|Commission")
	TSoftClassPtr<UCommissionSelectionUIBase> CommissionSelectionWidgetClass;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview|Commission")
	TSoftClassPtr<UCommissionCardWidgetBase> CommissionCardWidgetClass;

	UPROPERTY(Config, EditAnywhere, Category = "UI Preview|Commission")
	TSoftClassPtr<UUserWidget> CommissionDispatchWidgetClass;

	UPROPERTY(Config, meta=(DeprecatedProperty, DeprecationMessage="Commission preview is formal-DA-only. This serialized editor setting is ignored."))
	bool bUseCommissionPreviewAssets = true;

	UPROPERTY(Config, EditAnywhere, Category="Commission Preview Data", meta=(DisplayName="正式委托与执行人（至少一组）", TitleProperty="Commission"))
	TArray<FStoryCommissionPreviewAssetEntry> CommissionPreviewAssets;

	UPROPERTY(Config, EditAnywhere, Category="Notebook Preview Data", meta=(DisplayName="记录本委托（可留空）", TitleProperty="Commission"))
	TArray<FStoryNotebookQuestPreviewEntry> NotebookPreviewQuests;
	UPROPERTY(Config, EditAnywhere, Category="Notebook Preview Data", meta=(DisplayName="记录本物品（最多16项，可留空）", TitleProperty="ItemClass"))
	TArray<FStoryNotebookItemPreviewEntry> NotebookPreviewItems;
};
