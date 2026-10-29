#include "Widget/NotebookCommissionData.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"

namespace
{
void ReadContent(const UCommissionDefinition& Commission,const UNPCDefinition* NPC,const FNPCInfo* Runtime,
    FQuestInfo& Quest,FCommissionDispatchPresentation& Page)
{
    const auto P=Commission.GetResolvedPresentation();
    Quest.QuestID=Commission.CommissionID;Quest.QuestTitle=P.Title;Quest.QuestSummary=P.Summary;
    Quest.QuestDescription=P.Description;Quest.QuestMeta=P.Meta;Quest.QuestLocation=P.Location;
    Quest.QuestRequester=P.Requester;Quest.QuestReward=P.Reward;
    Quest.QuestSpecialRequirements=Commission.SpecialRequirements;
    Quest.QuestListIcon=P.ListIcon;Quest.QuestDetailImage=P.DetailImage;Quest.QuestMapImage=P.MapImage;
    Page.CommissionTitle=P.Title;Page.CommissionDescription=P.Description.IsEmpty()?P.Summary:P.Description;
    Page.CommissionImage=P.DetailImage.LoadSynchronous();Page.SpecialRequirements=Commission.SpecialRequirements;
    Page.ExpectedDurationDays=Commission.ExecutionDays;Page.NPCReaction=Commission.DefaultPreviewReactionText;
    if(NPC || Runtime)
    {
        const FNPCInfo Info=Runtime?*Runtime:NPC->MakeInitialInfo();
        Page.NPCName=Info.DisplayName;
        Page.NPCDescription=Info.Description;
        if(NPC)
        {
            Page.NPCPortrait=NPC->Portrait.LoadSynchronous();
        }
        Page.NPCHealth=StaticEnum<ENPCBodyState>()->GetDisplayNameTextByValue(static_cast<int64>(Info.BodyState));
        // Suitability rules are not designed yet. Health cannot stand in for them.
        Page.NPCState=StaticEnum<ENPCMoodState>()->GetDisplayNameTextByValue(static_cast<int64>(Info.MoodState));
        Page.NPCTrust=StaticEnum<ENPCTrustLevel>()->GetDisplayNameTextByValue(static_cast<int64>(Info.TrustLevel));
        Page.NPCStatus=FText::Format(NSLOCTEXT("Commission","NotebookStructuredStatus","健康：{0}\n身体：{1}\n状态：{2}\n信任：{3}"),Page.NPCHealth,Page.NPCBody,Page.NPCState,Page.NPCTrust);
    }
}
bool Fail(FQuestInfo& Quest,FCommissionDispatchPresentation& Page)
{Quest=FQuestInfo();Page=FCommissionDispatchPresentation();return false;}
}

bool UNotebookCommissionData::ReadRecord(const FNotebookCommissionRecord& Record,FQuestInfo& OutQuest,FCommissionDispatchPresentation& OutPage)
{
    Fail(OutQuest,OutPage);
    const auto* Commission=Record.Commission.LoadSynchronous();
    const auto* NPC=Record.Executor.LoadSynchronous();
    if(!Commission || Commission->CommissionID.IsNone() || (!Record.Executor.IsNull() && (!NPC || NPC->NPCID.IsNone()))
        || Record.InstanceID.IsValid() || Record.DispatchDay<0 || Record.CompletedDay<0 || Record.CurrentDay<0
        || (Record.CompletedDay>0 && Record.DispatchDay>Record.CompletedDay)
        || (Record.Stage!=EQuestNotebookStage::Pending && Record.Stage!=EQuestNotebookStage::Active && Record.Stage!=EQuestNotebookStage::Completed))return false;
    ReadContent(*Commission,NPC,nullptr,OutQuest,OutPage);
    if(Record.bPreviewAssessmentEnabled)
    {
        if(!NPC || !StaticEnum<ENPCCommissionAssessment>()->IsValidEnumValue(static_cast<int64>(Record.PreviewAssessment)))return Fail(OutQuest,OutPage);
        OutPage.NPCBody=StaticEnum<ENPCCommissionAssessment>()->GetDisplayNameTextByValue(static_cast<int64>(Record.PreviewAssessment));
        OutPage.NPCStatus=FText::Format(NSLOCTEXT("Commission","NotebookStructuredStatus","健康：{0}\n身体：{1}\n状态：{2}\n信任：{3}"),OutPage.NPCHealth,OutPage.NPCBody,OutPage.NPCState,OutPage.NPCTrust);
    }
    OutPage.RelatedObservations=Record.RelatedObservations;
    OutPage.CarriedItems=Record.CarriedItems;
    if(Record.Stage==EQuestNotebookStage::Completed)OutPage.CarriedItemResults=Record.CarriedItemResults;
    OutQuest.NotebookStage=Record.Stage;OutQuest.bAwaitingReport=Record.Stage==EQuestNotebookStage::Active && Record.bAwaitingReport;
    OutQuest.QuestState=Record.Stage==EQuestNotebookStage::Completed?EQuestRuntimeState::Sealed:EQuestRuntimeState::Accepted;
    OutQuest.DispatchDay=Record.DispatchDay;OutQuest.CompletedDay=Record.CompletedDay;
    OutPage.CurrentDay=Record.CurrentDay;OutPage.ReturnedDay=Record.CompletedDay;
    if(Record.Stage==EQuestNotebookStage::Completed && !Record.ReviewedOutcomeID.IsNone())
    {
        const auto* Branch=Commission->Branches.FindByPredicate([&](const FCommissionBranchRule& B){return B.OutcomeID==Record.ReviewedOutcomeID;});
        if(!Branch)return Fail(OutQuest,OutPage);
        OutPage.ReportText=Branch->Outcome.ResultSummary;
    }
    if(Record.Stage==EQuestNotebookStage::Completed && !Record.PreviewReportText.IsEmpty())
        OutPage.ReportText=Record.PreviewReportText;
    return true;
}

bool UNotebookCommissionData::ReadInstance(const FCommissionInstance& Instance,const UNPCDefinition* Executor,
    const FNPCInfo* RuntimeInfo,int32 CurrentDay,FQuestInfo& OutQuest,FCommissionDispatchPresentation& OutPage)
{
    Fail(OutQuest,OutPage);
    if(!Instance.InstanceID.IsValid() || !Instance.Definition || Instance.CommissionID!=Instance.Definition->CommissionID
        || Instance.NPCID.IsNone() || (Executor && Executor->NPCID!=Instance.NPCID)
        || (RuntimeInfo && RuntimeInfo->NPCID!=Instance.NPCID)
        || Instance.State==ECommissionInstanceState::Draft || Instance.State==ECommissionInstanceState::Cancelled)return false;
    ReadContent(*Instance.Definition,Executor,RuntimeInfo,OutQuest,OutPage);
    const bool Resolved=Instance.State==ECommissionInstanceState::Resolved && Instance.bOutcomeEffectsApplied;
    OutQuest.NotebookStage=Resolved?EQuestNotebookStage::Completed:EQuestNotebookStage::Active;
    OutQuest.QuestState=Resolved?EQuestRuntimeState::Sealed:EQuestRuntimeState::Accepted;
    OutQuest.bAwaitingReport=Instance.State==ECommissionInstanceState::ReadyToResolve || Instance.State==ECommissionInstanceState::Reporting;
    OutQuest.DispatchDay=Instance.DispatchDay;
    // The runtime stores a due day, not an actual historical return day. Do not manufacture one.
    OutPage.CurrentDay=FMath::Max(0,CurrentDay);OutPage.ExpectedDurationDays=Instance.ExecutionDays;
    if(Resolved)OutPage.ReportText=Instance.LockedOutcome.ResultSummary;
    return true;
}
