#include "StoryWorkspace/StoryUIPreviewRequest.h"

#include "Engine/World.h"
#include "Commission/CommissionDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Writing/DailyWritingSubsystem.h"

namespace
{
FString DescribePath(const FSoftObjectPath& Path)
{
	return Path.IsNull() ? TEXT("<None>") : Path.ToString();
}

FString DescribeClueSelection(const TArray<TSoftObjectPtr<UClueDefinition>>& Clues)
{
	if (Clues.IsEmpty())
	{
		return TEXT("<None>");
	}

	TArray<FString> Paths;
	Paths.Reserve(Clues.Num());
	for (const TSoftObjectPtr<UClueDefinition>& Clue : Clues)
	{
		Paths.Add(DescribePath(Clue.ToSoftObjectPath()));
	}
	return FString::Join(Paths, TEXT(", "));
}

template <typename DefinitionType>
bool IsRegisteredAtPath(const TArray<TSoftObjectPtr<DefinitionType>>& RegisteredDefinitions,
	const FSoftObjectPath& CandidatePath)
{
	return RegisteredDefinitions.ContainsByPredicate([&CandidatePath](const TSoftObjectPtr<DefinitionType>& Registered)
	{
		return Registered.ToSoftObjectPath() == CandidatePath;
	});
}

void AddError(TArray<FText>& OutErrors, const FString& Message)
{
	OutErrors.Add(FText::FromString(Message));
}
}

bool FStoryCluePreviewRequest::Validate(TArray<FText>& OutErrors, const int32 MinimumClues) const
{
	OutErrors.Reset();

	const FSoftObjectPath CampaignPath = Campaign.ToSoftObjectPath();
	UStoryCampaignDefinition* CampaignDefinition = nullptr;
	UStoryContentCatalog* Catalog = nullptr;
	if (CampaignPath.IsNull())
	{
		AddError(OutErrors, TEXT("Campaign <None> is required."));
	}
	else
	{
		CampaignDefinition = Campaign.LoadSynchronous();
		if (CampaignDefinition == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Campaign %s could not be loaded as UStoryCampaignDefinition."),
				*DescribePath(CampaignPath)));
		}
		else if (CampaignDefinition->ContentCatalog == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Campaign %s has no ContentCatalog."),
				*DescribePath(CampaignPath)));
		}
		else
		{
			Catalog = CampaignDefinition->ContentCatalog;
		}
	}

	const FSoftObjectPath DayPath = Day.ToSoftObjectPath();
	UDayDefinition* DayDefinition = nullptr;
	if (DayPath.IsNull())
	{
		AddError(OutErrors, TEXT("Day <None> is required."));
	}
	else
	{
		DayDefinition = Day.LoadSynchronous();
		if (DayDefinition == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Day %s could not be loaded as UDayDefinition."),
				*DescribePath(DayPath)));
		}
		else
		{
			if (Catalog == nullptr)
			{
				AddError(OutErrors, FString::Printf(TEXT("Day %s cannot be checked because the Campaign ContentCatalog is unavailable."),
					*DescribePath(DayPath)));
			}
			else if (!IsRegisteredAtPath(Catalog->Days, DayPath))
			{
				AddError(OutErrors, FString::Printf(TEXT("Day %s is not registered in Campaign ContentCatalog %s."),
					*DescribePath(DayPath), *Catalog->GetPathName()));
			}

			if (DayDefinition->DayNumber <= 0)
			{
				AddError(OutErrors, FString::Printf(TEXT("Day %s has non-positive DayNumber %d."),
					*DescribePath(DayPath), DayDefinition->DayNumber));
			}

			TArray<FText> DayErrors;
			if (!DayDefinition->ValidateStoryContent(DayErrors))
			{
				for (const FText& DayError : DayErrors)
				{
					AddError(OutErrors, FString::Printf(TEXT("Day %s is invalid: %s"),
						*DescribePath(DayPath), *DayError.ToString()));
				}
			}

			FString WritingError;
			if (!UDailyWritingSubsystem::ValidateTemplate(DayDefinition->DailyWriting, WritingError))
			{
				AddError(OutErrors, FString::Printf(TEXT("Day %s cannot BeginDay: %s"),
					*DescribePath(DayPath), *WritingError));
			}
		}
	}

	if (CollectedClues.Num() < MinimumClues)
	{
		AddError(OutErrors, FString::Printf(TEXT("Collected clue selection %s must contain at least two clues."),
			*DescribeClueSelection(CollectedClues)));
	}

	TSet<FSoftObjectPath> SelectedCluePaths;
	TMap<FName, FSoftObjectPath> SelectedClueIDs;
	for (const TSoftObjectPtr<UClueDefinition>& Clue : CollectedClues)
	{
		const FSoftObjectPath CluePath = Clue.ToSoftObjectPath();
		const FString ClueDescription = DescribePath(CluePath);
		if (CluePath.IsNull())
		{
			AddError(OutErrors, TEXT("Collected clue <None> is required."));
			continue;
		}

		if (SelectedCluePaths.Contains(CluePath))
		{
			AddError(OutErrors, FString::Printf(TEXT("Collected clue %s is selected more than once (duplicate soft path %s)."),
				*ClueDescription, *ClueDescription));
		}
		else
		{
			SelectedCluePaths.Add(CluePath);
		}

		UClueDefinition* ClueDefinition = Clue.LoadSynchronous();
		if (ClueDefinition == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Collected clue %s could not be loaded as UClueDefinition."),
				*ClueDescription));
			continue;
		}

		if (Catalog == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Collected clue %s cannot be checked because the Campaign ContentCatalog is unavailable."),
				*ClueDescription));
		}
		else if (!IsRegisteredAtPath(Catalog->Clues, CluePath))
		{
			AddError(OutErrors, FString::Printf(TEXT("Collected clue %s is not registered in Campaign ContentCatalog %s."),
				*ClueDescription, *Catalog->GetPathName()));
		}

		const FName ClueID = ClueDefinition->GetStoryContentID();
		if (ClueID.IsNone())
		{
			AddError(OutErrors, FString::Printf(TEXT("Collected clue %s has an empty effective content ID."),
				*ClueDescription));
		}
		else if (const FSoftObjectPath* ExistingPath = SelectedClueIDs.Find(ClueID))
		{
			AddError(OutErrors, FString::Printf(TEXT(
				"Collected clue %s duplicates effective content ID '%s' already selected by %s."),
				*ClueDescription, *ClueID.ToString(), *DescribePath(*ExistingPath)));
		}
		else
		{
			SelectedClueIDs.Add(ClueID, CluePath);
		}

		TArray<FText> ClueErrors;
		if (!ClueDefinition->ValidateStoryContent(ClueErrors))
		{
			for (const FText& ClueError : ClueErrors)
			{
				AddError(OutErrors, FString::Printf(TEXT("Collected clue %s is invalid: %s"),
					*ClueDescription, *ClueError.ToString()));
			}
		}
	}

	const FSoftObjectPath WidgetPath = NotebookWidgetClass.ToSoftObjectPath();
	if (WidgetPath.IsNull())
	{
		AddError(OutErrors, TEXT("Notebook Widget class <None> is required."));
	}
	else
	{
		UObject* LoadedWidgetObject = WidgetPath.TryLoad();
		if (LoadedWidgetObject == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Notebook Widget class %s could not be loaded."),
				*DescribePath(WidgetPath)));
		}
		else if (UClass* WidgetClass = Cast<UClass>(LoadedWidgetObject); WidgetClass == nullptr)
		{
			AddError(OutErrors, FString::Printf(TEXT("Notebook Widget class %s does not resolve to a UClass."),
				*DescribePath(WidgetPath)));
		}
		else if (!WidgetClass->IsChildOf(UPlayerNotebookWidget::StaticClass()))
		{
			AddError(OutErrors, FString::Printf(TEXT("Notebook Widget class %s does not derive from UPlayerNotebookWidget."),
				*DescribePath(WidgetPath)));
		}
	}

	if (PreviewMap.IsNull())
	{
		AddError(OutErrors, TEXT("Preview map <None> is required."));
	}
	else if (Cast<UWorld>(PreviewMap.TryLoad()) == nullptr)
	{
		AddError(OutErrors, FString::Printf(TEXT("Preview map %s could not be loaded as UWorld."),
			*DescribePath(PreviewMap)));
	}

	return OutErrors.IsEmpty();
}

bool FStoryNotebookPreviewRequest::BuildAssociatedRecords(TArray<FNotebookCommissionRecord>& OutRecords,TArray<FText>& OutErrors) const
{
    OutRecords.Reset();OutErrors.Reset();TSet<FName> IDs;
    for(int32 Index=0;Index<Quests.Num();++Index)
    {
        const auto& Entry=Quests[Index];FNotebookCommissionRecord Record;
        Record.Commission=Entry.Commission;Record.Executor=Entry.Executor;Record.Stage=Entry.Stage;
        Record.bAwaitingReport=Entry.bAwaitingReport;Record.DispatchDay=Entry.DispatchDay;
        Record.CompletedDay=Entry.CompletedDay;Record.CurrentDay=Entry.CurrentDay;
        Record.ReviewedOutcomeID=Entry.ReviewedOutcomeID;
        Record.RelatedObservations=Entry.RelatedObservations;
        Record.CarriedItems=Entry.CarriedItems;
        Record.CarriedItemResults=Entry.CarriedItemResults;
        Record.PreviewReportText=Entry.PreviewReportText;
        Record.bPreviewAssessmentEnabled=Entry.bPreviewAssessmentEnabled;
        Record.PreviewAssessment=Entry.PreviewAssessment;
        FQuestInfo Quest;FCommissionDispatchPresentation Page;
        if(!UNotebookCommissionData::ReadRecord(Record,Quest,Page) || Quest.QuestTitle.IsEmpty())
            AddError(OutErrors,FString::Printf(TEXT("记录本委托[%d]：检查委托ID/标题、已关联NPC引用、分类与日期（0表示未记录）。"),Index));
        else if(IDs.Contains(Quest.QuestID))
            AddError(OutErrors,FString::Printf(TEXT("记录本委托[%d]：重复委托ID %s。"),Index,*Quest.QuestID.ToString()));
        else {IDs.Add(Quest.QuestID);OutRecords.Add(Record);}
    }
    if(!OutErrors.IsEmpty())OutRecords.Reset();
    return OutErrors.IsEmpty();
}

bool FStoryNotebookPreviewRequest::BuildContents(TArray<FQuestInfo>& OutQuests,
	TArray<FDispatchItemInfo>& OutItems, TArray<FText>& OutErrors) const
{
	OutQuests.Reset(); OutItems.Reset(); OutErrors.Reset();
    TArray<FNotebookCommissionRecord> Records;
    if(BuildAssociatedRecords(Records,OutErrors))for(const auto& Record:Records)
    { FCommissionDispatchPresentation Page;FQuestInfo Quest;UNotebookCommissionData::ReadRecord(Record,Quest,Page);OutQuests.Add(Quest); }
	if (Items.Num() > UPlayerNotebookWidget::InventorySlotsPerPage)
		AddError(OutErrors, TEXT("记录本物品预览最多16项；当前物品页只有16个显示槽。"));
	TSet<FName> ItemIDs;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const auto& Entry = Items[Index];
		UClass* Class = Entry.ItemClass.LoadSynchronous();
		const AItem* Source = Class && Class->IsChildOf(AItem::StaticClass()) && !Class->HasAnyClassFlags(CLASS_Abstract)
			? Class->GetDefaultObject<AItem>() : nullptr;
		if (!Source || Source->ItemInfo.ItemID.IsNone() || Source->ItemInfo.ItemName.IsEmpty()
			|| Entry.Count < 1 || Entry.Count > Source->ItemInfo.MaxStack)
		{
			AddError(OutErrors, FString::Printf(TEXT("记录本物品[%d] %s：请选择有ID/名称的物品蓝图类，数量需在1到其MaxStack之间。"), Index,
				*DescribePath(Entry.ItemClass.ToSoftObjectPath())));
			continue;
		}
		if (ItemIDs.Contains(Source->ItemInfo.ItemID))
		{
			AddError(OutErrors, FString::Printf(TEXT("记录本物品[%d] %s：重复物品ID %s，请合并数量。"), Index,
				*Class->GetPathName(), *Source->ItemInfo.ItemID.ToString()));
			continue;
		}
		ItemIDs.Add(Source->ItemInfo.ItemID);
		FDispatchItemInfo Copy = Source->ItemInfo;
		Copy.Count = Entry.Count;
		OutItems.Add(Copy);
	}
	if (!OutErrors.IsEmpty()) { OutQuests.Reset(); OutItems.Reset(); }
	return OutErrors.IsEmpty();
}

bool FStoryNotebookPreviewRequest::Validate(TArray<FText>& OutErrors) const
{
	TArray<FQuestInfo> QuestData; TArray<FDispatchItemInfo> ItemData;
	BuildContents(QuestData, ItemData, OutErrors);
	if (!Day.IsNull() || !CollectedClues.IsEmpty())
	{
		TArray<FText> ClueErrors;
		FStoryCluePreviewRequest::Validate(ClueErrors, 0);
		OutErrors.Append(ClueErrors);
	}
	else
	{
		UClass* Class = NotebookWidgetClass.LoadSynchronous();
		if (!Class || !Class->IsChildOf(UPlayerNotebookWidget::StaticClass()))
			AddError(OutErrors, TEXT("请选择有效的玩家记录本Widget类。"));
		if (PreviewMap.IsNull() || !Cast<UWorld>(PreviewMap.TryLoad()))
			AddError(OutErrors, FText::Format(NSLOCTEXT("NotebookPreview", "InvalidMap", "预览地图无法加载：{0}"), FText::FromString(DescribePath(PreviewMap))).ToString());
	}
	return OutErrors.IsEmpty();
}

bool FStoryCommissionPreviewRequest::Validate(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	TArray<FText> AssetErrors;
	UStoryCommissionPreviewSession::ValidateAssets(Assets, AssetErrors);
	OutErrors.Append(AssetErrors);

	const FSoftObjectPath SelectionPath = SelectionWidgetClass.ToSoftObjectPath();
	if (SelectionPath.IsNull())
	{
		AddError(OutErrors, TEXT("Selection Widget class <None> is required."));
	}
	else if (UObject* LoadedObject = SelectionPath.TryLoad(); LoadedObject == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Selection Widget class %s could not be loaded."),
			*DescribePath(SelectionPath)));
	}
	else if (UClass* WidgetClass = Cast<UClass>(LoadedObject); WidgetClass == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Selection Widget class %s does not resolve to a UClass."),
			*DescribePath(SelectionPath)));
	}
	else if (!WidgetClass->IsChildOf(UCommissionSelectionUIBase::StaticClass()))
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Selection Widget class %s does not derive from UCommissionSelectionUIBase."),
			*DescribePath(SelectionPath)));
	}

	const FSoftObjectPath CardPath = CardWidgetClass.ToSoftObjectPath();
	if (CardPath.IsNull())
	{
		AddError(OutErrors, TEXT("Card Widget class <None> is required."));
	}
	else if (UObject* LoadedObject = CardPath.TryLoad(); LoadedObject == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Card Widget class %s could not be loaded."),
			*DescribePath(CardPath)));
	}
	else if (UClass* WidgetClass = Cast<UClass>(LoadedObject); WidgetClass == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Card Widget class %s does not resolve to a UClass."),
			*DescribePath(CardPath)));
	}
	else if (!WidgetClass->IsChildOf(UCommissionCardWidgetBase::StaticClass()))
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Card Widget class %s does not derive from UCommissionCardWidgetBase."),
			*DescribePath(CardPath)));
	}

	const FSoftObjectPath DispatchPath = DispatchWidgetClass.ToSoftObjectPath();
	if (DispatchPath.IsNull())
	{
		AddError(OutErrors, TEXT("Dispatch Widget class <None> is required."));
	}
	else if (UObject* LoadedObject = DispatchPath.TryLoad(); LoadedObject == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Dispatch Widget class %s could not be loaded."),
			*DescribePath(DispatchPath)));
	}
	else if (UClass* WidgetClass = Cast<UClass>(LoadedObject); WidgetClass == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Dispatch Widget class %s does not resolve to a UClass."),
			*DescribePath(DispatchPath)));
	}
	else if (!WidgetClass->IsChildOf(UCommissionDispatchUIBase::StaticClass()))
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Dispatch Widget class %s does not derive from UCommissionDispatchUIBase."),
			*DescribePath(DispatchPath)));
	}

	if (PreviewMap.IsNull())
	{
		AddError(OutErrors, TEXT("Preview map <None> is required."));
	}
	else if (Cast<UWorld>(PreviewMap.TryLoad()) == nullptr)
	{
		AddError(OutErrors, FString::Printf(
			TEXT("Preview map %s could not be loaded as UWorld."),
			*DescribePath(PreviewMap)));
	}

	return OutErrors.IsEmpty();
}
