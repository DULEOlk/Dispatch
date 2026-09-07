#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "StoryWorkspace/StoryCommissionPreviewSession.h"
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

	UPROPERTY(Config, EditAnywhere, Category="Commission Preview Data", meta=(DisplayName="读取指定 DA", ToolTip="勾选后只使用下方 DA；未勾选时使用自动临时示例。两种模式都不接任务、不写存档。"))
	bool bUseCommissionPreviewAssets = false;

	UPROPERTY(Config, EditAnywhere, Category="Commission Preview Data", meta=(DisplayName="委托与执行人", EditCondition="bUseCommissionPreviewAssets", TitleProperty="Commission"))
	TArray<FStoryCommissionPreviewAssetEntry> CommissionPreviewAssets;
};
