#pragma once

#include "CoreMinimal.h"
#include "Quest/QuestTypes.h"
#include "StoryNotebookPreviewData.generated.h"

class AItem;
class UCommissionDefinition;

/** Content references and UI-only states, never a gameplay start/save preset. */
USTRUCT()
struct DISPATCHEDITOR_API FStoryNotebookQuestPreviewEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, meta=(DisplayName="委托 DA"))
	TSoftObjectPtr<UCommissionDefinition> Commission;
	UPROPERTY(EditAnywhere, meta=(DisplayName="列表分类"))
	EQuestNotebookStage Stage = EQuestNotebookStage::Pending;
	UPROPERTY(EditAnywhere, meta=(DisplayName="派遣日（第几天，0为未记录）", ClampMin="0"))
	int32 DispatchDay = 0;
	UPROPERTY(EditAnywhere, meta=(DisplayName="完成日（第几天，0为未记录）", ClampMin="0"))
	int32 CompletedDay = 0;
};

USTRUCT()
struct DISPATCHEDITOR_API FStoryNotebookItemPreviewEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, meta=(DisplayName="物品蓝图类", AllowAbstract="false"))
	TSoftClassPtr<AItem> ItemClass;
	UPROPERTY(EditAnywhere, meta=(DisplayName="显示数量", ClampMin="1"))
	int32 Count = 1;
};
