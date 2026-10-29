#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Quest/QuestTypes.h"
#include "Component/NPCInfoComponent.h"
#include "NotebookCommissionData.generated.h"

class UCommissionDefinition;
class UNPCDefinition;

/** Read-only association, never a second gameplay instance or a content copy. */
USTRUCT(BlueprintType)
struct DISPATCH_API FNotebookCommissionRecord
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UCommissionDefinition> Commission;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(DisplayName="已关联执行人")) TSoftObjectPtr<UNPCDefinition> Executor;
    /** When present, the live instance is authoritative. Other state fields serve isolated previews only. */
    UPROPERTY(BlueprintReadWrite) FGuid InstanceID;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EQuestNotebookStage Stage = EQuestNotebookStage::Pending;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bAwaitingReport = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 DispatchDay = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 CompletedDay = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 CurrentDay = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FCommissionObservationPresentation> RelatedObservations;
    /** UI-only names/icons, not inventory or preparation transactions. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FCommissionPreparationViewData> CarriedItems;
    /** Result stamps for completed isolated previews only; never inventory transactions. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<ECommissionCarriedItemResult> CarriedItemResults;
    /** Visible only for a completed isolated record; never read by ReadInstance. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText PreviewReportText;
    /** Isolated UI sample only; never read by ReadInstance or used to calculate outcomes. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPreviewAssessmentEnabled = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(EditCondition="bPreviewAssessmentEnabled"))
    ENPCCommissionAssessment PreviewAssessment = ENPCCommissionAssessment::Capable;
    /** Explicit known result for a completed isolated preview; never consulted for Active records. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName ReviewedOutcomeID = NAME_None;
};

UCLASS()
class DISPATCH_API UNotebookCommissionData : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Always rereads referenced content. Returns false and clears outputs on invalid references. */
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    static bool ReadRecord(const FNotebookCommissionRecord& Record, FQuestInfo& OutQuest, FCommissionDispatchPresentation& OutPage);
    /** Only a committed resolved result may supply report text. NPC identity must match the instance. */
    static bool ReadInstance(const FCommissionInstance& Instance, const UNPCDefinition* Executor,
        const FNPCInfo* RuntimeInfo, int32 CurrentDay, FQuestInfo& OutQuest, FCommissionDispatchPresentation& OutPage);
};
