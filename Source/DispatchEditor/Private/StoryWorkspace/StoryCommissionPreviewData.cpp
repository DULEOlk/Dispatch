#include "StoryWorkspace/StoryCommissionPreviewData.h"

#include "Commission/CommissionDefinition.h"

namespace
{
struct FPreviewCommissionSeed
{
	const TCHAR* ObjectName;
	const TCHAR* CommissionID;
	const TCHAR* Title;
	const TCHAR* Summary;
	const TCHAR* Description;
};

constexpr FPreviewCommissionSeed Seeds[] = {
	{
		TEXT("PreviewCommission_HeartlessDeer"),
		TEXT("Preview.Commission.HeartlessDeer"),
		TEXT("没有心脏的鹿"),
		TEXT("找到那头鹿，并带回它的心脏。"),
		TEXT("猎人最后一次见到它时，它正沿着东边林地向北移动。")
	},
	{
		TEXT("PreviewCommission_SilentBell"),
		TEXT("Preview.Commission.SilentBell"),
		TEXT("不能敲响的钟"),
		TEXT("调查古钟沉默的原因。"),
		TEXT("教堂的钟已经数日没有响起，镇民担心这不是普通故障。")
	},
	{
		TEXT("PreviewCommission_MissingMerchant"),
		TEXT("Preview.Commission.MissingMerchant"),
		TEXT("消失的商队"),
		TEXT("寻找在南部荒原失去踪迹的商队。"),
		TEXT("商队原定昨夜抵达，但道路上只留下散乱的车辙。")
	}
};
}

TArray<UCommissionDefinition*> FStoryCommissionPreviewData::CreateTransientDefinitions(
	UObject* Outer)
{
	TArray<UCommissionDefinition*> Definitions;
	if (!IsValid(Outer))
	{
		return Definitions;
	}

	Definitions.Reserve(UE_ARRAY_COUNT(Seeds));
	for (const FPreviewCommissionSeed& Seed : Seeds)
	{
		const FName ObjectName = MakeUniqueObjectName(
			Outer,
			UCommissionDefinition::StaticClass(),
			FName(Seed.ObjectName));
		UCommissionDefinition* Definition = NewObject<UCommissionDefinition>(
			Outer,
			UCommissionDefinition::StaticClass(),
			ObjectName,
			RF_Transient);
		Definition->CommissionID = FName(Seed.CommissionID);
		Definition->Display.QuestID = Definition->CommissionID;
		Definition->Display.QuestTitle = FText::FromString(Seed.Title);
		Definition->Display.QuestSummary = FText::FromString(Seed.Summary);
		Definition->Display.QuestDescription = FText::FromString(Seed.Description);
		Definition->Display.QuestMeta = FText::FromString(TEXT("隔离预览测试数据"));
		Definition->MaxPreparationSlots = 3;
		Definition->AllowedPreparationTypes = {
			ECommissionPreparationType::Item,
			ECommissionPreparationType::Clue,
			ECommissionPreparationType::Evidence};
		Definitions.Add(Definition);
	}
	return Definitions;
}

