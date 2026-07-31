#include "Widget/ClueRichTextBlock.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Text/ITextDecorator.h"
#include "Framework/Text/SlateHyperlinkRun.h"
#include "Framework/Text/SlateTextRun.h"
#include "Framework/Text/WidgetLayoutBlock.h"
#include "Input/CursorReply.h"
#include "Quest/ClueSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Input/SRichTextHyperlink.h"

namespace Dispatch::ClueText
{
bool TryGetClueID(const TMap<FString, FString>& Metadata, FName& OutClueID)
{
	OutClueID = NAME_None;
	const FString* RawClueID = Metadata.Find(TEXT("id"));
	if (!RawClueID)
	{
		return false;
	}

	const FString NormalizedClueID = RawClueID->TrimStartAndEnd();
	if (NormalizedClueID.IsEmpty())
	{
		return false;
	}

	OutClueID = FName(*NormalizedClueID);
	return !OutClueID.IsNone();
}
}

namespace
{
class SHiddenClueHyperlink final : public SRichTextHyperlink
{
public:
	SLATE_BEGIN_ARGS(SHiddenClueHyperlink)
		: _Text()
		, _Style(&FCoreStyle::Get().GetWidgetStyle<FHyperlinkStyle>(TEXT("Hyperlink")))
		, _OnNavigate()
		, _TextShapingMethod()
		, _TextFlowDirection()
	{
	}

		SLATE_ATTRIBUTE(FText, Text)
		SLATE_STYLE_ARGUMENT(FHyperlinkStyle, Style)
		SLATE_EVENT(FSimpleDelegate, OnNavigate)
		SLATE_ARGUMENT(TOptional<ETextShapingMethod>, TextShapingMethod)
		SLATE_ARGUMENT(TOptional<ETextFlowDirection>, TextFlowDirection)
	SLATE_END_ARGS()

	void Construct(
		const FArguments& InArgs,
		const TSharedRef<FSlateHyperlinkRun::FWidgetViewModel>& InViewModel)
	{
		SRichTextHyperlink::Construct(
			SRichTextHyperlink::FArguments()
			.Text(InArgs._Text)
			.Style(InArgs._Style)
			.OnNavigate(InArgs._OnNavigate)
			.TextShapingMethod(InArgs._TextShapingMethod)
			.TextFlowDirection(InArgs._TextFlowDirection),
			InViewModel);
	}

	virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override
	{
		return FCursorReply::Cursor(EMouseCursor::Default);
	}
};

class FHiddenClueHyperlinkRun final : public FSlateHyperlinkRun
{
public:
	static TSharedRef<FHiddenClueHyperlinkRun> Create(
		const FRunInfo& InRunInfo,
		const TSharedRef<const FString>& InText,
		const FHyperlinkStyle& InStyle,
		FOnClick InNavigateDelegate,
		const FTextRange& InRange)
	{
		return MakeShareable(new FHiddenClueHyperlinkRun(
			InRunInfo,
			InText,
			InStyle,
			InNavigateDelegate,
			InRange));
	}

	virtual TSharedRef<ILayoutBlock> CreateBlock(
		const int32 StartIndex,
		const int32 EndIndex,
		const FVector2D Size,
		const FLayoutBlockTextContext& TextContext,
		const TSharedPtr<IRunRenderer>& Renderer) override
	{
		TSharedRef<SWidget> Widget = SNew(SHiddenClueHyperlink, ViewModel)
			.Style(&Style)
			.Text(FText::FromString(FString::ConstructFromPtrSize(**Text + StartIndex, EndIndex - StartIndex)))
			.OnNavigate(this, &FHiddenClueHyperlinkRun::HandleNavigate)
			.TextShapingMethod(TextContext.TextShapingMethod);

		Widget->SlatePrepass();
		Children.Add(Widget);
		return FWidgetLayoutBlock::Create(
			SharedThis(this),
			Widget,
			FTextRange(StartIndex, EndIndex),
			Size,
			TextContext,
			Renderer);
	}

	virtual TSharedRef<IRun> Clone() const override
	{
		return Create(RunInfo, Text, Style, NavigateDelegate, Range);
	}

private:
	FHiddenClueHyperlinkRun(
		const FRunInfo& InRunInfo,
		const TSharedRef<const FString>& InText,
		const FHyperlinkStyle& InStyle,
		FOnClick InNavigateDelegate,
		const FTextRange& InRange)
		: FSlateHyperlinkRun(
			InRunInfo,
			InText,
			InStyle,
			InNavigateDelegate,
			FOnGenerateTooltip(),
			FOnGetTooltipText(),
			InRange)
	{
	}

	void HandleNavigate()
	{
		OnNavigate();
	}
};

class FClueTextDecorator final : public ITextDecorator, public TSharedFromThis<FClueTextDecorator>
{
public:
	explicit FClueTextDecorator(UClueRichTextBlock* InOwner)
		: Owner(InOwner)
	{
	}

	virtual bool Supports(const FTextRunParseResults& RunParseResult, const FString& Text) const override
	{
		return RunParseResult.Name == TEXT("clue");
	}

	virtual TSharedRef<ISlateRun> Create(
		const TSharedRef<FTextLayout>& TextLayout,
		const FTextRunParseResults& RunParseResult,
		const FString& OriginalText,
		const TSharedRef<FString>& InOutModelText,
		const ISlateStyle* Style) override
	{
		FTextRange ModelRange;
		ModelRange.BeginIndex = InOutModelText->Len();
		InOutModelText->Append(OriginalText.Mid(
			RunParseResult.ContentRange.BeginIndex,
			RunParseResult.ContentRange.EndIndex - RunParseResult.ContentRange.BeginIndex));
		ModelRange.EndIndex = InOutModelText->Len();

		FRunInfo RunInfo(RunParseResult.Name);
		for (const TPair<FString, FTextRange>& Pair : RunParseResult.MetaData)
		{
			RunInfo.MetaData.Add(
				Pair.Key,
				OriginalText.Mid(Pair.Value.BeginIndex, Pair.Value.EndIndex - Pair.Value.BeginIndex));
		}

		FName ClueID = NAME_None;
		const bool bHasID = Dispatch::ClueText::TryGetClueID(RunInfo.MetaData, ClueID);
		if (!Owner.IsValid() || !bHasID || !Owner->HasClueDefinition(ClueID))
		{
			const FTextBlockStyle TextStyle = Owner.IsValid()
				? Owner->GetSafeDefaultTextStyle()
				: FTextBlockStyle();
			return FSlateTextRun::Create(RunInfo, InOutModelText, TextStyle, ModelRange);
		}

		if (Owner->IsClueCollected(ClueID))
		{
			return FSlateTextRun::Create(
				RunInfo,
				InOutModelText,
				Owner->BuildCollectedClueStyle(),
				ModelRange);
		}

		return FHiddenClueHyperlinkRun::Create(
			RunInfo,
			InOutModelText,
			Owner->BuildUndiscoveredClueStyle(),
			FSlateHyperlinkRun::FOnClick::CreateSP(this, &FClueTextDecorator::HandleClick),
			ModelRange);
	}

private:
	void HandleClick(const FSlateHyperlinkRun::FMetadata& Metadata) const
	{
		FName ClueID = NAME_None;
		if (Owner.IsValid() && Dispatch::ClueText::TryGetClueID(Metadata, ClueID))
		{
			Owner->CollectClue(ClueID);
		}
	}

	TWeakObjectPtr<UClueRichTextBlock> Owner;
};
}

UClueRichTextBlock::UClueRichTextBlock(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, CollectedClueColor(FLinearColor(0.45f, 0.45f, 0.45f, 1.0f))
	, ClueColor(FLinearColor(0.8f, 0.04f, 0.04f, 1.0f))
{
	ClueUnderlineStyle = FCoreStyle::Get().GetWidgetStyle<FHyperlinkStyle>(TEXT("Hyperlink")).UnderlineStyle;
}

void UClueRichTextBlock::ReleaseSlateResources(const bool bReleaseChildren)
{
	UnbindFromClueSubsystem();
	Super::ReleaseSlateResources(bReleaseChildren);
}

bool UClueRichTextBlock::CollectClue(const FName ClueID)
{
	UClueSubsystem* ClueSubsystem = ResolveClueSubsystem();
	const bool bCollected = CanCollectClue(ClueID)
		&& ClueSubsystem
		&& ClueSubsystem->CollectClue(ClueID);

	OnClueClicked.Broadcast(ClueID, bCollected);
	return bCollected;
}

bool UClueRichTextBlock::IsClueCollected(const FName ClueID) const
{
	const UClueSubsystem* ClueSubsystem = ResolveClueSubsystem();
	return ClueSubsystem && ClueSubsystem->HasClue(ClueID);
}

bool UClueRichTextBlock::HasClueDefinition(const FName ClueID) const
{
	const UClueSubsystem* ClueSubsystem = ResolveClueSubsystem();
	return ClueSubsystem && ClueSubsystem->HasClueDefinition(ClueID);
}

bool UClueRichTextBlock::CanCollectClue(const FName ClueID) const
{
	return !ClueID.IsNone() && HasClueDefinition(ClueID) && !IsClueCollected(ClueID);
}

FHyperlinkStyle UClueRichTextBlock::BuildUndiscoveredClueStyle() const
{
	FButtonStyle InvisibleUnderline;
	InvisibleUnderline
		.SetNormal(FSlateNoResource())
		.SetHovered(FSlateNoResource())
		.SetPressed(FSlateNoResource())
		.SetDisabled(FSlateNoResource());

	const FTextBlockStyle TextStyle = GetSafeDefaultTextStyle();
	FHyperlinkStyle HyperlinkStyle;
	HyperlinkStyle.SetTextStyle(TextStyle);
	HyperlinkStyle.SetUnderlineStyle(InvisibleUnderline);
	HyperlinkStyle.SetPadding(FMargin(0.0f));
	return HyperlinkStyle;
}

FTextBlockStyle UClueRichTextBlock::BuildCollectedClueStyle() const
{
	FTextBlockStyle TextStyle = GetSafeDefaultTextStyle();
	TextStyle.SetColorAndOpacity(CollectedClueColor);
	return TextStyle;
}

FTextBlockStyle UClueRichTextBlock::GetSafeDefaultTextStyle() const
{
	return bOverrideDefaultStyle ? GetDefaultTextStyleOverride() : DefaultTextStyle;
}

TSharedRef<SWidget> UClueRichTextBlock::RebuildWidget()
{
	BindToClueSubsystem();
	return Super::RebuildWidget();
}

void UClueRichTextBlock::CreateDecorators(TArray<TSharedRef<ITextDecorator>>& OutDecorators)
{
	Super::CreateDecorators(OutDecorators);
	OutDecorators.Add(MakeShared<FClueTextDecorator>(this));
}

UClueSubsystem* UClueRichTextBlock::ResolveClueSubsystem() const
{
	if (ClueSubsystemForTesting)
	{
		return ClueSubsystemForTesting;
	}

	const UWorld* World = GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UClueSubsystem>() : nullptr;
}

void UClueRichTextBlock::BindToClueSubsystem()
{
	UClueSubsystem* ClueSubsystem = ResolveClueSubsystem();
	if (BoundClueSubsystem.Get() == ClueSubsystem && ClueCollectedHandle.IsValid())
	{
		return;
	}

	UnbindFromClueSubsystem();
	if (!ClueSubsystem)
	{
		return;
	}

	BoundClueSubsystem = ClueSubsystem;
	ClueCollectedHandle = ClueSubsystem->OnClueCollectedNative.AddUObject(
		this,
		&UClueRichTextBlock::HandleClueCollected);
}

void UClueRichTextBlock::UnbindFromClueSubsystem()
{
	if (UClueSubsystem* ClueSubsystem = BoundClueSubsystem.Get(); ClueSubsystem && ClueCollectedHandle.IsValid())
	{
		ClueSubsystem->OnClueCollectedNative.Remove(ClueCollectedHandle);
	}

	BoundClueSubsystem.Reset();
	ClueCollectedHandle.Reset();
}

void UClueRichTextBlock::HandleClueCollected(const FName ClueID)
{
	RefreshTextLayout();
}

#if WITH_DEV_AUTOMATION_TESTS
void UClueRichTextBlock::SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem)
{
	UnbindFromClueSubsystem();
	ClueSubsystemForTesting = InClueSubsystem;
	BindToClueSubsystem();
}
#endif

#if WITH_EDITOR
const FText UClueRichTextBlock::GetPaletteCategory()
{
	return FText::FromString(TEXT("Dispatch"));
}
#endif
