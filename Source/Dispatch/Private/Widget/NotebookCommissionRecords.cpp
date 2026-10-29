#include "Widget/PlayerNotebookWidget.h"
#include "Widget/QuestListItemWidget.h"
#include "Commission/CommissionSubsystem.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Characters/NPCCharacter.h"
#include "Component/NPCInfoComponent.h"
#include "Quest/ClueSubsystem.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Writing/DailyWritingSubsystem.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Components/ScrollBox.h"

bool UPlayerNotebookWidget::ReadAssociatedRecord(const FNotebookCommissionRecord& Record,FQuestInfo& Quest,FCommissionDispatchPresentation& Data) const
{
    if(!Record.InstanceID.IsValid())return UNotebookCommissionData::ReadRecord(Record,Quest,Data);
    auto* GI=GetGameInstance();auto* Source=GI?GI->GetSubsystem<UCommissionSubsystem>():nullptr;
    FCommissionInstance Instance;
    if(!bUseRuntimeCommissionRecords || !Source || !Source->FindCommissionInstance(Record.InstanceID,Instance))return false;
    if(!Record.Commission.IsNull() && Record.Commission.Get()!=Instance.Definition)return false;
    const UNPCDefinition* Profile=Record.Executor.LoadSynchronous();const FNPCInfo* Runtime=nullptr;
    if(!Record.Executor.IsNull() && !Profile)return false;
    if(auto* World=GetWorld())for(TActorIterator<ANPCCharacter> It(World);It;++It)
    {
        const auto* Info=It->NPCInfoComponent;
        if(Info && Info->NPCInfo.NPCID==Instance.NPCID)
        {
            Runtime=&Info->NPCInfo;
            if(!Profile)Profile=Info->GetNPCDefinition();
            break;
        }
    }
    if(!Profile)
    {
        auto* Clues=GI->GetSubsystem<UClueSubsystem>();auto* Catalog=Clues?Clues->GetContentCatalog():nullptr;
        if(Catalog)Profile=Cast<UNPCDefinition>(Catalog->FindContentByID(Instance.NPCID));
    }
    const auto* Calendar=GI->GetSubsystem<UDailyWritingSubsystem>();
    return UNotebookCommissionData::ReadInstance(Instance,Profile,Runtime,Calendar?Calendar->GetCurrentDay():0,Quest,Data);
}

bool UPlayerNotebookWidget::BuildAssociatedQuestRecords(const TArray<FNotebookCommissionRecord>& Records)
{
    TSet<FName> IDs;
    for(const auto& Record:Records)
    {
        FQuestInfo Quest;FCommissionDispatchPresentation Data;
        if(!ReadAssociatedRecord(Record,Quest,Data) || IDs.Contains(Quest.QuestID))return false;
        IDs.Add(Quest.QuestID);
    }
    CloseQuestDispatchPage();BaseQuestRecords.Reset();QuestDispatchPresentations.Reset();
    AssociatedCommissionRecords=Records;
    RefreshCommissionRecords();return true;
}

bool UPlayerNotebookWidget::ReadQuestDispatchPresentation(FName ID,FCommissionDispatchPresentation& OutData) const
{
    OutData=FCommissionDispatchPresentation();FQuestInfo Quest;
    if(const auto* Record=RuntimeCommissionRecords.Find(ID))return ReadAssociatedRecord(*Record,Quest,OutData);
    for(const auto& Record:AssociatedCommissionRecords)
    {
        const auto* Definition=Record.Commission.LoadSynchronous();
        if(Definition && Definition->CommissionID==ID)return ReadAssociatedRecord(Record,Quest,OutData);
    }
    if(const auto* Known=QuestDispatchPresentations.Find(ID)){OutData=*Known;return true;}
    return false;
}

void UPlayerNotebookWidget::PinOpenDispatchSource(FName ID)
{
    bHasOpenDispatchSource=false;
    if(const auto* Record=RuntimeCommissionRecords.Find(ID))
    {OpenDispatchSourceRecord=*Record;bHasOpenDispatchSource=true;return;}
    for(const auto& Record:AssociatedCommissionRecords)
        if(const auto* DA=Record.Commission.LoadSynchronous();DA && DA->CommissionID==ID)
        {OpenDispatchSourceRecord=Record;bHasOpenDispatchSource=true;return;}
}

void UPlayerNotebookWidget::RefreshCommissionRecords()
{
    if(bRefreshingCommissionRecords)return;
    TGuardValue<bool> Guard(bRefreshingCommissionRecords,true);
    const FName Selected=SelectedQuestItem?SelectedQuestItem->GetQuestData().QuestID:NAME_None;
    const float Scroll=ScrollBox_QuestList?ScrollBox_QuestList->GetScrollOffset():0;
    const FName OpenID=OpenDispatchQuestID;
    QuestRecords=BaseQuestRecords;
    auto Add=[&](const FQuestInfo& Quest)
    {
        if(auto* Existing=QuestRecords.FindByPredicate([&](const FQuestInfo& Q){return Q.QuestID==Quest.QuestID;}))*Existing=Quest;
        else QuestRecords.Add(Quest);
    };
    for(const auto& Record:AssociatedCommissionRecords)
    {FQuestInfo Quest;FCommissionDispatchPresentation Data;if(ReadAssociatedRecord(Record,Quest,Data))Add(Quest);}
    RuntimeCommissionRecords.Reset();
    if(bUseRuntimeCommissionRecords)
    {
        BindCommissionRecordSources();
        if(auto* Source=BoundCommissionSource.Get())
        {
            auto Instances=Source->GetCommissionInstances();
            Instances.Sort([](const FCommissionInstance& A,const FCommissionInstance& B)
            {return A.StateChangeSerial==B.StateChangeSerial?A.InstanceID.ToString()<B.InstanceID.ToString():A.StateChangeSerial<B.StateChangeSerial;});
            TSet<FName> Seen;
            for(int32 Index=Instances.Num()-1;Index>=0;--Index)
            {
                const auto& Instance=Instances[Index];
                // An explicit instance association is authoritative, even if another dispatch changed later.
                const auto* Explicit=AssociatedCommissionRecords.FindByPredicate([&](const FNotebookCommissionRecord& R)
                {const auto* DA=R.Commission.Get();return DA && DA->CommissionID==Instance.CommissionID && R.InstanceID.IsValid();});
                if(Explicit && Explicit->InstanceID!=Instance.InstanceID)continue;
                if(Seen.Contains(Instance.CommissionID))continue;
                Seen.Add(Instance.CommissionID);
                FNotebookCommissionRecord Record;
                if(Explicit)Record=*Explicit;
                else if(const auto* Associated=AssociatedCommissionRecords.FindByPredicate([&](const FNotebookCommissionRecord& R)
                {const auto* DA=R.Commission.Get();const auto* NPC=R.Executor.Get();return DA && DA->CommissionID==Instance.CommissionID && NPC && NPC->NPCID==Instance.NPCID;}))Record.Executor=Associated->Executor;
                Record.InstanceID=Instance.InstanceID;Record.Commission=Instance.Definition;
                FQuestInfo Quest;FCommissionDispatchPresentation Data;
                if(ReadAssociatedRecord(Record,Quest,Data)){Add(Quest);RuntimeCommissionRecords.Add(Quest.QuestID,Record);}
            }
        }
    }
    else UnbindCommissionRecordSources();
    RebuildFilteredQuestList();
    if(ScrollBox_QuestList)ScrollBox_QuestList->SetScrollOffset(Scroll);
    for(UQuestListItemWidget* Row:RegisteredQuestItems)if(Row && Row->GetQuestData().QuestID==Selected){SelectQuestItem(Row);break;}
    if(OpenDispatchPage && !OpenID.IsNone())
    {
        FCommissionDispatchPresentation Data;
        const auto* Quest=QuestRecords.FindByPredicate([&](const FQuestInfo& Q){return Q.QuestID==OpenID;});
        FQuestInfo OpenQuest;
        const bool bRead=bHasOpenDispatchSource?ReadAssociatedRecord(OpenDispatchSourceRecord,OpenQuest,Data):ReadQuestDispatchPresentation(OpenID,Data);
        if(Quest && bRead)
        {OpenDispatchPage->ApplyPresentation(Data);OpenDispatchPage->SetPageMode((bHasOpenDispatchSource?OpenQuest.NotebookStage:Quest->NotebookStage)==EQuestNotebookStage::Completed?ECommissionDispatchPageMode::Completed:ECommissionDispatchPageMode::InProgress);}
        else CloseQuestDispatchPage();
    }
}

void UPlayerNotebookWidget::BindCommissionRecordSources()
{
    if(!bUseRuntimeCommissionRecords)return;
    auto* GI=GetGameInstance();auto* Source=GI?GI->GetSubsystem<UCommissionSubsystem>():nullptr;
    if(Source && BoundCommissionSource.Get()!=Source)
    {
        UnbindCommissionRecordSources();BoundCommissionSource=Source;
        Source->OnStateCommittedNative.AddUObject(this,&ThisClass::HandleNotebookCommissionChanged);
    }
    if(auto* World=GetWorld())for(TActorIterator<ANPCCharacter> It(World);It;++It)
    {
        auto* Info=It->NPCInfoComponent;
        if(Info && !BoundNotebookNPCs.Contains(Info))
        {Info->OnNPCInfoChangedNative.AddUObject(this,&ThisClass::HandleNotebookNPCChanged);BoundNotebookNPCs.Add(Info);}
    }
}
void UPlayerNotebookWidget::UnbindCommissionRecordSources()
{
    if(auto* Source=BoundCommissionSource.Get())Source->OnStateCommittedNative.RemoveAll(this);
    BoundCommissionSource.Reset();
    for(auto& Weak:BoundNotebookNPCs)if(auto* Info=Weak.Get())Info->OnNPCInfoChangedNative.RemoveAll(this);
    BoundNotebookNPCs.Reset();
}
void UPlayerNotebookWidget::HandleNotebookCommissionChanged(const FCommissionInstance&){RefreshCommissionRecords();}
void UPlayerNotebookWidget::HandleNotebookNPCChanged(const FNPCInfo&,const FNPCInfo&){RefreshCommissionRecords();}

