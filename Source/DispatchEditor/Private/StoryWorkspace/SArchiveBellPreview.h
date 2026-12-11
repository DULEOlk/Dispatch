#pragma once

#include "CoreMinimal.h"
#include "Animation/CurveSequence.h"
#include "Engine/Font.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

namespace ArchiveBoardLayout
{
	enum EItem { Start, Middle, End, Future, Count };
	inline const FVector2D Size(1080, 600);
	inline constexpr double RightClearance = 48;
	inline const TCHAR* const Names[] = {
		TEXT("Card_MainlineStart"), TEXT("Slot_MainlineMiddle"),
		TEXT("Card_MainlineEnd"), TEXT("Slot_FutureDevelopment")
	};

	inline FBox2D DefaultRect(int32 Index)
	{
		// Rectangles measured from the user's approved board placement.
		const FVector2D Origins[] = {{14, 180}, {364, 186}, {665, 176}, {1012, 193}};
		const FVector2D Sizes[] = {{295, 248}, {246, 232}, {304, 248}, {100, 214}};
		return FBox2D(Origins[Index], Origins[Index] + Sizes[Index]);
	}
}

class SVerticalBox;

// All choices belong to this editor preview window.
class SArchiveBellPreview : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SArchiveBellPreview) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&);
	FReply OpenEvent();
	TFunction<void(int32, bool)> UpdateDeskLabels;
	int32 PaintDragOverlay(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, bool) const;
private:
	FReply ChooseMaterialFilter(int32 Index);
    virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override;
    struct FFilterFeedback
    {
        TWeakObjectPtr<class UButton> Button;
        float Hover = 0, Press = 0, Selection = 0;
    };
    TArray<FFilterFeedback> Filters;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseLeave(const FPointerEvent& Event) override;
	enum class EOpenSlot {
		None, Middle, BeforeEvent, AfterEvent, StartQuestion, StartAlert, EventQuestion, EventBelow,
		EndAbove, EndAlert, LegacyWitness, FirstChild
	};
	struct FEntry
	{
		int32 MiddleMaterial = INDEX_NONE;
		TMap<EOpenSlot, int32> ExtraMaterials;
		TArray<FString> Paragraphs;
		bool bSealed = false;
		bool bHasWitness = false;
	};
	TArray<FEntry> Entries;
	TArray<TSharedPtr<struct FSlateDynamicImageBrush>> CardArt;
	TSharedPtr<struct FSlateDynamicImageBrush> CardHoverCornerArt;
	TSharedPtr<struct FSlateDynamicImageBrush> CardConflictArt;
	TSharedPtr<struct FSlateDynamicImageBrush> CardNeedsEvidenceArt;
	TSharedPtr<struct FSlateDynamicImageBrush> ShortArrowArt;
	TSharedPtr<struct FSlateDynamicImageBrush> PreviewArrowArt;
	TSharedPtr<struct FSlateDynamicImageBrush> TimelineArt;
	TSharedPtr<struct FSlateDynamicImageBrush> AddPaperArt;
	TArray<TSharedPtr<struct FSlateDynamicImageBrush>> AddEventArt;
	FButtonStyle AddEventStyle;
	TArray<TWeakPtr<SWidget>> BranchButtons;
	EOpenSlot SelectedExtraCard = EOpenSlot::None;
	TStrongObjectPtr<UFont> CardFont;
	TArray<TWeakObjectPtr<class UButton>> MaterialRows;
	FVector2D PressPosition;
	TWeakPtr<SWidget> PlacedMiddleCard;
	struct FCardFeedback
	{
		TWeakPtr<SWidget> Surface;
		float Press = 0.f;
		float Hover = 0.f;
		float BranchOpacity = 0.f;
	};
	FCardFeedback MainlineCardFeedback[ArchiveBoardLayout::End + 1];
	int32 PressedCard = INDEX_NONE;
	int32 SelectedCard = INDEX_NONE;
	bool bDragPlacedMiddle = false;
	TSharedPtr<struct FSlateDynamicImageBrush> VacancyArt;
	TSharedPtr<struct FSlateDynamicImageBrush> MaterialHoverArt;
	int32 DragMaterial = INDEX_NONE;
	TSharedRef<SWidget> MakeCard(int32 Art, const FString& Title, bool bAnimateLanding = false,
		TAttribute<float> ReviewBlend = {}, TAttribute<float> Reveal = {}) const;
	bool CanPlaceMaterial(int32 Material, FVector2D Position) const;
	void SetMiddlePreviewHovered(bool bHovered);
	float MiddlePreviewBlend() const;
	bool IsDraggingPlacedMiddle() const;
	bool ShowsMiddlePreview() const;
	bool ShowsMiddleTarget() const;
	FBox2D MainlineRect(ArchiveBoardLayout::EItem Item) const;
	double OpeningMainlineGap() const;
	float InlineGapReveal(bool bBeforeMiddle) const;
	FVector2D MiddleCardSize() const;
	double ExpandedMainlineLeft(ArchiveBoardLayout::EItem Item) const;
	double BoardScale() const;
	void SetBoardZoom(double Scale);
	void ResetBoardZoom();
	FVector2D BoardTranslation() const;
	double ExpandedBoardScale = 1.;
	FCurveSequence SlotOpening{0.f, .28f, ECurveEaseFunction::CubicInOut};
	FCurveSequence MiddleSlotReveal{0.f, .28f, ECurveEaseFunction::QuadOut};
	FCurveSequence Expansion{ .18f, .30f, ECurveEaseFunction::CubicInOut};
	static constexpr float PreviewFadeInDuration = .28f;
	static constexpr float PreviewFadeOutDuration = .28f;
	FCurveSequence PreviewFadeIn{0.f, PreviewFadeInDuration};
	FCurveSequence PreviewFadeOut{0.f, PreviewFadeOutDuration};
	static constexpr float MiddleLandingDuration = .18f;
	FCurveSequence MiddleLanding{0.f, MiddleLandingDuration, ECurveEaseFunction::QuadOut};
	float LandingStartOpacity = 0.f;
	bool bMiddleDropHovered = false;
	int32 MiddlePreviewMaterial = INDEX_NONE;
	EOpenSlot OpenSlot = EOpenSlot::None;
	EOpenSlot HoveredExtraSlot = EOpenSlot::None;
	EOpenSlot LandingExtraSlot = EOpenSlot::None;
	TMap<EOpenSlot, TFunction<FBox2D()>> ExtraDropRects;
	TMap<EOpenSlot, TFunction<FBox2D()>> BranchCandidates;
	TArray<TFunction<FBox2D()>> OccupiedCardRects;
	bool CanOpenBranch(const FBox2D& Parent, const FBox2D& Target, FVector2D From, FVector2D To, bool bStraight) const;
	FCurveSequence ExtraCardLanding{0.f, .18f, ECurveEaseFunction::QuadOut};
	EOpenSlot DropSlotAt(int32 Material, FVector2D Position) const;
	FBox2D DropRect(EOpenSlot Slot) const;
	FCurveSequence ExtraSlotReveal{0.f, .18f, ECurveEaseFunction::QuadOut};
	FCurveSequence ExtraSlotLayout{0.f, .28f, ECurveEaseFunction::CubicInOut};
	// X and Y hold the widths added to the two mainline gaps. Z is the fit factor.
	FVector ExtraLayoutFrom{0., 0., 1.};
	FVector ExtraLayoutTo{0., 0., 1.};
	FVector ExtraLayout() const;
	void AnimateExtraLayout(EOpenSlot Slot);
	FReply SetOpenSlot(EOpenSlot Slot);
	FBox2D WitnessSlot() const;
	bool PlaceMaterial(int32 Material, FVector2D Position);
	friend class FStoryBellDraftTest;
	int32 SelectedMaterialFilter = 0;
	int32 Day = 0;
	TSharedPtr<SVerticalBox> Page;
	void BeginPage(const FString& Title);
	void Text(const FString& Value, int32 Size = 24);
	void Button(const FString& Label, TFunction<void()> Click);
	void Dates();
	void Board();
	void RefreshCards();
	FVector2D ViewportToBoard(FVector2D Position) const;
	FBox2D MainlineRects[ArchiveBoardLayout::Count];
	TSharedPtr<class SCanvas> Cards;
	TSharedPtr<SWidget> BoardViewport;
	FVector2D PanOffset = FVector2D::ZeroVector;
	TOptional<double> ManualBoardScale;
	void Book();
};

