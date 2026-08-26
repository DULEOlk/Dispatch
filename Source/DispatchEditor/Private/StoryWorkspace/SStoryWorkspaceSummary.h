#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class UStoryCampaignDefinition;

enum class EStoryWorkspaceSummaryMode : uint8
{
	Narrative,
	Flow
};

class SStoryWorkspaceSummary : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SStoryWorkspaceSummary)
		: _Campaign(nullptr)
		, _Mode(EStoryWorkspaceSummaryMode::Narrative)
	{
	}
		SLATE_ARGUMENT(UStoryCampaignDefinition*, Campaign)
		SLATE_ARGUMENT(EStoryWorkspaceSummaryMode, Mode)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

#if WITH_DEV_AUTOMATION_TESTS
	FText GetSummaryTextForTesting() const { return BuildNarrativeSummary(); }
	FSoftObjectPath GetFlowPathForTesting() const { return GetFlowPath(); }
	bool HasFlowWarningForTesting() const { return HasFlowWarning(); }
	bool CanOpenFlowForTesting() const { return CanOpenFlow(); }
#endif

private:
	TSharedRef<SWidget> BuildNarrativeWidget();
	TSharedRef<SWidget> BuildFlowWidget();
	FText BuildNarrativeSummary() const;
	FSoftObjectPath GetFlowPath() const;
	bool HasFlowWarning() const;
	FText GetFlowPathText() const;
	EVisibility GetFlowWarningVisibility() const;
	bool CanOpenFlow() const;
	UObject* ResolveFlowAsset() const;
	FReply HandleOpenFlow();

	TWeakObjectPtr<UStoryCampaignDefinition> Campaign;
	EStoryWorkspaceSummaryMode Mode = EStoryWorkspaceSummaryMode::Narrative;
};
