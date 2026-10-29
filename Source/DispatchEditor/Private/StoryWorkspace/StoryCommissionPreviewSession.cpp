#include "StoryWorkspace/StoryCommissionPreviewSession.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Engine/Texture2D.h"

namespace
{
void ApplyPreviewAssessment(const FStoryCommissionPreviewSnapshot& Snapshot,UCommissionDispatchUIBase* Widget)
{
    if(!Snapshot.bPreviewAssessmentEnabled)return;
    auto Data=Widget->Presentation;
    Data.NPCBody=StaticEnum<ENPCCommissionAssessment>()->GetDisplayNameTextByValue(static_cast<int64>(Snapshot.PreviewAssessment));
    Data.NPCStatus=FText::Format(NSLOCTEXT("CommissionPreview","SampleFourFields","健康：{0}\n身体：{1}\n状态：{2}\n信任：{3}"),Data.NPCHealth,Data.NPCBody,Data.NPCState,Data.NPCTrust);
    Widget->ApplyPresentation(Data);
}
}

bool UStoryCommissionPreviewSession::ValidateAssets(const TArray<FStoryCommissionPreviewAssetEntry>& Entries, TArray<FText>& Errors)
{
	Errors.Reset();
	if (Entries.IsEmpty()) Errors.Add(FText::FromString(TEXT("DA 模式至少需要一行委托 DA 和执行 NPC DA。")));
	TSet<FName> IDs;
	for (int32 I = 0; I < FMath::Min(Entries.Num(), UCommissionSelectionUIBase::MaximumVisibleCommissions); ++I)
	{
		auto* Commission = Entries[I].Commission.LoadSynchronous();
		auto* NPC = Entries[I].NPC.LoadSynchronous();
		auto Error = [&Errors, I](const FString& Message)
		{ Errors.Add(FText::FromString(FString::Printf(TEXT("第 %d 行：%s"), I + 1, *Message))); };
		if (!Commission) Error(TEXT("请选择可读取的委托 DA。"));
		else
		{
			const FCommissionPresentation Presentation = Commission->GetResolvedPresentation();
			if (Commission->CommissionID.IsNone()) Error(TEXT("委托 DA 的 Commission ID 不能为空。"));
			else if (IDs.Contains(Commission->CommissionID)) Error(TEXT("委托 ID 重复。"));
			IDs.Add(Commission->CommissionID);
			if (!Presentation.DetailImage.IsNull() && !Presentation.DetailImage.LoadSynchronous())
				Error(TEXT("委托图片引用失效。"));
		}
		if (!NPC) Error(TEXT("请选择可读取的 NPC DA。"));
		else
		{
			if (NPC->NPCID.IsNone()) Error(TEXT("NPC DA 的 NPC ID 不能为空。"));
			if (!NPC->Portrait.IsNull() && !NPC->Portrait.LoadSynchronous()) Error(TEXT("NPC 头像引用失效。"));
		}
		if(Entries[I].bPreviewAssessmentEnabled && !StaticEnum<ENPCCommissionAssessment>()->IsValidEnumValue(static_cast<int64>(Entries[I].PreviewAssessment)))
			Error(TEXT("模拟身体评估选项无效。"));
	}
	return Errors.IsEmpty();
}
bool UStoryCommissionPreviewSession::Initialize(bool bUseAssets, const TArray<FStoryCommissionPreviewAssetEntry>& Entries, FText& Error)
{
	Reset();
	Error = FText::GetEmpty();
	if (!bUseAssets)
	{
		Error = FText::FromString(TEXT("Commission 预览只读取正式 DA；请至少选择一组委托 DA 和执行 NPC DA。"));
		return false;
	}
	TArray<FText> Errors;
	if (!ValidateAssets(Entries, Errors)) { Error = Errors[0]; return false; }
	for (int32 I = 0; I < FMath::Min(Entries.Num(), UCommissionSelectionUIBase::MaximumVisibleCommissions); ++I)
	{
		FStoryCommissionPreviewSnapshot Snapshot;
		Snapshot.Commission = DuplicateObject<UCommissionDefinition>(Entries[I].Commission.Get(), this,
			MakeUniqueObjectName(this, UCommissionDefinition::StaticClass(), TEXT("PreviewCommission")));
		Snapshot.NPC = DuplicateObject<UNPCDefinition>(Entries[I].NPC.Get(), this,
			MakeUniqueObjectName(this, UNPCDefinition::StaticClass(), TEXT("PreviewNPC")));
		Snapshot.PreviewPreparations = Entries[I].PreviewPreparations;
		Snapshot.bPreviewAssessmentEnabled = Entries[I].bPreviewAssessmentEnabled;
		Snapshot.PreviewAssessment = Entries[I].PreviewAssessment;
		if(!Entries[I].PreviewReactionText.IsEmpty())
			Snapshot.Commission->DefaultPreviewReactionText=Entries[I].PreviewReactionText;
		Snapshot.Commission->ClearFlags(RF_Public | RF_Standalone);
		Snapshot.Commission->SetFlags(RF_Transient);
		Snapshot.NPC->ClearFlags(RF_Public | RF_Standalone);
		Snapshot.NPC->SetFlags(RF_Transient);
		Snapshots.Add(Snapshot);
	}
	return !Snapshots.IsEmpty();
}
TArray<UCommissionDefinition*> UStoryCommissionPreviewSession::GetCommissions() const
{
	TArray<UCommissionDefinition*> Result;
	for (const auto& Snapshot : Snapshots) Result.Add(Snapshot.Commission);
	return Result;
}
bool UStoryCommissionPreviewSession::Present(UCommissionDefinition* Selected, UCommissionDispatchUIBase* Widget) const
{
	if (!IsValid(Selected) || !IsValid(Widget)) return false;
	for (const auto& Snapshot : Snapshots)
		if (Snapshot.Commission == Selected)
		{
			if(!Widget->InitializeFromDefinitions(Snapshot.Commission, Snapshot.NPC))return false;
			ApplyPreviewAssessment(Snapshot,Widget);return true;
		}
	return false;
}

bool UStoryCommissionPreviewSession::InitializeDraft(UCommissionDefinition* Selected, UCommissionDispatchUIBase* Widget) const
{
	if (!IsValid(Selected) || !IsValid(Widget)) return false;
	for (const auto& Snapshot : Snapshots)
		if (Snapshot.Commission == Selected)
		{
			if(!Widget->InitializePreviewDraft(Snapshot.Commission, Snapshot.NPC, Snapshot.PreviewPreparations))return false;
			ApplyPreviewAssessment(Snapshot,Widget);return true;
		}
	return false;
}

void UStoryCommissionPreviewSession::Reset() { Snapshots.Reset(); }
