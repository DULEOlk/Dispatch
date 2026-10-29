#pragma once

#include "CoreMinimal.h"
#include "Quest/QuestTypes.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Component/NPCInfoComponent.h"
#include "StoryNotebookPreviewData.generated.h"

class AItem;
class UCommissionDefinition;
class UNPCDefinition;

/** Content references and UI-only states, never a gameplay start/save preset. */
USTRUCT()
struct DISPATCHEDITOR_API FStoryNotebookQuestPreviewEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, meta=(DisplayName="委托 DA"))
	TSoftObjectPtr<UCommissionDefinition> Commission;
	/** Authoring-only association for an already dispatched record, never a player choice. */
	UPROPERTY(EditAnywhere, meta=(DisplayName="已关联执行人（NPC DA）"))
	TSoftObjectPtr<UNPCDefinition> Executor;
	UPROPERTY(EditAnywhere, meta=(DisplayName="预览当前日（0为未记录）", ClampMin="0"))
	int32 CurrentDay = 0;
	UPROPERTY(EditAnywhere, meta=(DisplayName="已听取报告的结果ID（可留空）",EditCondition="Stage == EQuestNotebookStage::Completed",EditConditionHides))
	FName ReviewedOutcomeID = NAME_None;
	UPROPERTY(EditAnywhere, meta=(DisplayName="列表分类"))
	EQuestNotebookStage Stage = EQuestNotebookStage::Pending;
    UPROPERTY(EditAnywhere, meta=(DisplayName="待听报告",EditCondition="Stage == EQuestNotebookStage::Active",EditConditionHides))
    bool bAwaitingReport = false;
	UPROPERTY(EditAnywhere, meta=(DisplayName="派遣日（第几天，0为未记录）", ClampMin="0"))
	int32 DispatchDay = 0;
	UPROPERTY(EditAnywhere, meta=(DisplayName="完成日（第几天，0为未记录）", ClampMin="0"))
	int32 CompletedDay = 0;
	UPROPERTY(EditAnywhere, meta=(DisplayName="相关见闻"))
	TArray<FCommissionObservationPresentation> RelatedObservations;
    UPROPERTY(EditAnywhere, meta=(DisplayName="模拟携带物品（最多三格）"))
    TArray<FCommissionPreparationViewData> CarriedItems;
    UPROPERTY(EditAnywhere, meta=(DisplayName="模拟物品结果印章",EditCondition="Stage == EQuestNotebookStage::Completed",EditConditionHides))
    TArray<ECommissionCarriedItemResult> CarriedItemResults;
    UPROPERTY(EditAnywhere, meta=(DisplayName="模拟已听取报告",MultiLine=true,EditCondition="Stage == EQuestNotebookStage::Completed",EditConditionHides))
    FText PreviewReportText;
    UPROPERTY(EditAnywhere, meta=(DisplayName="模拟身体评估（不计算结果）"))
    bool bPreviewAssessmentEnabled = false;
    UPROPERTY(EditAnywhere, meta=(DisplayName="身体评估样例",EditCondition="bPreviewAssessmentEnabled",EditConditionHides))
    ENPCCommissionAssessment PreviewAssessment = ENPCCommissionAssessment::Capable;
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
