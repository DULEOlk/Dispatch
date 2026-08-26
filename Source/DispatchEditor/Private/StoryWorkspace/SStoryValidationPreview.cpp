#include "StoryWorkspace/SStoryValidationPreview.h"

#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "SStoryValidationPreview"

namespace
{
const FText PreviewPrompt = LOCTEXT(
	"PreviewPrompt",
	"选择支持预览的内容后可启动");

FText GetSeverityText(const EStoryContentValidationSeverity Severity)
{
	switch (Severity)
	{
	case EStoryContentValidationSeverity::Error:
		return LOCTEXT("Error", "错误");
	case EStoryContentValidationSeverity::Warning:
		return LOCTEXT("Warning", "警告");
	case EStoryContentValidationSeverity::Info:
	default:
		return LOCTEXT("Info", "信息");
	}
}
}

void SStoryValidationPreview::Construct(const FArguments& InArgs)
{
	Campaign = InArgs._Campaign;
	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Vertical)
		+ SSplitter::Slot()
		.Value(0.7f)
		[
			SNew(SBorder)
			.Padding(6.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 5.0f)
				[
					SNew(STextBlock).Text(LOCTEXT("ValidationHeading", "Validation"))
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					SAssignNew(ValidationListView,
						SListView<TSharedPtr<FStoryContentValidationMessage>>)
					.ListItemsSource(&ValidationMessages)
					.OnGenerateRow(this, &SStoryValidationPreview::GenerateValidationRow)
					.SelectionMode(ESelectionMode::None)
				]
			]
		]
		+ SSplitter::Slot()
		.Value(0.3f)
		[
			SAssignNew(PreviewArea, SBorder)
			.Padding(8.0f)
			.IsEnabled(false)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock).Text(LOCTEXT("PreviewHeading", "Preview"))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f)
				[
					SNew(STextBlock).Text(PreviewPrompt)
				]
			]
		]
	];

	RefreshValidation();
	PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(
		SharedThis(this), &SStoryValidationPreview::HandleObjectPropertyChanged);
}

SStoryValidationPreview::~SStoryValidationPreview()
{
	if (PropertyChangedHandle.IsValid())
	{
		FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
		PropertyChangedHandle.Reset();
	}
	ValidationListView.Reset();
	PreviewArea.Reset();
	ValidationMessages.Reset();
}

TSharedRef<ITableRow> SStoryValidationPreview::GenerateValidationRow(
	TSharedPtr<FStoryContentValidationMessage> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FStoryContentValidationMessage>>, OwnerTable)
		.Padding(3.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(STextBlock).Text(Item.IsValid()
					? GetSeverityText(Item->Severity)
					: FText::GetEmpty())
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.7f)
			[
				SNew(STextBlock).Text(Item.IsValid()
					? Item->Message
					: FText::GetEmpty())
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.3f)
			[
				SNew(STextBlock).Text(Item.IsValid()
					? FText::FromString(Item->AssetPath.ToString())
					: FText::GetEmpty())
			]
		];
}

void SStoryValidationPreview::RefreshValidation()
{
	ValidationMessages.Reset();
	FStoryContentCatalogEditorService Service;
	for (FStoryContentValidationMessage& Message : Service.ValidateWorkspace(Campaign.Get()))
	{
		ValidationMessages.Add(
			MakeShared<FStoryContentValidationMessage>(MoveTemp(Message)));
	}
	if (ValidationListView.IsValid())
	{
		ValidationListView->RequestListRefresh();
	}
}

void SStoryValidationPreview::HandleObjectPropertyChanged(
	UObject* Object,
	FPropertyChangedEvent& PropertyChangedEvent)
{
	const UStoryCampaignDefinition* ValidCampaign = Campaign.Get();
	if (Object == nullptr || ValidCampaign == nullptr)
	{
		return;
	}

	const UStoryContentCatalog* Catalog = ValidCampaign->ContentCatalog;
	if (Object == ValidCampaign
		|| Object == Catalog
		|| (Catalog != nullptr && Catalog->ContainsContent(Object)))
	{
		RefreshValidation();
	}
}

#if WITH_DEV_AUTOMATION_TESTS
FText SStoryValidationPreview::GetPreviewPromptForTesting() const
{
	return PreviewPrompt;
}

bool SStoryValidationPreview::IsPreviewEnabledForTesting() const
{
	return PreviewArea.IsValid() && PreviewArea->IsEnabled();
}

void SStoryValidationPreview::SetPreviewEnabledForTesting(const bool bEnabled)
{
	if (PreviewArea.IsValid())
	{
		PreviewArea->SetEnabled(bEnabled);
	}
}
#endif

#undef LOCTEXT_NAMESPACE
