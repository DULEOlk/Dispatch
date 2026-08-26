#include "StoryWorkspace/SStoryWorkspaceSummary.h"

#include "Editor.h"
#include "StateTree.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SStoryWorkspaceSummary"

void SStoryWorkspaceSummary::Construct(const FArguments& InArgs)
{
	Campaign = InArgs._Campaign;
	Mode = InArgs._Mode;
	ChildSlot
	[
		Mode == EStoryWorkspaceSummaryMode::Narrative
			? BuildNarrativeWidget()
			: BuildFlowWidget()
	];
}

TSharedRef<SWidget> SStoryWorkspaceSummary::BuildNarrativeWidget()
{
	return SNew(SBorder)
		.Padding(10.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(STextBlock)
				.Text(this, &SStoryWorkspaceSummary::BuildNarrativeSummary)
				.AutoWrapText(true)
			]
		];
}

TSharedRef<SWidget> SStoryWorkspaceSummary::BuildFlowWidget()
{
	return SNew(SBorder)
		.Padding(10.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock).Text(LOCTEXT("FlowHeading", "Root StateTree"))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 6.0f)
			[
				SNew(STextBlock)
				.Text(this, &SStoryWorkspaceSummary::GetFlowPathText)
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 4.0f)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("MissingFlow", "警告：Campaign 未设置 RootStateTree。"))
				.Visibility(this, &SStoryWorkspaceSummary::GetFlowWarningVisibility)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 8.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenStateTree", "打开 StateTree"))
				.IsEnabled(this, &SStoryWorkspaceSummary::CanOpenFlow)
				.OnClicked(this, &SStoryWorkspaceSummary::HandleOpenFlow)
			]
		];
}

FText SStoryWorkspaceSummary::BuildNarrativeSummary() const
{
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr)
	{
		return LOCTEXT("MissingCampaign", "警告：Story Campaign 不可用。");
	}

	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Campaign ID: %s"),
		*ValidCampaign->CampaignID.ToString()));
	if (ValidCampaign->StartingEpisode != nullptr)
	{
		Lines.Add(FString::Printf(TEXT("Starting Episode: %s (%s)"),
			*ValidCampaign->StartingEpisode->EpisodeID.ToString(),
			*ValidCampaign->StartingEpisode->GetPathName()));
	}
	else
	{
		Lines.Add(TEXT("Starting Episode: 警告：未设置"));
	}

	Lines.Add(TEXT("Episodes:"));
	if (ValidCampaign->Episodes.IsEmpty())
	{
		Lines.Add(TEXT("- 警告：没有 Episode 定义"));
	}
	for (int32 Index = 0; Index < ValidCampaign->Episodes.Num(); ++Index)
	{
		const UStoryEpisodeDefinition* Episode = ValidCampaign->Episodes[Index];
		if (Episode == nullptr)
		{
			Lines.Add(FString::Printf(TEXT("- [%d] 警告：Episode 引用为空"), Index));
			continue;
		}
		Lines.Add(FString::Printf(TEXT("- %s — Day %d — %s"),
			*Episode->EpisodeID.ToString(),
			Episode->DayNumber,
			*Episode->GetPathName()));
	}

	Lines.Add(TEXT(""));
	Lines.Add(TEXT("后续图形编辑器将可视化这些现有 Campaign/Episode 定义，不会创建第二套运行时叙事图。"));
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

FText SStoryWorkspaceSummary::GetFlowPathText() const
{
	const FSoftObjectPath FlowPath = GetFlowPath();
	return FlowPath.IsValid()
		? FText::FromString(FlowPath.ToString())
		: LOCTEXT("NoFlowPath", "未设置");
}

EVisibility SStoryWorkspaceSummary::GetFlowWarningVisibility() const
{
	return HasFlowWarning() ? EVisibility::Visible : EVisibility::Collapsed;
}

bool SStoryWorkspaceSummary::CanOpenFlow() const
{
	return ResolveFlowAsset() != nullptr;
}

UObject* SStoryWorkspaceSummary::ResolveFlowAsset() const
{
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (ValidCampaign == nullptr || ValidCampaign->RootStateTree.IsNull())
	{
		return nullptr;
	}
	if (UStateTree* LoadedStateTree = ValidCampaign->RootStateTree.Get())
	{
		return LoadedStateTree;
	}
	return ValidCampaign->RootStateTree.LoadSynchronous();
}

FReply SStoryWorkspaceSummary::HandleOpenFlow()
{
	if (UObject* FlowAsset = ResolveFlowAsset(); FlowAsset != nullptr && GEditor != nullptr)
	{
		if (UAssetEditorSubsystem* AssetEditorSubsystem =
			GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
		{
			AssetEditorSubsystem->OpenEditorForAsset(FlowAsset);
		}
	}
	return FReply::Handled();
}

FSoftObjectPath SStoryWorkspaceSummary::GetFlowPath() const
{
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	return ValidCampaign != nullptr
		? ValidCampaign->RootStateTree.ToSoftObjectPath()
		: FSoftObjectPath();
}

bool SStoryWorkspaceSummary::HasFlowWarning() const
{
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	return ValidCampaign == nullptr || ValidCampaign->RootStateTree.IsNull();
}

#undef LOCTEXT_NAMESPACE
