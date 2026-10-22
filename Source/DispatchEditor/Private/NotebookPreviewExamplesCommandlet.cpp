#include "NotebookPreviewExamplesCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Commission/CommissionDefinition.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "UObject/SavePackage.h"

namespace
{
const FString Directory(TEXT("/Game/Developers/NotebookPreview/Commissions"));
struct FExample
{
	const TCHAR* Asset;
	const TCHAR* Title;
	const TCHAR* Location;
	const TCHAR* Summary;
	const TCHAR* Description;
	EQuestNotebookStage Stage;
};
const FExample Examples[] = {
	{TEXT("DA_NBP_01_MissingForester"), TEXT("失联的守林人"), TEXT("北部林地 · 旧哨所"),
		TEXT("前往旧哨所寻找守林人，\n确认他未回信的原因。"),
		TEXT("守林人已有三日没有送来巡林记录，哨所附近却仍能看到夜间灯光。\n请沿北部林道查看他的住处，带回可确认身份的消息。\n\n此为开发用界面示例，不代表正式剧情。"), EQuestNotebookStage::Pending},
	{TEXT("DA_NBP_02_WellBell"), TEXT("旧井里的钟声"), TEXT("村庄西侧 · 废弃水井"),
		TEXT("调查夜间井底的异响，\n记录声音出现的时刻。"),
		TEXT("几名村民声称午夜能从废井里听见钟声，但白天井底只有积水。\n先检查井口周围的痕迹，再询问附近住户。未经确认，请勿独自下井。\n\n此为开发用界面示例，不代表正式剧情。"), EQuestNotebookStage::Pending},
	{TEXT("DA_NBP_03_EmptyCrates"), TEXT("夜间运来的空箱"), TEXT("东门仓库 · 后院"),
		TEXT("核对无人认领的货箱，\n查明运输记录与去向。"),
		TEXT("仓库收到几只没有署名的木箱，登记簿上却记着整车货物。\n请核对车辙、封条与值夜人的口述，区分亲眼所见和传闻。\n\n此为开发用界面示例，不代表正式剧情。"), EQuestNotebookStage::Pending},
	{TEXT("DA_NBP_04_MedicineEscort"), TEXT("护送药材商队"), TEXT("贸易之路 · 南段"),
		TEXT("护送药材送达临时诊所，\n确保货物与人员安全。"),
		TEXT("诊所需要的药材已装车出发，南段旧路近日多次出现落石。\n派出的队伍需确认道路情况，并在抵达后带回收货凭据。\n\n“进行中”仅为本次预览的列表分类，没有创建真实派遣实例。"), EQuestNotebookStage::Active},
	{TEXT("DA_NBP_05_MissingVillagers"), TEXT("调查失踪村民"), TEXT("风语平原 · 西侧村庄"),
		TEXT("走访失踪者最后出现处，\n核实各方说法的差异。"),
		TEXT("两名村民离家后没有返回，同行者对最后一次见面的地点说法不一。\n调查队正在核对路径与目击时间。请把确定事实与推测分别记录。\n\n“进行中”仅为本次预览的列表分类，没有创建真实派遣实例。"), EQuestNotebookStage::Active},
	{TEXT("DA_NBP_06_RoadMarkers"), TEXT("修复北路路标"), TEXT("北部岔路 · 石桥附近"),
		TEXT("补齐损坏的路标，\n确认桥边岔路指向。"),
		TEXT("石桥附近的两块路标已经重新固定，通往村庄和哨所的方向也完成核对。\n此条用于检查已完成分类、长文本详情以及选中提示。\n\n“已完成”仅为界面示例，不包含报告、奖励或结算。"), EQuestNotebookStage::Completed}
};
FString PackageFor(const FExample& Example) { return Directory / Example.Asset; }
}

int32 UNotebookPreviewExamplesCommandlet::Main(const FString& Params)
{
	const bool bCreate = FParse::Param(*Params, TEXT("Create"));
	if (!bCreate && !FParse::Param(*Params, TEXT("Audit"))) return 1;
	const TCHAR* Icons[] = {
		TEXT("/Game/UI/Quest_Notice/Quest/ChatGPT_Image_2026年7月28日_02_42_12.ChatGPT_Image_2026年7月28日_02_42_12"),
		TEXT("/Game/UI/Quest_Notice/Quest/T_QuestInk_Tonal_Transparent_v01.T_QuestInk_Tonal_Transparent_v01")};
	if (bCreate)
	{
		for (const FExample& Example : Examples)
			if (FPackageName::DoesPackageExist(PackageFor(Example)))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookExamples: refusing to overwrite %s"), *PackageFor(Example));
				return 1;
			}
		for (const TCHAR* Icon : Icons) if (!LoadObject<UTexture2D>(nullptr, Icon)) return 1;
	}
	TArray<FStoryNotebookQuestPreviewEntry> Entries;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Examples); ++Index)
	{
		const FExample& Example = Examples[Index];
		const FString Package = PackageFor(Example);
		UCommissionDefinition* DA = nullptr;
		if (bCreate)
		{
			DA = NewObject<UCommissionDefinition>(CreatePackage(*Package), Example.Asset, RF_Public | RF_Standalone);
			DA->CommissionID = FName(*FString::Printf(TEXT("Dev.NotebookPreview.%02d"), Index + 1));
			DA->Presentation.Title = FText::FromString(Example.Title);
			DA->Presentation.Location = FText::FromString(Example.Location);
			DA->Presentation.Summary = FText::FromString(Example.Summary);
			DA->Presentation.Description = FText::FromString(Example.Description);
			DA->Presentation.Meta = FText::FromString(TEXT("开发预览示例 · 非正式剧情 · 不接入存档"));
			DA->Presentation.ListIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Icons[Index % 2]));
			DA->Presentation.DetailImage = DA->Presentation.ListIcon;
			DA->Presentation.MapImage = DA->Presentation.ListIcon;
			DA->SpecialRequirements = FText::FromString(TEXT("仅用于记录本界面预览；分类由预览设置指定，不执行派遣或结算。"));
			DA->DefaultPreviewReactionText = FText::FromString(TEXT("这是一份开发用示例委托。"));
			DA->AllowedPreparationTypes = {ECommissionPreparationType::Item, ECommissionPreparationType::Clue, ECommissionPreparationType::Evidence};
			DA->DefaultOutcomeID = TEXT("Dev.PreviewOnly");
			FCommissionBranchRule& Branch = DA->Branches.AddDefaulted_GetRef();
			Branch.OutcomeID = DA->DefaultOutcomeID;
			Branch.Outcome.OutcomeID = DA->DefaultOutcomeID;
			Branch.Outcome.ResultTitle = FText::FromString(TEXT("预览占位结果"));
			Branch.Outcome.ResultSummary = FText::FromString(TEXT("开发示例，不接入正式结果与奖励。"));
			FString Error;
			if (!DA->ValidateDefinition(Error)) { UE_LOG(LogTemp, Error, TEXT("NotebookExamples: %s"), *Error); return 1; }
			FAssetRegistryModule::AssetCreated(DA);
			FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
			const FString Filename = FPackageName::LongPackageNameToFilename(Package, FPackageName::GetAssetPackageExtension());
			if (!UPackage::SavePackage(DA->GetOutermost(), DA, *Filename, Args)) return 1;
		}
		else DA = LoadObject<UCommissionDefinition>(nullptr, *(Package + TEXT(".") + Example.Asset));
		if (!DA) return 1;
		const FCommissionPresentation P = DA->GetResolvedPresentation();
		FString Error;
		if (P.Title.IsEmpty() || P.Location.IsEmpty() || P.Summary.IsEmpty() || P.Description.IsEmpty()
			|| !P.ListIcon.LoadSynchronous() || !DA->ValidateDefinition(Error)) return 1;
		FStoryNotebookQuestPreviewEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Commission = DA; Entry.Stage = Example.Stage;
		UE_LOG(LogTemp, Display, TEXT("NotebookExamples: %s | %s | stage=%d"), *Package, *P.Title.ToString(), int32(Example.Stage));
	}
	UStoryWorkspaceEditorSettings* Settings = GetMutableDefault<UStoryWorkspaceEditorSettings>();
	if (bCreate)
	{
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookExamples_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		if (IFileManager::Get().FileExists(*GEditorPerProjectIni)
			&& IFileManager::Get().Copy(*(Backup / TEXT("EditorPerProjectUserSettings.ini")), *GEditorPerProjectIni, false) != COPY_OK) return 1;
		for (const auto& Entry : Entries)
		{
			if (Settings->NotebookPreviewQuests.ContainsByPredicate([&](const auto& Existing) { return Existing.Commission == Entry.Commission; })) continue;
			if (auto* Empty = Settings->NotebookPreviewQuests.FindByPredicate([](const auto& Existing) { return Existing.Commission.IsNull(); })) *Empty = Entry;
			else Settings->NotebookPreviewQuests.Add(Entry);
		}
		Settings->SaveConfig(CPF_Config, *GEditorPerProjectIni);
		FFileHelper::SaveStringToFile(TEXT("Development-only notebook examples. Source Campaign/Catalog/Widgets untouched.\n"), *(Backup / TEXT("README.txt")));
		UE_LOG(LogTemp, Display, TEXT("NotebookExamples: preference backup=%s; config=%s"), *Backup, *GEditorPerProjectIni);
	}
	FStoryNotebookPreviewRequest Request;
	Request.Quests = Entries;
	Request.NotebookWidgetClass = Settings->NotebookWidgetClass;
	Request.PreviewMap = Settings->PreviewMap;
	TArray<FText> Errors;
	if (!Request.Validate(Errors))
	{
		for (const FText& Error : Errors) UE_LOG(LogTemp, Error, TEXT("NotebookExamples: %s"), *Error.ToString());
		return 1;
	}
	for (const auto& Entry : Entries)
		if (!Settings->NotebookPreviewQuests.ContainsByPredicate([&](const auto& Configured)
			{ return Configured.Commission == Entry.Commission && Configured.Stage == Entry.Stage; })) return 1;
	UE_LOG(LogTemp, Display, TEXT("NotebookExamples: verified 6 saved definitions and 3/2/1 preview categories; formal Campaign/Catalog untouched"));
	return 0;
}
