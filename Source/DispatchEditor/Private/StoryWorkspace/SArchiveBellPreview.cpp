#include "StoryWorkspace/SArchiveBellPreview.h"
#include "Blueprint/UserWidget.h"
#include "Components/NativeWidgetHost.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/CanvasPanel.h"
#include "Components/Button.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SOverlay.h"
#include "Misc/Paths.h"
#include "Input/DragAndDrop.h"
#include "Types/PaintArgs.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
constexpr float MiddlePreviewOpacity = .42f;
constexpr double OpeningEndpointScale = .85;
constexpr double OpenedBoardScale = .90;
constexpr double MinimumBoardZoom = .25;
constexpr double MaximumBoardZoom = 1.60;
constexpr int32 BoardZoomLevels = 7;
constexpr double BoardZoomStep = (MaximumBoardZoom - MinimumBoardZoom) / (BoardZoomLevels - 1);

int32 BoardZoomLevel(double Scale)
{
	return FMath::Clamp(FMath::RoundToInt((Scale - MinimumBoardZoom) / BoardZoomStep), 0, BoardZoomLevels - 1);
}

double BoardZoomAtLevel(int32 Level)
{
	return MinimumBoardZoom + FMath::Clamp(Level, 0, BoardZoomLevels - 1) * BoardZoomStep;
}
constexpr double OpenedSideReach = 24.;
constexpr double OpeningOffsets[] = {55., 0., -55., -12.};
constexpr double MainlinePlusDiameter = 58.;
constexpr double BranchSlotRise = 145.;
constexpr double BranchSlotAdvance = 154.;
constexpr double BranchSlotWidth = 208.;
constexpr double BranchSlotHeight = 156.;
constexpr double WitnessQuestionDiameter = 56.;
constexpr bool bShowWitnessEntry = false;
constexpr int32 BellWitnessMaterial = 0;

bool CardHasRedMark(ArchiveBoardLayout::EItem Item, bool bHasEvent)
{
	return Item == ArchiveBoardLayout::Start || (Item == ArchiveBoardLayout::End && !bHasEvent);
}

class FBellMaterialDrag : public FGameDragDropOperation
{
public:
	DRAG_DROP_OPERATOR_TYPE(FBellMaterialDrag, FGameDragDropOperation)

	static TSharedRef<FBellMaterialDrag> Begin(int32 Material, const void* Board, FVector2D CursorPosition, FVector2D Press, UButton* Row, TSharedPtr<FSlateDynamicImageBrush> Vacancy)
	{
		auto Operation = MakeShared<FBellMaterialDrag>();
		Operation->Material = Material;
		Operation->Row = Row;
		Operation->Press = Press;
		Operation->Vacancy = MoveTemp(Vacancy);
		Operation->Paper = Row->GetStyle().Normal;
		const FGeometry Geometry = Row->TakeWidget()->GetCachedGeometry();
		const FVector2D Size = Geometry.GetAbsoluteSize();
		Operation->Distance = FMath::Max(12., Size.X * .32);
		const auto Source = Row->TakeWidget();
		Operation->SourceGeometry = Source->GetPaintSpaceGeometry();
		Operation->SourceCull = Source->GetPersistentState().CullingBounds;
		Operation->GrabPoint = Geometry.AbsoluteToLocal(Press);
		Operation->ScreenToRow = Inverse(Geometry.GetAccumulatedRenderTransform());
		Operation->SourceStyle = Source->GetPersistentState().WidgetStyle;
		Operation->SourceVisibility = Source->GetVisibility();
		Source->SetVisibility(EVisibility::Hidden); // Reserve its place in the scrolling list.
		Operation->Board = Board;
		Operation->UpdatePointer(CursorPosition);
		Operation->Construct();
		return Operation;
	}

	virtual TSharedPtr<SWidget> GetDefaultDecorator() const override { return nullptr; }

	virtual void OnDragged(const FDragDropEvent& Event) override
	{
		UpdatePointer(Event.GetScreenSpacePosition());
	}

	virtual void OnDrop(bool bHandled, const FPointerEvent& Event) override
	{
		RestoreRow(Event);
		FGameDragDropOperation::OnDrop(bHandled, Event);
	}

	virtual ~FBellMaterialDrag() override { RestoreRow(FPointerEvent()); }

	bool CanPreviewAt(FVector2D Screen) const { return bDetached || Screen.X - Press.X >= Distance; }
	bool bDetached = false;
	int32 Material = INDEX_NONE;
	const void* Board = nullptr;
	int32 PaintStrip(const FPaintArgs& Args, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, bool Enabled) const
	{
		if (!Row.IsValid()) return Layer;

		const FVector2f Size(SourceGeometry.GetLocalSize());
		const float Lift = Pull * (2.f - Pull);
		const FVector2f TetherOffset(Size.X * .128f * Pull, -Size.Y * .12f * Lift);
		const FQuat2D TetherTilt(FMath::DegreesToRadians(-2.f * Lift));
		FVector2f Pivot(0.f, .5f);
		FVector2f Offset = TetherOffset;
		FQuat2D Tilt = TetherTilt;
		if (bDetached)
		{
			if (Vacancy)
			{
				Out.PushClip(FSlateClippingZone(SourceCull));
				const FVector2D Available = FVector2D(Size) - FVector2D(2.);
				const FVector2D ImageSize(Vacancy->ImageSize);
				const FVector2D Fit = Available / ImageSize;
				const FVector2D VacancySize = ImageSize * FMath::Max(0., FMath::Min(Fit.X, Fit.Y));
				const FVector2D Position = (FVector2D(Size) - VacancySize) * .5;
				FSlateDrawElement::MakeBox(Out, ++Layer,
					SourceGeometry.ToPaintGeometry(VacancySize, FSlateLayoutTransform(Position)), Vacancy.Get());
				Out.PopClip();
			}

			// Ease from the tethered pose into a level strip anchored at the original grab point.
			const float Progress = FMath::Clamp(float((Args.GetCurrentTime() - DetachedAt) / .12), 0.f, 1.f);
			const float Remaining = FMath::Square(1.f - Progress);
			const FVector2f GrabDisplacement = TetherTilt.TransformPoint(GrabPoint - Pivot * Size) - (GrabPoint - Pivot * Size);
			Offset = PointerOffset + (TetherOffset + GrabDisplacement - DetachOffset) * Remaining;
			Pivot = GrabPoint / Size;
			Tilt = FQuat2D(FMath::DegreesToRadians(-2.f * Remaining));
		}

		auto GeometryAt = [&](FVector2f Position)
		{
			return SourceGeometry.MakeChild(Size, FSlateLayoutTransform(), FSlateRenderTransform(Tilt, Position), Pivot);
		};
		const FVector2f ShadowOffset(Size.Y * .07f * Lift, Size.Y * .14f * Lift);
		FSlateDrawElement::MakeBox(Out, ++Layer, GeometryAt(Offset + ShadowOffset).ToPaintGeometry(),
			&Paper, ESlateDrawEffect::None, FLinearColor(.035f,.018f,.009f,.34f * Lift));
		return Row->TakeWidget()->Paint(Args, GeometryAt(Offset), Cull, Out, Layer + 1, SourceStyle, Enabled);
	}
private:
	void UpdatePointer(FVector2D CursorPosition)
	{
		const FVector2D Travel = CursorPosition - Press;
		PointerOffset = TransformVector(ScreenToRow, FVector2f(Travel));
		if (!bDetached)
		{
			Pull = FMath::Clamp(Travel.X / Distance, 0., 1.);
			if (Pull < 1.) return;
			bDetached = true;
			DetachedAt = FSlateApplication::Get().GetCurrentTime();
			DetachOffset = PointerOffset * float(Distance / Travel.X);
		}
	}

	void RestoreRow(const FPointerEvent& Event)
	{
		if (Row.IsValid())
		{
			const auto Source = Row->TakeWidget();
			// A drag can leave the row without a normal mouse-leave event.
			if (Source->IsHovered()) Source->OnMouseLeave(Event);
			Source->SetVisibility(SourceVisibility);
			Row.Reset();
		}
	}
	TWeakObjectPtr<UButton> Row;
	FVector2D Press;
	FGeometry SourceGeometry;
	FSlateRect SourceCull;
	FSlateRenderTransform ScreenToRow;
	FVector2f GrabPoint;
	FVector2f PointerOffset;
	FVector2f DetachOffset;
	double DetachedAt = 0.;
	FWidgetStyle SourceStyle;
	EVisibility SourceVisibility = EVisibility::Visible;
	float Pull = 0.f;
	double Distance = 1;
	FSlateBrush Paper;
	TSharedPtr<FSlateDynamicImageBrush> Vacancy;
};

struct FBellMaterial
{
	const TCHAR* Id;
	const TCHAR* Title;
	int32 Art;
};

const FBellMaterial Materials[] = {
	{TEXT("BellWitness"), TEXT("商人在后巷\n听见两声钟响"), 2},
	{TEXT("PullRope"), TEXT("钟绳被牵动"), 1},
	{TEXT("BellRings"), TEXT("发出两声钟响"), 1},
	{TEXT("GoToTower"), TEXT("守夜人前往钟楼"), 1},
	{TEXT("NorthWind"), TEXT("北风"), 0},
	{TEXT("BellTower"), TEXT("钟楼"), 0},
	{TEXT("OpenWindow"), TEXT("钟楼窗户\n没有关闭"), 2},
	{TEXT("RopeWear"), TEXT("钟绳上有\n新近的磨痕"), 2},
};
const FVector2D& BoardSize = ArchiveBoardLayout::Size;
const FVector2D CardSizes[] = {{264,169}, {298,186}, {258,234}};

class SBellZoomSlider : public SSlider
{
public:
	int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& WidgetStyle, bool) const override
	{
		const FVector2f Size(Geometry.GetLocalSize());
		const float Inset = GetThumbImage()->ImageSize.X * .5f;
		const float X = FMath::Lerp(Inset, Size.X - Inset, FMath::Clamp(GetNormalizedValue(), 0.f, 1.f));
		const FVector2f Center(X, Size.Y * .5f);
		const auto DrawDiamond = [&](float Radius, FColor Color, int32 DiamondLayer) {
			const FVector2f Extent(Radius / FMath::Sqrt(2.f));
			FSlateDrawElement::MakeRotatedBox(Out, DiamondLayer,
				Geometry.ToPaintGeometry(Extent * 2.f, FSlateLayoutTransform(Center - Extent)),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, UE_PI * .25f,
				TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement,
				FLinearColor::FromSRGBColor(Color) * WidgetStyle.GetColorAndOpacityTint());
		};
		DrawDiamond(7.f, FColor(243, 193, 127), Layer);
		DrawDiamond(4.9f, FColor(186, 125, 66), Layer + 1);
		return Layer + 1;
	}
};

FBox2D FitCard(const FBox2D& Bounds, int32 Art)
{
	const FVector2D Fit = Bounds.GetSize() / CardSizes[Art];
	const FVector2D Half = CardSizes[Art] * (.5 * FMath::Min(Fit.X, Fit.Y));
	return FBox2D(Bounds.GetCenter() - Half, Bounds.GetCenter() + Half);
}

class SBoardDashedFrame : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBoardDashedFrame) : _Highlighted(false), _Available(false), _Opacity(1.f) {}
		SLATE_ATTRIBUTE(bool, Highlighted)
		SLATE_ATTRIBUTE(bool, Available)
		SLATE_ATTRIBUTE(float, Opacity)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Highlighted = Args._Highlighted;
		Available = Args._Available;
		Opacity = Args._Opacity;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FVector2f Size(Geometry.GetLocalSize());
		constexpr float Inset = 2.f;
		const float Radius = FMath::Min(19.f, FMath::Min(Size.X, Size.Y) * .5f - Inset);
		if (Radius < 1.f)
			return Layer;

		// Build one closed path so the dash pattern runs through the turns.
		const float Corner = Inset + Radius;
		const FVector2f Centers[] = {{Size.X - Corner, Corner}, Size - FVector2f(Corner),
			{Corner, Size.Y - Corner}, FVector2f(Corner)};
		TArray<FVector2f, TInlineAllocator<40>> Path;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Centers); ++Index)
		{
			for (int32 Step = 0; Step <= 8; ++Step)
			{
				const float Angle = (Index - 1 + Step / 8.f) * (PI * .5f);
				Path.Add(Centers[Index] + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
		}
		const FVector2f FirstPoint = Path[0];
		Path.Add(FirstPoint);

		TArray<float, TInlineAllocator<40>> Distances;
		Distances.Add(0.f);
		for (int32 Index = 1; Index < Path.Num(); ++Index)
			Distances.Add(Distances.Last() + (Path[Index] - Path[Index - 1]).Size());

		constexpr float DashLength = 10.f;
		constexpr float GapLength = 6.f;
		const float Perimeter = Distances.Last();
		const int32 DashCount = FMath::Max(1, FMath::RoundToInt(Perimeter / (DashLength + GapLength)));
		const float Pitch = Perimeter / DashCount;

		const bool bHighlighted = Highlighted.Get();
		const FLinearColor IdleCopper(.59f, .25f, .065f);
		const FLinearColor ActiveCopper(.95f, .55f, .18f);
		const FLinearColor AvailableCopper = FMath::Lerp(IdleCopper, ActiveCopper, .55f);
		auto Copper = (bHighlighted ? ActiveCopper : Available.Get() ? AvailableCopper : IdleCopper) * Style.GetColorAndOpacityTint();
		Copper.A *= Opacity.Get();
		int32 Segment = 0;
		auto PointAt = [&](float Distance)
		{
			const float Alpha = (Distance - Distances[Segment]) / (Distances[Segment + 1] - Distances[Segment]);
			return FMath::Lerp(Path[Segment], Path[Segment + 1], Alpha);
		};
		for (int32 Index = 0; Index < DashCount; ++Index)
		{
			const float Length = FMath::Min(DashLength, Pitch * .8f);
			const float Start = Index * Pitch + (Pitch - Length) * .5f;
			const float End = Start + Length;
			while (Distances[Segment + 1] <= Start)
				++Segment;

			TArray<FVector2f> Points{PointAt(Start)};
			while (Distances[Segment + 1] < End)
				Points.Add(Path[++Segment]);

			Points.Add(PointAt(End));
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points,
				ESlateDrawEffect::None, Copper, true, bHighlighted ? 2.6f : Available.Get() ? 2.1f : 1.7f);
		}
		return Layer;
	}

private:
	TAttribute<bool> Highlighted;
	TAttribute<bool> Available;
	TAttribute<float> Opacity;
};

// Match the shaft to the dominant copper in the short-arrow artwork.
const FLinearColor ArrowCopper = FLinearColor::FromSRGBColor(FColor(201, 124, 63));
const FLinearColor ShortArrowTint = FLinearColor::FromSRGBColor(FColor(201, 127, 65))
	/ FLinearColor::FromSRGBColor(FColor(208, 129, 66));
const FLinearColor PreviewArrowCopper = FLinearColor::FromSRGBColor(FColor(209, 133, 70));

constexpr float BoardDashLength = 15.f;
constexpr float BoardDashGap = 8.f;
constexpr float BoardDashThickness = 2.2f;
constexpr float BoardArrowHeadScale = 1.65f;
const FVector2f BoardArrowHeadSize(15.f * BoardArrowHeadScale, 16.f * BoardArrowHeadScale);
constexpr float BoardArrowTipClearance = 2.f;
constexpr float BoardArrowShaftInset = 8.f * BoardArrowHeadScale;

class SBoardArrowShaft : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBoardArrowShaft) : _Vertical(false), _Opacity(1.f) {}
		SLATE_ARGUMENT(bool, Vertical)
		SLATE_ATTRIBUTE(float, Opacity)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args)
	{
		bVertical = Args._Vertical;
		Opacity = Args._Opacity;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const float Alpha = Opacity.Get();
		if (Alpha <= 0.f)
			return Layer;

		const FVector2f Size(Geometry.GetLocalSize());
		const float Length = bVertical ? Size.Y : Size.X;
		const float Center = (bVertical ? Size.X : Size.Y) * .5f;
		const auto Point = [this, Center](float Distance) {
			return bVertical ? FVector2f(Center, Distance) : FVector2f(Distance, Center);
		};
		FLinearColor Copper = ArrowCopper * Style.GetColorAndOpacityTint();
		Copper.A *= Alpha;
		for (float End = Length - 2.f; End >= BoardDashLength; End -= BoardDashLength + BoardDashGap)
		{
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(),
				TArray<FVector2f>{Point(End - BoardDashLength), Point(End)}, ESlateDrawEffect::None, Copper, true, BoardDashThickness);
		}
		return Layer;
	}

private:
	bool bVertical = false;
	TAttribute<float> Opacity;
};

class SBellWitnessBranch : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBellWitnessBranch)
		: _DrawRing(true), _FlipY(false), _ArrowBrush(nullptr), _Opacity(1.f) {}
		SLATE_ARGUMENT(bool, DrawRing)
		SLATE_ARGUMENT(bool, FlipY)
		SLATE_ARGUMENT(const FSlateBrush*, ArrowBrush)
		SLATE_ATTRIBUTE(float, Opacity)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		bDrawRing = Args._DrawRing;
		bFlipY = Args._FlipY;
		ArrowBrush = Args._ArrowBrush;
		Opacity = Args._Opacity;
		SetVisibility(EVisibility::HitTestInvisible);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FVector2f Size(Geometry.GetLocalSize());
		const float Radius = bDrawRing ? float(WitnessQuestionDiameter * .5) : 0.f;
		const FVector2f Center(Size.X - Radius, Radius);
		FLinearColor Tint = ArrowCopper * Style.GetColorAndOpacityTint();
		Tint.A *= Opacity.Get();
		const auto OrientPoint = [this, Size](FVector2f Point) {
			return FVector2f(Point.X, bFlipY ? Size.Y - Point.Y : Point.Y);
		};
		auto DrawDash = [&](TArray<FVector2f>& Points)
		{
			for (FVector2f& Point : Points)
			{
				Point = OrientPoint(Point);
			}
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points,
				ESlateDrawEffect::None, Tint, true, BoardDashThickness);
		};
		const FVector2f CurveEnd = Center + FVector2f(-Radius * .94f, Radius * .34f);
		const FVector2f Start(2.f, Size.Y);
		const FVector2f Control(Start.X, CurveEnd.Y + 12.f);
		const FVector2f Span = CurveEnd - Start;
		const FVector2f FirstControl = ArrowBrush
			? Start + FVector2f(-.10f * Span.X, .55f * Span.Y) : FMath::Lerp(Start, Control, 2.f / 3.f);
		const FVector2f SecondControl = ArrowBrush
			? Start + FVector2f(.64f * Span.X, .81f * Span.Y) : FMath::Lerp(CurveEnd, Control, 2.f / 3.f);
		constexpr int32 SampleCount = 32;
		FVector2f Curve[SampleCount + 1];
		float Distance[SampleCount + 1] = {};
		Curve[0] = Start;
		for (int32 Step = 1; Step <= SampleCount; ++Step)
		{
			const float Alpha = float(Step) / SampleCount;
			const FVector2f A = FMath::Lerp(Start, FirstControl, Alpha);
			const FVector2f B = FMath::Lerp(FirstControl, SecondControl, Alpha);
			const FVector2f C = FMath::Lerp(SecondControl, CurveEnd, Alpha);
			Curve[Step] = FMath::Lerp(FMath::Lerp(A, B, Alpha), FMath::Lerp(B, C, Alpha), Alpha);
			Distance[Step] = Distance[Step - 1] + (Curve[Step] - Curve[Step - 1]).Size();
		}
		int32 Segment = 1;
		const auto AlongCurve = [&](float At) {
			while (Segment < SampleCount && Distance[Segment] < At)
				++Segment;
			const float Alpha = (At - Distance[Segment - 1]) / (Distance[Segment] - Distance[Segment - 1]);
			return FMath::Lerp(Curve[Segment - 1], Curve[Segment], Alpha);
		};
		const float Length = Distance[SampleCount] - (ArrowBrush ? BoardArrowTipClearance + BoardArrowShaftInset : 0.f);
		const int32 DashCount = FMath::FloorToInt((Length + BoardDashGap) / (BoardDashLength + BoardDashGap));
		const float Margin = (Length - DashCount * (BoardDashLength + BoardDashGap) + BoardDashGap) * .5f;
		for (int32 Dash = 0; Dash < DashCount; ++Dash)
		{
			const float From = Margin + Dash * (BoardDashLength + BoardDashGap);
			TArray<FVector2f> Points{AlongCurve(From), AlongCurve(From + BoardDashLength * .5f),
				AlongCurve(From + BoardDashLength)};
			DrawDash(Points);
		}
		if (ArrowBrush)
		{
			const FVector2f EndPoint = OrientPoint(CurveEnd);
			const FVector2f Direction = (EndPoint - OrientPoint(SecondControl)).GetSafeNormal();
			const FVector2f HalfSize = BoardArrowHeadSize * .5f;
			const FVector2f HeadCenter = EndPoint - Direction * (HalfSize.X + BoardArrowTipClearance);
			FLinearColor HeadTint = ShortArrowTint * Style.GetColorAndOpacityTint();
			HeadTint.A *= Opacity.Get();
			FSlateDrawElement::MakeRotatedBox(Out, Layer + 1,
				Geometry.ToPaintGeometry(BoardArrowHeadSize, FSlateLayoutTransform(HeadCenter - HalfSize)),
				ArrowBrush, ESlateDrawEffect::None, FMath::Atan2(Direction.Y, Direction.X), TOptional<FVector2f>(),
				FSlateDrawElement::RelativeToElement, HeadTint);
			return Layer + 1;
		}
		if (bDrawRing)
		{
			for (int32 Dash = 0; Dash < 10; ++Dash)
			{
				TArray<FVector2f> Points;
				for (int32 Step = 0; Step <= 4; ++Step)
				{
					const float Angle = float(2. * UE_PI * (Dash + .17 * Step) / 10.);
					Points.Add(Center + (Radius - 2.f) * FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)));
				}
				DrawDash(Points);
			}
		}
		return Layer;
	}

private:
	bool bDrawRing = true;
	bool bFlipY = false;
	const FSlateBrush* ArrowBrush = nullptr;
	TAttribute<float> Opacity;
};

class SBellSelectionCorners : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBellSelectionCorners) : _Brush(nullptr), _Opacity(0.f) {}
		SLATE_ARGUMENT(const FSlateBrush*, Brush)
		SLATE_ATTRIBUTE(float, Opacity)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Brush = Args._Brush;
		Opacity = Args._Opacity;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const float Alpha = Opacity.Get();
		if (!Brush || Alpha <= 0.f)
			return Layer;

		const FVector2f Size(Geometry.GetLocalSize());
		constexpr float Gap = 19.f;
		constexpr float Edge = 52.f;
		const float Right = Size.X + Gap - Edge;
		const float Bottom = Size.Y + Gap - Edge;
		const FVector2f Positions[] = {{-Gap, -Gap}, {Right, -Gap}, {Right, Bottom}, {-Gap, Bottom}};
		for (int32 Corner = 0; Corner < UE_ARRAY_COUNT(Positions); ++Corner)
		{
			FSlateDrawElement::MakeRotatedBox(Out, Layer,
				Geometry.ToPaintGeometry(FVector2f(Edge, Edge), FSlateLayoutTransform(Positions[Corner])),
				Brush, ESlateDrawEffect::None, UE_HALF_PI * Corner, TOptional<FVector2f>(),
				FSlateDrawElement::RelativeToElement, FLinearColor(1, 1, 1, Alpha));
		}
		return Layer;
	}

private:
	const FSlateBrush* Brush = nullptr;
	TAttribute<float> Opacity;
};

class FBellPlacedCardDrag : public FGameDragDropOperation
{
public:
	DRAG_DROP_OPERATOR_TYPE(FBellPlacedCardDrag, FGameDragDropOperation)

	FBellPlacedCardDrag(const void* InBoard, const TSharedRef<SWidget>& InCard, FVector2D InPress,
		FVector2D InPointer, TFunction<void(FVector2D)> InRelease)
		: Board(InBoard), Card(InCard), Geometry(Card->GetPaintSpaceGeometry()),
		  Press(InPress), Pointer(InPointer), Release(MoveTemp(InRelease))
	{
		Construct();
	}

	virtual void OnDragged(const FDragDropEvent& Event) override { Pointer = Event.GetScreenSpacePosition(); }

	virtual void OnDrop(bool bHandled, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
			Release(Event.GetScreenSpacePosition());
		FGameDragDropOperation::OnDrop(bHandled, Event);
	}

	int32 Paint(const FPaintArgs& Args, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, bool Enabled) const
	{
		FGeometry DragGeometry = Geometry;
		DragGeometry.AppendTransform(FSlateLayoutTransform(Pointer - Press));
		return Card->Paint(Args, DragGeometry, Cull, Out, Layer + 1, FWidgetStyle(), Enabled);
	}

	const void* Board;

private:
	TSharedRef<SWidget> Card;
	FGeometry Geometry;
	FVector2D Press;
	FVector2D Pointer;
	TFunction<void(FVector2D)> Release;
};

class SBellBoardViewport : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBellBoardViewport) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(TFunction<void(FVector2D)>, Pan)
		SLATE_ARGUMENT(TFunction<bool(const FBellMaterialDrag&, FVector2D)>, Drop)
		SLATE_ARGUMENT(TFunction<bool(const FBellMaterialDrag*, FVector2D)>, PreviewDrop)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Pan = Args._Pan;
		Drop = Args._Drop;
		PreviewDrop = Args._PreviewDrop;
		SetClipping(EWidgetClipping::ClipToBounds);
		ChildSlot[Args._Content.Widget];
	}
	virtual FReply OnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() == EKeys::RightMouseButton && !Event.IsMouseButtonDown(EKeys::LeftMouseButton))
			return FReply::Handled().CaptureMouse(AsShared());
		return FReply::Unhandled();
	}
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (!HasMouseCapture()) return FReply::Unhandled();
		Pan(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) -
			Geometry.AbsoluteToLocal(Event.GetLastScreenSpacePosition()));
		return FReply::Handled();
	}
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event) override
	{
		if (HasMouseCapture() && Event.GetEffectingButton() == EKeys::RightMouseButton)
			return FReply::Handled().ReleaseMouseCapture();
		return FReply::Unhandled();
	}
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) override
	{
		return FReply::Handled();
	}
	virtual FReply OnDragOver(const FGeometry& Geometry, const FDragDropEvent& Event) override
	{
		const auto Operation = Event.GetOperationAs<FBellMaterialDrag>();
		const FVector2D Screen = Event.GetScreenSpacePosition();
		const bool bCanDrop = PreviewDrop(Operation && Operation->CanPreviewAt(Screen) ? Operation.Get() : nullptr,
			Geometry.AbsoluteToLocal(Screen));
		Invalidate(EInvalidateWidgetReason::Paint);
		return bCanDrop ? FReply::Handled() : FReply::Unhandled();
	}
	virtual void OnDragLeave(const FDragDropEvent&) override
	{
		PreviewDrop(nullptr, FVector2D::ZeroVector);
		Invalidate(EInvalidateWidgetReason::Paint);
	}
	virtual FReply OnDrop(const FGeometry& Geometry, const FDragDropEvent& Event) override
	{
		const auto Operation = Event.GetOperationAs<FBellMaterialDrag>();
		const FVector2D Screen = Event.GetScreenSpacePosition();
		PreviewDrop(nullptr, FVector2D::ZeroVector);
		Invalidate(EInvalidateWidgetReason::Paint);
		if (Operation && Geometry.IsUnderLocation(Screen) && Drop(*Operation, Geometry.AbsoluteToLocal(Screen)))
			return FReply::Handled();
		return FReply::Unhandled();
	}
private:
	TFunction<void(FVector2D)> Pan;
	TFunction<bool(const FBellMaterialDrag&, FVector2D)> Drop;
	TFunction<bool(const FBellMaterialDrag*, FVector2D)> PreviewDrop;
};

}

int32 SArchiveBellPreview::PaintDragOverlay(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Out, int32 Layer, bool Enabled) const
{
	auto Drag = FSlateApplication::Get().GetDragDroppingContent();
	if (Drag && Drag->IsOfType<FBellPlacedCardDrag>())
	{
		const auto CardDrag = StaticCastSharedPtr<FBellPlacedCardDrag>(Drag);
		if (CardDrag->Board == this)
			return CardDrag->Paint(Args.WithNewParent(this), Cull, Out, Layer, Enabled);
	}
	if (Drag && Drag->IsOfType<FBellMaterialDrag>())
	{
		const auto Material = StaticCastSharedPtr<FBellMaterialDrag>(Drag);
		if (Material->Board == this)
		{
			const EOpenSlot Target = HoveredExtraSlot != EOpenSlot::None ? HoveredExtraSlot
				: OpenSlot != EOpenSlot::None ? OpenSlot : EOpenSlot::Middle;
			const FBox2D Slot = DropRect(Target);
			if (Cards && BoardViewport && Slot.bIsValid && CanPlaceMaterial(Material->Material, Slot.GetCenter()))
			{
				const auto& CanvasGeometry = Cards->GetPaintSpaceGeometry();
				const auto& ViewportGeometry = BoardViewport->GetPaintSpaceGeometry();
				const FVector2D Size = Geometry.GetLocalSize();
				const FVector2D ViewMin = Geometry.AbsoluteToLocal(ViewportGeometry.LocalToAbsolute(FVector2D::ZeroVector));
				const FVector2D ViewMax = Geometry.AbsoluteToLocal(ViewportGeometry.LocalToAbsolute(ViewportGeometry.GetLocalSize()));
				const FVector2D SlotMin = Geometry.AbsoluteToLocal(CanvasGeometry.LocalToAbsolute(Slot.Min));
				const FVector2D SlotMax = Geometry.AbsoluteToLocal(CanvasGeometry.LocalToAbsolute(Slot.Max));
				const FVector2D Min = SlotMin.ComponentMax(ViewMin).ComponentMax(FVector2D::ZeroVector);
				const FVector2D Max = SlotMax.ComponentMin(ViewMax).ComponentMin(Size);
				++Layer;
				auto Dim = [&](FVector2D From, FVector2D To)
				{
					if (To.X > From.X && To.Y > From.Y)
						FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(To - From, FSlateLayoutTransform(From)),
							FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0, 0, 0, .31f));
				};
				if (Max.X > Min.X && Max.Y > Min.Y)
				{
					Dim(FVector2D::ZeroVector, FVector2D(Size.X, Min.Y));
					Dim(FVector2D(0, Max.Y), Size);
					Dim(FVector2D(0, Min.Y), FVector2D(Min.X, Max.Y));
					Dim(FVector2D(Max.X, Min.Y), FVector2D(Size.X, Max.Y));
				}
				else
				{
					Dim(FVector2D::ZeroVector, Size);
				}
			}
			return Material->PaintStrip(Args.WithNewParent(this), Cull, Out, Layer, Enabled);
		}
	}
	return Layer;
}

void SArchiveBellPreview::Construct(const FArguments&)
{
	CardFont.Reset(LoadObject<UFont>(nullptr, TEXT("/Game/Text/ZiXinFangAnHeiGeTeTi-2_Font.ZiXinFangAnHeiGeTeTi-2_Font")));
	for (const TCHAR* Filename : { TEXT("BoardObjectSmooth.png"), TEXT("BoardEventSmooth.png"), TEXT("BoardFactEndpointCopper.png") })
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Editor/Slate/ArchiveCompilation") / Filename);
		CardArt.Add(MakeShared<FSlateDynamicImageBrush>(FName(*Path), FVector2D(256)));
	}
	auto MakeBoardImageBrush = [](const TCHAR* Filename, FVector2D DisplaySize)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(
			FPaths::ProjectContentDir() / TEXT("Editor/Slate/ArchiveCompilation") / Filename);
		return MakeShared<FSlateDynamicImageBrush>(FName(*Path), DisplaySize);
	};
	CardHoverCornerArt = MakeBoardImageBrush(TEXT("BoardCardHoverCorner.png"), FVector2D(52, 52));
	CardConflictArt = MakeBoardImageBrush(TEXT("BoardStatusConflict.png"), FVector2D(58, 58));
	CardNeedsEvidenceArt = MakeBoardImageBrush(TEXT("BoardStatusNeedsEvidence.png"), FVector2D(58, 58));
	ShortArrowArt = MakeBoardImageBrush(TEXT("copper-arrow-short.png"), FVector2D(26, 26));
	PreviewArrowArt = MakeBoardImageBrush(TEXT("copper-arrow-preview.png"), FVector2D(36, 26.4));
	TimelineArt = MakeBoardImageBrush(TEXT("timeline-engraved-decorated-ui.png"), FVector2D(770, 770.0 * 172 / 2548));
	MaterialHoverArt = MakeBoardImageBrush(TEXT("material-hover-box.png"), FVector2D(220, 58));
	// Slate bases box margins on the texture dimensions. The UI-sized texture
	// keeps the eight-pixel corners and edges the same on both row heights.
	MaterialHoverArt->DrawAs = ESlateBrushDrawType::Box;
	MaterialHoverArt->Margin = FMargin(8.f / 220.f, 8.f / 58.f);
	VacancyArt = MakeBoardImageBrush(TEXT("material-vacancy-row.png"), FVector2D(1120, 297));
	AddPaperArt = MakeBoardImageBrush(TEXT("copper-paper-add.png"), FVector2D(72, 72));
	for (const TCHAR* Name : {TEXT("BoardAddEventNormal.png"), TEXT("BoardAddEventHovered.png"), TEXT("BoardAddEventPressed.png")})
		AddEventArt.Add(MakeBoardImageBrush(Name, FVector2D(58, 58)));
	AddEventStyle.SetNormal(*AddEventArt[0]).SetHovered(*AddEventArt[1]).SetPressed(*AddEventArt[2])
		.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
	Entries.AddDefaulted();
}

FReply SArchiveBellPreview::OpenEvent()
{
	if (Entries.Num() > 1) Dates();
	else if (Entries[0].bSealed) Book();
	else Board();
	return FReply::Handled();
}

void SArchiveBellPreview::BeginPage(const FString& Title)
{
	MaterialRows.Reset();
	for (auto& Feedback : MainlineCardFeedback)
		Feedback.Surface.Reset();
	PlacedMiddleCard.Reset();
	if (UpdateDeskLabels) UpdateDeskLabels(Entries.Num(), Entries.Last().bSealed);
	ChildSlot.Padding(32)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Page, SVerticalBox)]];
	Text(Title, 34);
}

void SArchiveBellPreview::Text(const FString& Value, int32 Size)
{
	Page->AddSlot().AutoHeight().Padding(4, 7)[SNew(STextBlock)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size))
		.ColorAndOpacity(FLinearColor(1.f,.84f,.60f)).AutoWrapText(true).Text(FText::FromString(Value))];
}

void SArchiveBellPreview::Button(const FString& Label, TFunction<void()> Click)
{
	Page->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(4, 3)[SNew(SButton)
		.ContentPadding(FMargin(14, 5)).OnClicked_Lambda([Click=MoveTemp(Click)](){ auto Invoke = Click; Invoke(); return FReply::Handled(); })
		[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 21)).Text(FText::FromString(Label))]];
}

void SArchiveBellPreview::Dates()
{
	BeginPage(TEXT("北境来的钟 · 日期总览"));
	TSharedPtr<SHorizontalBox> Grid;
	Page->AddSlot().AutoHeight()[SAssignNew(Grid, SHorizontalBox)];
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		FString Label = FString(Index == 0 ? TEXT("第三日 · 夜里的钟声") : TEXT("第五日 · 北窗的痕迹"))
			+ (Entries[Index].bSealed ? TEXT("\n已封存") : TEXT("\n待续写"));
		Grid->AddSlot().FillWidth(1).Padding(8)[SNew(SButton).ContentPadding(FMargin(18,35))
			.Text(FText::FromString(Label)).OnClicked_Lambda([this, Index]{
			Day = Index;
			if (Entries[Day].bSealed) Book(); else Board();
			return FReply::Handled();
		})];
	}
}

FReply SArchiveBellPreview::OnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
		return FReply::Unhandled();

	DragMaterial = INDEX_NONE;
	bDragPlacedMiddle = false;
	const FVector2D Pointer = Event.GetScreenSpacePosition();
	if (BoardViewport && BoardViewport->GetCachedGeometry().IsUnderLocation(Pointer))
	{
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(MainlineCardFeedback); ++Index)
		{
			auto& Feedback = MainlineCardFeedback[Index];
			const auto Card = Feedback.Surface.Pin();
			if (!Card || !Card->GetCachedGeometry().IsUnderLocation(Pointer))
				continue;

			PressedCard = Index;
			Feedback.Press = FMath::Max(Feedback.Press, .45f);
			auto Reply = FReply::Handled();
			if (Index == ArchiveBoardLayout::Middle && !Entries[Day].bSealed)
			{
				bDragPlacedMiddle = true;
				PressPosition = Pointer;
				Reply.DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
			}
			return Reply;
		}
		for (const auto& Branch : BranchButtons)
			if (const auto Button = Branch.Pin(); Button && Button->IsHovered() && Button->GetVisibility().IsHitTestVisible())
				return FReply::Unhandled();
		SelectedCard = INDEX_NONE;
		if (SelectedExtraCard != EOpenSlot::None)
		{
			SelectedExtraCard = EOpenSlot::None;
			AnimateExtraLayout(OpenSlot);
		}
	}
	for (int32 Index = 0; Index < MaterialRows.Num(); ++Index)
	{
		const auto Row = MaterialRows[Index].Get();
		if (Row && Row->IsHovered() && Row->GetCachedGeometry().IsUnderLocation(Event.GetScreenSpacePosition()))
		{
			DragMaterial = Index;
			PressPosition = Event.GetScreenSpacePosition();
			return FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
		}
	}
	return FReply::Unhandled();
}

FReply SArchiveBellPreview::OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || PressedCard == INDEX_NONE)
		return FReply::Unhandled();

	const auto Card = MainlineCardFeedback[PressedCard].Surface.Pin();
	if (Card && Card->GetCachedGeometry().IsUnderLocation(Event.GetScreenSpacePosition()))
	{
		SelectedCard = PressedCard;
		if (SelectedExtraCard != EOpenSlot::None)
		{
			SelectedExtraCard = EOpenSlot::None;
			AnimateExtraLayout(OpenSlot);
		}
	}
	PressedCard = INDEX_NONE;
	bDragPlacedMiddle = false;
	return FReply::Handled();
}

void SArchiveBellPreview::OnMouseLeave(const FPointerEvent& Event)
{
	SCompoundWidget::OnMouseLeave(Event);
	PressedCard = INDEX_NONE;
	bDragPlacedMiddle = false;
}

FReply SArchiveBellPreview::OnDragDetected(const FGeometry&, const FPointerEvent& Event)
{
	if (bDragPlacedMiddle)
	{
		bDragPlacedMiddle = false;
		PressedCard = INDEX_NONE;
		const auto Card = PlacedMiddleCard.Pin();
		if (!Card || Entries[Day].bSealed)
			return FReply::Unhandled();
		const int32 SourceDay = Day;
		const int32 Material = Entries[Day].MiddleMaterial;
		TWeakPtr<SArchiveBellPreview> WeakBoard = SharedThis(this);
		auto Release = [WeakBoard, SourceDay, Material](FVector2D Screen) {
			const auto Board = WeakBoard.Pin();
			if (!Board || SourceDay != Board->Day || !Board->PlacedMiddleCard.IsValid()
				|| Board->Entries[SourceDay].bSealed || Board->Entries[SourceDay].MiddleMaterial != Material)
				return;

			const FGeometry& Viewport = Board->BoardViewport->GetCachedGeometry();
			const FVector2D Point = Board->ViewportToBoard(Viewport.AbsoluteToLocal(Screen));
			if (Viewport.IsUnderLocation(Screen) && Board->MainlineRect(ArchiveBoardLayout::Middle).IsInsideOrOn(Point))
				return;

			Board->Entries[SourceDay].MiddleMaterial = INDEX_NONE;
			if (Board->SelectedCard == ArchiveBoardLayout::Middle)
				Board->SelectedCard = INDEX_NONE;
			Board->OpenSlot = EOpenSlot::Middle;
			Board->AnimateExtraLayout(EOpenSlot::Middle);
			if (Board->Expansion.IsPlaying())
				Board->Expansion.Reverse();
			else
				Board->Expansion.PlayReverse(Board.ToSharedRef());
			Board->RefreshCards();
		};
		if (MiddleSlotReveal.IsPlaying() && MiddleSlotReveal.IsInReverse())
			MiddleSlotReveal.Reverse();
		else
			MiddleSlotReveal.Play(SharedThis(this));
		return FReply::Handled().BeginDragDrop(MakeShared<FBellPlacedCardDrag>(
			this, Card.ToSharedRef(), PressPosition, Event.GetScreenSpacePosition(), MoveTemp(Release)));
	}
	const int32 Index = DragMaterial;
	DragMaterial = INDEX_NONE;
	if (!MaterialRows.IsValidIndex(Index) || !MaterialRows[Index].IsValid())
		return FReply::Unhandled();

	SetMiddlePreviewHovered(false);
	return FReply::Handled().BeginDragDrop(FBellMaterialDrag::Begin(Index, this, Event.GetScreenSpacePosition(), PressPosition, MaterialRows[Index].Get(), VacancyArt));
}

FBox2D SArchiveBellPreview::WitnessSlot() const
{
	const FBox2D Start = MainlineRect(ArchiveBoardLayout::Start);
	const double Top = Start.GetCenter().Y - Start.GetSize().Y * OpeningEndpointScale * .5;
	const FVector2D CardSize = CardSizes[2] * .66;
	const FVector2D Min(Start.GetCenter().X + 76. - CardSize.X * .5, Top - 72. - CardSize.Y);
	return FBox2D(Min, Min + CardSize);
}

FBox2D SArchiveBellPreview::DropRect(EOpenSlot Slot) const
{
	if (Slot == EOpenSlot::Middle)
		return MainlineRect(ArchiveBoardLayout::Middle);
	if (Slot == EOpenSlot::LegacyWitness)
		return WitnessSlot();
	if (const auto* Rect = ExtraDropRects.Find(Slot))
		return (*Rect)();
	return FBox2D(ForceInit);
}

SArchiveBellPreview::EOpenSlot SArchiveBellPreview::DropSlotAt(int32 Material, FVector2D Position) const
{
	const auto& Entry = Entries[Day];
	if (Material < 0 || Material >= UE_ARRAY_COUNT(Materials) || Entry.bSealed)
		return EOpenSlot::None;
	if (OpenSlot == EOpenSlot::LegacyWitness && Material == BellWitnessMaterial
		&& !Entry.bHasWitness && WitnessSlot().IsInsideOrOn(Position))
		return EOpenSlot::LegacyWitness;

	if (const auto* Active = ExtraDropRects.Find(OpenSlot); Active && (*Active)().IsInsideOrOn(Position))
		return OpenSlot;
	for (const auto& Target : ExtraDropRects)
		if (Target.Value().IsInsideOrOn(Position))
			return Target.Key;

	if ((OpenSlot == EOpenSlot::Middle || Entry.MiddleMaterial != INDEX_NONE)
		&& MainlineRect(ArchiveBoardLayout::Middle).IsInsideOrOn(Position))
		return EOpenSlot::Middle;
	return EOpenSlot::None;
}

bool SArchiveBellPreview::CanPlaceMaterial(int32 Material, FVector2D Position) const
{
	return DropSlotAt(Material, Position) != EOpenSlot::None;
}

bool SArchiveBellPreview::PlaceMaterial(int32 Material, FVector2D Position)
{
	const EOpenSlot Target = DropSlotAt(Material, Position);
	if (Target == EOpenSlot::None)
		return false;
	if (Target == EOpenSlot::LegacyWitness)
	{
		Entries[Day].bHasWitness = true;
		OpenSlot = EOpenSlot::None;
		RefreshCards();
		return true;
	}
	if (Target != EOpenSlot::Middle)
	{
		Entries[Day].ExtraMaterials.Add(Target, Material);
		if (OpenSlot == Target)
			OpenSlot = EOpenSlot::None;
		HoveredExtraSlot = EOpenSlot::None;
		LandingExtraSlot = Target;
		ExtraCardLanding.Play(SharedThis(this));
		RefreshCards();
		return true;
	}
	if (Entries[Day].MiddleMaterial == INDEX_NONE)
	{
		OpenSlot = EOpenSlot::None;
		if (Expansion.IsPlaying() && Expansion.IsInReverse())
			Expansion.Reverse();
		else
			Expansion.Play(SharedThis(this));
	}
	Entries[Day].MiddleMaterial = Material;
	AnimateExtraLayout(OpenSlot);
	MiddleSlotReveal.JumpToStart();
	LandingStartOpacity = MiddlePreviewOpacity * MiddlePreviewBlend();
	MiddleLanding.Play(SharedThis(this));
	bMiddleDropHovered = false;
	PreviewFadeIn.JumpToStart();
	PreviewFadeOut.JumpToStart();
	RefreshCards();
	return true;
}

FReply SArchiveBellPreview::ChooseMaterialFilter(int32 Index)
{
    SelectedMaterialFilter = Index;
    return FReply::Handled();
}

void SArchiveBellPreview::Tick(const FGeometry& Geometry, double Time, float Delta)
{
    SCompoundWidget::Tick(Geometry, Time, Delta);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(MainlineCardFeedback); ++Index)
	{
		auto& Feedback = MainlineCardFeedback[Index];
		const bool bPressed = PressedCard == Index;
		Feedback.Press = FMath::FInterpTo(Feedback.Press, bPressed ? 1.f : 0.f, Delta, bPressed ? 38.f : 20.f);
		const auto Surface = Feedback.Surface.Pin();
		const bool bHovered = Surface && Surface->IsHovered();
		const float HoverFadeRate = bHovered ? 1.f / .15f : 12.f;
		Feedback.Hover = FMath::FInterpConstantTo(Feedback.Hover, bHovered ? 1.f : 0.f, Delta, HoverFadeRate);
		const bool bRevealBranches = SelectedCard == Index && !IsDraggingPlacedMiddle();
		Feedback.BranchOpacity = FMath::FInterpConstantTo(Feedback.BranchOpacity, bRevealBranches ? 1.f : 0.f,
			Delta, bRevealBranches ? 6.f : 12.f);
	}
	if (Entries[Day].MiddleMaterial != INDEX_NONE && !MiddleSlotReveal.IsInReverse() && !IsDraggingPlacedMiddle())
	{
		if (MiddleSlotReveal.IsPlaying()) MiddleSlotReveal.Reverse();
		else MiddleSlotReveal.PlayReverse(SharedThis(this));
	}
	if (bMiddleDropHovered && !ShowsMiddleTarget())
		SetMiddlePreviewHovered(false);
    for (int32 I = 0; I < Filters.Num(); ++I)
    {
        auto& F = Filters[I];
        auto* B = F.Button.Get();
        if (!B) continue;
        const bool Hovered = B->IsHovered();
        const bool Pressed = B->IsPressed() && (Hovered || B->HasKeyboardFocus());
        const float H = FMath::FInterpConstantTo(F.Hover, Hovered ? 1.f : 0.f, Delta, 1.f/.14f);
        const float P = FMath::FInterpConstantTo(F.Press, Pressed ? 1.f : 0.f, Delta, Pressed ? 25.f : 10.f);
        const float S = FMath::FInterpConstantTo(F.Selection, SelectedMaterialFilter == I ? 1.f : 0.f, Delta, 10.f);
        if (H == F.Hover && P == F.Press && S == F.Selection) continue;
        F.Hover = H; F.Press = P; F.Selection = S;
        const float Light = 1.f - .42f*P;
        B->SetBackgroundColor(FLinearColor(Light,Light,Light,S + (1.f-S)*H*.14f));
        auto* Label = CastChecked<UTextBlock>(B->GetContent());
        const auto Gold = FMath::Lerp(FLinearColor(.80f,.62f,.43f),FLinearColor(1.f,.84f,.56f),H);
        Label->SetColorAndOpacity(FSlateColor(FMath::Lerp(Gold,FLinearColor(.065f,.031f,.012f),S)));
        Label->SetRenderTranslation(FVector2D(0,P));
    }
}

void SArchiveBellPreview::Board()
{
	OpenSlot = EOpenSlot::None;
	HoveredExtraSlot = LandingExtraSlot = EOpenSlot::None;
	MiddlePreviewMaterial = INDEX_NONE;
	ExtraLayoutFrom = ExtraLayoutTo = FVector(0., 0., 1.);
	ExtraSlotLayout.JumpToEnd();
	PressedCard = SelectedCard = INDEX_NONE;
	SelectedExtraCard = EOpenSlot::None;
	for (auto& Feedback : MainlineCardFeedback)
		Feedback = {};
	MiddleSlotReveal.JumpToStart();
	MiddleLanding.JumpToEnd();
	if (Entries[Day].MiddleMaterial == INDEX_NONE)
	{
		SlotOpening.JumpToStart();
		Expansion.JumpToStart();
	}
	else
	{
		SlotOpening.JumpToEnd();
		Expansion.JumpToEnd();
	}
	PanOffset = FVector2D::ZeroVector;
	ManualBoardScale.Reset();
	PreviewFadeIn.JumpToStart();
	PreviewFadeOut.JumpToStart();
	bMiddleDropHovered = false;
	if (UpdateDeskLabels) UpdateDeskLabels(Entries.Num(), Entries.Last().bSealed);
	auto* ViewClass = LoadClass<UUserWidget>(nullptr,
		TEXT("/Game/BluePrints/Widget/ArchiveCompilation/WBP_ArchiveWorkspaceOrganizing.WBP_ArchiveWorkspaceOrganizing_C"));
	auto* View = ViewClass ? NewObject<UUserWidget>(GetTransientPackage(), ViewClass) : nullptr;
	auto* Host = View && View->Initialize() ? Cast<UNativeWidgetHost>(View->GetWidgetFromName(TEXT("Host_EvidenceBoard"))) : nullptr;
	if (!ensureMsgf(Host, TEXT("Organizing workspace requires Host_EvidenceBoard")))
	{
		BeginPage(TEXT("整理区未能载入"));
		return;
	}
	for (int32 Index = 0; Index < ArchiveBoardLayout::Count; ++Index)
	{
		MainlineRects[Index] = ArchiveBoardLayout::DefaultRect(Index);
		auto* Widget = View->GetWidgetFromName(FName(ArchiveBoardLayout::Names[Index]));
		if (const auto* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			const auto Layout = Slot->GetLayout();
			const auto& Anchors = Layout.Anchors;
			const auto& Offsets = Layout.Offsets;
			const FVector2D Size(
				Slot->GetAutoSize() ? MainlineRects[Index].GetSize().X : Anchors.IsStretchedHorizontal()
					? (Anchors.Maximum.X - Anchors.Minimum.X) * BoardSize.X - Offsets.Left - Offsets.Right : Offsets.Right,
				Slot->GetAutoSize() ? MainlineRects[Index].GetSize().Y : Anchors.IsStretchedVertical()
					? (Anchors.Maximum.Y - Anchors.Minimum.Y) * BoardSize.Y - Offsets.Top - Offsets.Bottom : Offsets.Bottom);
			const FVector2D Min = Anchors.Minimum * BoardSize + FVector2D(Offsets.Left, Offsets.Top) - Layout.Alignment * Size;
			// Keep the full paper edge inside the initial viewport after Designer edits.
			const FVector2D SafeMin(Index == ArchiveBoardLayout::Start ? FMath::Max(Min.X, 12.0) : Min.X, Min.Y);
			MainlineRects[Index] = FBox2D(SafeMin, SafeMin + Size);
		}
	}
	// Match the 396 × 354 endpoint artwork without squeezing the frame.
	constexpr double FactCardHeightToWidth = 354.0 / 396.0;
	for (const auto Endpoint : {ArchiveBoardLayout::Start, ArchiveBoardLayout::End})
	{
		FBox2D& Rect = MainlineRects[Endpoint];
		const double CenterY = Rect.GetCenter().Y;
		const double HalfHeight = Rect.GetSize().X * FactCardHeightToWidth * .5;
		Rect.Min.Y = CenterY - HalfHeight;
		Rect.Max.Y = CenterY + HalfHeight;
	}
	const double FullRight = ExpandedMainlineLeft(ArchiveBoardLayout::Future)
		+ MainlineRects[ArchiveBoardLayout::Future].GetSize().X;
	ExpandedBoardScale = FMath::Clamp((BoardSize.X + ArchiveBoardLayout::RightClearance - 12.) / FullRight, .5, 1.);
	if (auto* Designer = View->GetWidgetFromName(TEXT("Scale_MainlineLayout")))
		Designer->SetVisibility(ESlateVisibility::Collapsed);

	if (auto* Heading = Cast<UTextBlock>(View->GetWidgetFromName(TEXT("Text_EventHeading"))))
		Heading->SetText(FText::FromString(Day == 0 ? TEXT("北境来的钟") : TEXT("北窗的痕迹")));
    static const TCHAR* FilterKeys[] = {TEXT("All"), TEXT("Fact"), TEXT("Event"), TEXT("Object")};
    auto* All = CastChecked<UButton>(View->GetWidgetFromName(TEXT("Button_FilterAll")));
    const auto PaperStyle = All->GetStyle();
    Filters.Reset();
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(FilterKeys); ++Index)
    {
        auto* Button = CastChecked<UButton>(View->GetWidgetFromName(FName(FString(TEXT("Button_Filter")) + FilterKeys[Index])));
        auto& Feedback = Filters.AddDefaulted_GetRef();
        Feedback.Button = Button;
        Feedback.Selection = Index == SelectedMaterialFilter ? 1.f : 0.f;
        Button->SetStyle(PaperStyle);
        Button->SetBackgroundColor(FLinearColor(1,1,1,Feedback.Selection));
        CastChecked<UTextBlock>(Button->GetContent())->SetColorAndOpacity(FSlateColor(
            Index == SelectedMaterialFilter ? FLinearColor(.065f,.031f,.012f) : FLinearColor(.80f,.62f,.43f)));
        StaticCastSharedRef<SButton>(Button->TakeWidget())->SetOnClicked(FOnClicked::CreateSP(this, &SArchiveBellPreview::ChooseMaterialFilter, Index));
    }
	MaterialRows.Reset();
	for (const auto& Material : Materials)
	{
		const FName Name(*(FString(TEXT("Button_Material")) + Material.Id));
		auto* Row = Cast<UButton>(View->GetWidgetFromName(Name));
		if (Row)
		{
			auto Style = Row->GetStyle();
			Style.SetHovered(*MaterialHoverArt);
			Row->SetStyle(Style);
			Row->SetCursor(EMouseCursor::GrabHand);
		}
		MaterialRows.Add(Row);
	}
	if (auto* Strip = Cast<UImage>(View->GetWidgetFromName(TEXT("Image_StatusStrip"))))
	{
		// Reuse narrow samples from the original 2140 x 96 status texture.
		// Only the interior around the old and new dividers is overlaid.
		const auto Layout = CastChecked<UCanvasPanelSlot>(Strip->Slot)->GetLayout();
		auto* Parent = CastChecked<UCanvasPanel>(Strip->GetParent());
		auto* Patches = NewObject<UCanvasPanel>(View);
		Patches->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		auto* PatchSlot = Parent->AddChildToCanvas(Patches);
		PatchSlot->SetLayout(Layout);
		PatchSlot->SetZOrder(CastChecked<UCanvasPanelSlot>(Strip->Slot)->GetZOrder() + 1);
		auto Sample = [&](float SourceX, float DestX)
		{
			constexpr float HalfWidth = 5.f;
			const FVector2f MinUV((SourceX - HalfWidth) / 2140.f, 16.f / 96.f);
			const FVector2f MaxUV((SourceX + HalfWidth) / 2140.f, 80.f / 96.f);
			FSlateBrush Brush = Strip->GetBrush();
			Brush.SetUVRegion(FBox2f(MinUV, MaxUV));
			auto* SampleImage = NewObject<UImage>(View);
			SampleImage->SetBrush(Brush);
			SampleImage->SetVisibility(ESlateVisibility::HitTestInvisible);
			SampleImage->SetColorAndOpacity(Strip->GetColorAndOpacity());
			auto* Slot = Patches->AddChildToCanvas(SampleImage);
			Slot->SetAnchors(FAnchors((DestX - HalfWidth) / 2140.f, MinUV.Y,
				(DestX + HalfWidth) / 2140.f, MaxUV.Y));
			Slot->SetOffsets(FMargin(0));
		};
		Sample(649.f, 660.f);
		Sample(1167.f, 1178.f);
		constexpr float FooterColumnEdges[] = {0.f, .18f, .54f, .65f, .87f, 1.f};
		for (int32 Edge = 1; Edge < UE_ARRAY_COUNT(FooterColumnEdges) - 1; ++Edge)
			Sample(660.f, 2140.f * FooterColumnEdges[Edge]);

		auto AddFooterCell = [&](int32 Column, const TSharedRef<SWidget>& Content)
		{
			auto* CellHost = NewObject<UNativeWidgetHost>(View);
			auto* CellSlot = Patches->AddChildToCanvas(CellHost);
			CellSlot->SetAnchors(FAnchors(FooterColumnEdges[Column], 0.f, FooterColumnEdges[Column + 1], 1.f));
			CellSlot->SetOffsets(FMargin(12.f, 6.f));
			CellHost->SetContent(SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Content]);
		};
		const auto HasTowerVisit = [this] {
			const int32 Material = Entries[Day].MiddleMaterial;
			return Material == 3;
		};
		const FSlateFontInfo FooterFont = CardFont.IsValid() ? FSlateFontInfo(CardFont.Get(), 19)
			: FCoreStyle::GetDefaultFontStyle("Regular", 19);
		FSlateFontInfo PendingFont = FooterFont;
		PendingFont.Size = 17;
		const auto MakeFooterImage = [](const TCHAR* FileName, FVector2D DisplaySize = FVector2D(27, 27)) {
			const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()
				/ TEXT("Editor/Slate/ArchiveCompilation") / FileName);
			return MakeShared<FSlateDynamicImageBrush>(FName(*Path), DisplaySize);
		};
		const FVector2D StatusIconSize(35, 35);
		const auto ConflictIcon = MakeFooterImage(TEXT("BoardStatusConflict.png"), StatusIconSize);
		const auto NeedsEvidenceIcon = MakeFooterImage(TEXT("BoardStatusNeedsEvidence.png"), StatusIconSize);
		const auto UnformedIcon = MakeFooterImage(TEXT("BoardStatusUnformed.png"), StatusIconSize);
		const auto EvidenceViewIcon = MakeFooterImage(TEXT("BoardEvidenceView.png"), FVector2D(35, 35));
		const auto NeedsEvidenceWord = MakeFooterImage(TEXT("BoardFooterTextNeedsEvidence.png"), FVector2D(106, 34));
		const auto ViewWord = MakeFooterImage(TEXT("BoardFooterTextView.png"), FVector2D(56, 34));
		const auto WriteWord = MakeFooterImage(TEXT("BoardFooterTextWrite.png"), FVector2D(106, 34));
		const auto CropFooterArt = [&MakeFooterImage](const TCHAR* FileName, FVector2D SourceSize, FBox2D Pixels, double Scale) {
			const auto Brush = MakeFooterImage(FileName, Pixels.GetSize() * Scale);
			Brush->SetUVRegion(FBox2f(FVector2f(Pixels.Min / SourceSize), FVector2f(Pixels.Max / SourceSize)));
			return Brush;
		};
		const TCHAR* ZoomArtFile = TEXT("BoardZoomFooterCompact.png");
		const FVector2D ZoomArtSize(172., 22.);
		static constexpr double ZoomArtScale = 1.55;
		const auto ZoomOutArt = CropFooterArt(ZoomArtFile, ZoomArtSize, FBox2D({0., 0.}, {22., 22.}), ZoomArtScale);
		const auto ZoomTrackArt = CropFooterArt(ZoomArtFile, ZoomArtSize, FBox2D({22., 0.}, {129., 22.}), ZoomArtScale);
		const auto ZoomInArt = CropFooterArt(ZoomArtFile, ZoomArtSize, FBox2D({129., 0.}, {150., 22.}), ZoomArtScale);
		const auto ZoomResetArt = CropFooterArt(ZoomArtFile, ZoomArtSize, FBox2D({150., 0.}, {172., 22.}), ZoomArtScale);
		static const FSliderStyle ZoomSliderStyle = [] {
			FSliderStyle Style = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
			// The first and last diamonds sit 6.5 source pixels from the track bounds.
			for (FSlateBrush* Thumb : {&Style.NormalThumbImage, &Style.HoveredThumbImage, &Style.DisabledThumbImage})
				Thumb->ImageSize.X = 13.f * float(ZoomArtScale);
			return Style;
		}();
		const auto HasEvent = [this]{ return Entries[Day].MiddleMaterial != INDEX_NONE; };
		const auto SelectedHasRedMark = [this, HasEvent] {
			return SelectedCard != INDEX_NONE && CardHasRedMark(ArchiveBoardLayout::EItem(SelectedCard), HasEvent());
		};
		const auto ShowsNeedsEvidence = [this, SelectedHasRedMark] {
			return SelectedCard != INDEX_NONE && !SelectedHasRedMark();
		};
		AddFooterCell(0, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
				[SNew(SImage).Image_Lambda([this, ConflictIcon, NeedsEvidenceIcon, UnformedIcon, SelectedHasRedMark]() -> const FSlateBrush* {
					if (SelectedCard == INDEX_NONE) return &UnformedIcon.Get();
					return SelectedHasRedMark() ? &ConflictIcon.Get() : &NeedsEvidenceIcon.Get();
				})]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[SNew(SOverlay)
					+ SOverlay::Slot().VAlign(VAlign_Center)
						[SNew(SImage).Image_Lambda([NeedsEvidenceWord]() -> const FSlateBrush* { return &NeedsEvidenceWord.Get(); })
							.AccessibleText(NSLOCTEXT("ArchiveBell", "NeedsEvidence", "尚缺依据"))
							.Visibility_Lambda([ShowsNeedsEvidence] {
								return ShowsNeedsEvidence() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
							})]
					+ SOverlay::Slot().VAlign(VAlign_Center)
						[SNew(STextBlock).Tag(TEXT("BellFooterStatus")).Font(PendingFont)
							.ColorAndOpacity_Lambda([SelectedHasRedMark] {
								return FSlateColor(FLinearColor::FromSRGBColor(SelectedHasRedMark()
									? FColor(230, 151, 122) : FColor(185, 170, 148)));
							})
							.Visibility_Lambda([ShowsNeedsEvidence] {
								return ShowsNeedsEvidence() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
							})
							.Text_Lambda([HasEvent, SelectedHasRedMark] {
								if (SelectedHasRedMark())
									return NSLOCTEXT("ArchiveBell", "CardConflict", "存在疑点");
								const bool bHasMiddleCard = HasEvent();
								const int32 Pending = int32(CardHasRedMark(ArchiveBoardLayout::Start, bHasMiddleCard))
									+ int32(CardHasRedMark(ArchiveBoardLayout::End, bHasMiddleCard));
								return FText::Format(NSLOCTEXT("ArchiveBell", "PendingEvents", "待处理事件：{0}"), FText::AsNumber(Pending));
							})]]);
		const FSlateFontInfo NoteFont = CardFont.IsValid() ? FSlateFontInfo(CardFont.Get(), 17)
			: FCoreStyle::GetDefaultFontStyle("Regular", 17);
		AddFooterCell(1, SNew(STextBlock).Tag(TEXT("BellFooterNote")).Font(NoteFont)
			.ColorAndOpacity(FLinearColor::FromSRGBColor(FColor(223, 193, 146)))
			.Text_Lambda([this, HasEvent, SelectedHasRedMark] {
				if (SelectedCard == INDEX_NONE)
					return FText::FromString(HasEvent() ? TEXT("仍有卡片存在疑点，点击卡片查看")
						: TEXT("已建立基础框架，尚未补足关键经过"));
				return FText::FromString(SelectedHasRedMark() ? TEXT("这张卡仍有疑点，需核对相关材料")
					: TEXT("这张卡尚缺少关键材料支撑"));
			}));
		AddFooterCell(2, SNew(SComboButton)
			.ContentPadding(FMargin(10, 4))
			.HasDownArrow(false)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.ButtonContent()
			[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
					[SNew(SImage).Image_Lambda([EvidenceViewIcon]() -> const FSlateBrush* { return &EvidenceViewIcon.Get(); })]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[SNew(SImage).Image_Lambda([ViewWord]() -> const FSlateBrush* { return &ViewWord.Get(); })
						.AccessibleText(FText::FromString(TEXT("查看")))]]
			.OnGetMenuContent_Lambda([this, HasTowerVisit, FooterFont] {
				FString Evidence = TEXT("起点：夜里响起两声钟响。\n终点：守夜人发现门锁异常。");
				const auto& Entry = Entries[Day];
				if (Entry.MiddleMaterial != INDEX_NONE)
					Evidence += FString(TEXT("\n已放置：")) + Materials[Entry.MiddleMaterial].Title;
				if (HasTowerVisit())
					Evidence += TEXT("。这张卡交代了守夜人前往发现地点的行动。");
				if (Entry.bHasWitness)
					Evidence += TEXT("\n商人证言：在后巷听见了两声钟响。");
				return SNew(SBox).WidthOverride(360).Padding(12)
					[SNew(STextBlock).Font(FooterFont).AutoWrapText(true).Text(FText::FromString(Evidence))];
			}));
		const auto ZoomArtwork = [](TSharedRef<FSlateDynamicImageBrush> Art) {
			return SNew(SImage).Image_Lambda([Art]() -> const FSlateBrush* { return &Art.Get(); })
				.Visibility(EVisibility::HitTestInvisible);
		};
		const auto ZoomButton = [](const TSharedRef<SWidget>& Art, FName WidgetTag, FText Name, FOnClicked Action) {
			return SNew(SButton).Tag(WidgetTag)
				.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
				.ContentPadding(0).Cursor(EMouseCursor::Hand).AccessibleText(Name).OnClicked(Action)
				[Art];
		};
		AddFooterCell(3, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[ZoomButton(ZoomArtwork(ZoomOutArt),
				TEXT("BellZoomOut"), NSLOCTEXT("ArchiveBell", "ZoomOut", "缩小"),
				FOnClicked::CreateLambda([this] { SetBoardZoom(BoardZoomAtLevel(BoardZoomLevel(BoardScale()) - 1)); return FReply::Handled(); }))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[SNew(SOverlay)
				+ SOverlay::Slot()[ZoomArtwork(ZoomTrackArt)]
				+ SOverlay::Slot()[
					SNew(SBellZoomSlider).Tag(TEXT("BellZoomSlider"))
						.AccessibleText(NSLOCTEXT("ArchiveBell", "ZoomSlider", "画布缩放"))
						.Style(&ZoomSliderStyle).MinValue(0.f).MaxValue(float(BoardZoomLevels - 1)).StepSize(1.f)
						.IndentHandle(false)
						.Value_Lambda([this]{ return float(BoardZoomLevel(BoardScale())); })
						.OnValueChanged_Lambda([this](float Value) {
							SetBoardZoom(BoardZoomAtLevel(FMath::RoundToInt(Value)));
						})]]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[ZoomButton(ZoomArtwork(ZoomInArt),
				TEXT("BellZoomIn"), NSLOCTEXT("ArchiveBell", "ZoomIn", "放大"),
				FOnClicked::CreateLambda([this] { SetBoardZoom(BoardZoomAtLevel(BoardZoomLevel(BoardScale()) + 1)); return FReply::Handled(); }))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[ZoomButton(ZoomArtwork(ZoomResetArt), TEXT("BellZoomReset"), NSLOCTEXT("ArchiveBell", "ZoomReset", "适应画布"),
				FOnClicked::CreateLambda([this] { ResetBoardZoom(); return FReply::Handled(); }))]);
		AddFooterCell(4, SNew(SButton).Tag(FName(TEXT("撰写记录")))
			.AccessibleText(FText::FromString(TEXT("撰写记录")))
			.ContentPadding(FMargin(8, 1))
			.OnClicked_Lambda([this]{ Book(); return FReply::Handled(); })
			[SNew(SImage).Image_Lambda([WriteWord]() -> const FSlateBrush* { return &WriteWord.Get(); })]);
	}
	if (auto* Tip = View->GetWidgetFromName(TEXT("Text_BoardControls")))
		Tip->SetVisibility(ESlateVisibility::Collapsed);

	Host->SetContent(SAssignNew(Page, SVerticalBox));
	ChildSlot.Padding(0)[View->TakeWidget()];
	
	// Leave clearance beneath the record-book cover at the upper-right corner of the desk.
	auto BoardView = SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
		[SNew(SBox).WidthOverride(BoardSize.X + ArchiveBoardLayout::RightClearance).HeightOverride(BoardSize.Y)
		[SAssignNew(BoardViewport, SBellBoardViewport).Tag(TEXT("BellBoardViewport")).Visibility(EVisibility::Visible)
			.Pan([this](FVector2D Delta){
				PanOffset += Delta;
				Cards->Invalidate(EInvalidateWidgetReason::RenderTransform);
			})
			.PreviewDrop([this](const FBellMaterialDrag* Drag, FVector2D Local){
				const EOpenSlot Target = Drag && Drag->Board == this
					? DropSlotAt(Drag->Material, ViewportToBoard(Local)) : EOpenSlot::None;
				if (Target == EOpenSlot::Middle)
					MiddlePreviewMaterial = Drag->Material;
				SetMiddlePreviewHovered(Target == EOpenSlot::Middle);
				HoveredExtraSlot = ExtraDropRects.Contains(Target) ? Target : EOpenSlot::None;
				return Target != EOpenSlot::None;
			})
			.Drop([this](const FBellMaterialDrag& Drag, FVector2D Local){
				return Drag.bDetached && Drag.Board == this && PlaceMaterial(Drag.Material, ViewportToBoard(Local));
			})
			[SAssignNew(Cards,SCanvas)]]];
	Page->AddSlot().FillHeight(1)
	[
		SNew(SOverlay)
		+ SOverlay::Slot().Padding(0, 52, 0, 0)[BoardView]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 0, 74, 0)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			.Visibility(EVisibility::HitTestInvisible)
			[SNew(SImage).Image(TimelineArt.Get()).RenderTransform(FSlateRenderTransform(FVector2f(0, -28)))]
		]
	];
	Cards->SetRenderTransformPivot(FVector2D::ZeroVector);
	Cards->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([this] {
		return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FScale2D(float(BoardScale())), FVector2f(BoardTranslation())));
	}));
	if (Entries.Num()>1) Button(TEXT("返回日期总览"), [this]{ Dates(); });
	RefreshCards();
	AnimateExtraLayout(EOpenSlot::None);
	ExtraSlotLayout.JumpToEnd();
}

TSharedRef<SWidget> SArchiveBellPreview::MakeCard(int32 Art, const FString& Title, bool bAnimateLanding,
	TAttribute<float> ReviewBlend, TAttribute<float> Reveal) const
{
	const FVector2D Size = CardSizes[Art];
	const auto LandingProgress = [this, bAnimateLanding, Reveal] {
		return Reveal.IsSet() ? Reveal.Get() : bAnimateLanding ? MiddleLanding.GetLerp() : 1.f;
	};
	const FSlateFontInfo TitleFont = CardFont.IsValid() ? FSlateFontInfo(CardFont.Get(), 20) : FCoreStyle::GetDefaultFontStyle("Regular", 20);
	auto Face = SNew(SOverlay)
		+ SOverlay::Slot().Padding(FMargin(2,4,0,0))
		[SNew(SImage).Image(CardArt[Art].Get()).ColorAndOpacity_Lambda([LandingProgress] {
			return FLinearColor(0, 0, 0, .32f * LandingProgress());
		})]
		+ SOverlay::Slot()
		[SNew(SImage).Image(CardArt[Art].Get()).ColorAndOpacity_Lambda([this, LandingProgress, bAnimateLanding] {
			return FLinearColor(1, 1, 1, FMath::Lerp(bAnimateLanding ? LandingStartOpacity : 0.f, 1.f, LandingProgress()));
		})]
		+ SOverlay::Slot().Padding(FMargin(Art == 2 ? 27 : 17, Size.Y * .28, 16, Size.Y * .16))
		[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)[SNew(STextBlock).Font(TitleFont).ColorAndOpacity_Lambda([LandingProgress] {
				return FSlateColor(FLinearColor(.08f, .033f, .011f, LandingProgress()));
			})
			.Text(FText::FromString(Title))]];

	if (ReviewBlend.IsSet())
	{
		const bool bIsEventCard = Art == 1;
		const float BadgeSize = bIsEventCard ? 56.f : 78.f;
		const float BadgeInset = bIsEventCard ? 5.f : 12.f;
		Face->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, BadgeInset, BadgeInset, 0)
		[
			SNew(SBox).WidthOverride(BadgeSize).HeightOverride(BadgeSize)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
					[SNew(SImage).Image(CardConflictArt.Get()).ColorAndOpacity_Lambda([ReviewBlend, LandingProgress] {
						return FLinearColor(1, 1, 1, (1.f - ReviewBlend.Get()) * LandingProgress());
					})]
				+ SOverlay::Slot()
					[SNew(SImage).Image(CardNeedsEvidenceArt.Get()).ColorAndOpacity_Lambda([ReviewBlend, LandingProgress] {
						return FLinearColor(1, 1, 1, ReviewBlend.Get() * LandingProgress());
					})]
			]
		];
	}
	return SNew(SBox).WidthOverride(Size.X).HeightOverride(Size.Y).Visibility(EVisibility::HitTestInvisible)[Face];
}

void SArchiveBellPreview::SetMiddlePreviewHovered(bool bHovered)
{
	if (bMiddleDropHovered == bHovered)
		return;

	const float Progress = bMiddleDropHovered ? PreviewFadeIn.GetLerp() : PreviewFadeOut.GetLerp();
	bMiddleDropHovered = bHovered;
	if (bHovered)
	{
		PreviewFadeOut.JumpToStart();
		PreviewFadeIn.Play(SharedThis(this), false, Progress * PreviewFadeInDuration);
	}
	else
	{
		PreviewFadeIn.JumpToStart();
		PreviewFadeOut.PlayReverse(SharedThis(this), false, (1.f - Progress) * PreviewFadeOutDuration);
	}
}

float SArchiveBellPreview::MiddlePreviewBlend() const
{
	const float Progress = bMiddleDropHovered ? PreviewFadeIn.GetLerp() : PreviewFadeOut.GetLerp();
	return FMath::SmoothStep(0.f, 1.f, Progress);
}

bool SArchiveBellPreview::IsDraggingPlacedMiddle() const
{
	const auto Drag = FSlateApplication::Get().GetDragDroppingContent();
	return Drag && Drag->IsOfType<FBellPlacedCardDrag>()
		&& StaticCastSharedPtr<FBellPlacedCardDrag>(Drag)->Board == this;
}

bool SArchiveBellPreview::ShowsMiddlePreview() const
{
	const auto Drag = FSlateApplication::Get().GetDragDroppingContent();
	return bMiddleDropHovered && Drag && Drag->IsOfType<FBellMaterialDrag>()
		&& StaticCastSharedPtr<FBellMaterialDrag>(Drag)->Board == this;
}

bool SArchiveBellPreview::ShowsMiddleTarget() const
{
	const auto Drag = FSlateApplication::Get().GetDragDroppingContent();
	if (!Drag || !Drag->IsOfType<FBellMaterialDrag>())
		return false;

	const auto Material = StaticCastSharedPtr<FBellMaterialDrag>(Drag);
	return Material->Board == this && CanPlaceMaterial(Material->Material, MainlineRect(ArchiveBoardLayout::Middle).GetCenter());
}

double SArchiveBellPreview::OpeningMainlineGap() const
{
	using namespace ArchiveBoardLayout;
	const double StartRight = MainlineRects[Start].GetCenter().X + OpeningOffsets[Start]
		+ MainlineRects[Start].GetSize().X * OpeningEndpointScale * .5;
	const double PlusLeft = MainlineRects[Middle].GetCenter().X - MainlinePlusDiameter * .5;
	return FMath::Max(0., PlusLeft - StartRight);
}

FVector2D SArchiveBellPreview::MiddleCardSize() const
{
	const FVector2D Native = CardSizes[1];
	const FVector2D Fit = MainlineRects[ArchiveBoardLayout::Middle].GetSize() / Native;
	return Native * FMath::Min(Fit.X, Fit.Y);
}

double SArchiveBellPreview::ExpandedMainlineLeft(ArchiveBoardLayout::EItem Item) const
{
	using namespace ArchiveBoardLayout;
	const double Gap = OpeningMainlineGap();
	const double StartRight = MainlineRects[Start].GetCenter().X
		+ MainlineRects[Start].GetSize().X * OpeningEndpointScale * .5;
	const double EventLeft = StartRight + 2. * Gap + MainlinePlusDiameter;
	const double EndLeft = EventLeft + MiddleCardSize().X + 2. * Gap + MainlinePlusDiameter;
	const double FutureLeft = EndLeft + MainlineRects[End].GetSize().X * OpeningEndpointScale + Gap;
	const double LeftEdges[] = {MainlineRects[Start].Min.X, EventLeft, EndLeft, FutureLeft};
	return LeftEdges[Item];
}

FBox2D SArchiveBellPreview::MainlineRect(ArchiveBoardLayout::EItem Item) const
{
	using namespace ArchiveBoardLayout;
	const double Width = MainlineRects[Middle].GetSize().X;
	const double CenteringOffsets[] = {0., (Width - MiddleCardSize().X) * .5,
		MainlineRects[End].GetSize().X * (1. - OpeningEndpointScale) * .5, 0.};
	const double ExpandedOffset = ExpandedMainlineLeft(Item) - CenteringOffsets[Item] - MainlineRects[Item].Min.X;
	double OpenOffset = OpeningOffsets[Item];
	const double SlotProgress = SlotOpening.GetLerp();
	if (SlotProgress > 0.)
	{
		const double PivotX = (BoardSize.X + RightClearance) * .5;
		const auto ToOpenedX = [PivotX](double X) { return PivotX + (X - PivotX) / OpenedBoardScale; };
		const double StartHalfWidth = MainlineRects[Start].GetSize().X * OpeningEndpointScale * .5;
		const double FutureWidth = MainlineRects[Future].GetSize().X;
		const double StartCenter = ToOpenedX(FMath::Max(MainlineRects[Start].GetCenter().X - OpenedSideReach,
			12. + StartHalfWidth * OpenedBoardScale));
		const double FutureLeft = ToOpenedX(FMath::Min(MainlineRects[Future].Min.X + OpenedSideReach,
			BoardSize.X + RightClearance - 18. - FutureWidth * OpenedBoardScale));
		const double StartRight = StartCenter + StartHalfWidth;
		const double OpenEndWidth = MainlineRects[End].GetSize().X * OpeningEndpointScale;
		const double OpenGap = FMath::Max(0., (FutureLeft - StartRight - OpenEndWidth - Width) / 3.);
		const double OpeningEndRight = MainlineRects[End].GetCenter().X + OpeningOffsets[End] + OpenEndWidth * .5;
		const double OpeningFutureLeft = MainlineRects[Future].Min.X + OpeningOffsets[Future];
		const double FinalGap = FMath::Clamp((OpeningFutureLeft - OpeningEndRight) * .9 / OpenedBoardScale, 0., OpenGap);
		const double OpenCenters[] = {
			StartCenter, StartRight + OpenGap + Width * .5,
			StartRight + 2. * OpenGap + Width + OpenEndWidth * .5,
			FutureLeft - (OpenGap - FinalGap) + FutureWidth * .5
		};
		OpenOffset = FMath::Lerp(OpenOffset, OpenCenters[Item] - MainlineRects[Item].GetCenter().X, SlotProgress);
	}
	const FVector Extra = ExtraLayout();
	const auto& Entry = Entries[Day];
	const auto CompactGap = [this, &Entry](EOpenSlot Slot, bool bBeforeMiddle) {
		if (Entry.MiddleMaterial == INDEX_NONE || OpenSlot == Slot || Entry.ExtraMaterials.Contains(Slot))
			return 0.;
		const double Hidden = 1. - InlineGapReveal(bBeforeMiddle);
		return (OpeningMainlineGap() + MainlinePlusDiameter) * Hidden * Expansion.GetLerp();
	};
	const double Before = CompactGap(EOpenSlot::BeforeEvent, true);
	const double After = CompactGap(EOpenSlot::AfterEvent, false);
	const double ExtraX = (Before + After) * .5
		+ (Item >= Middle ? Extra.X - Before : 0.)
		+ (Item >= End ? Extra.Y - After : 0.);
	const FVector2D Shift(FMath::Lerp(OpenOffset, ExpandedOffset, double(Expansion.GetLerp())) + ExtraX, 0.);
	return FBox2D(MainlineRects[Item].Min + Shift, MainlineRects[Item].Max + Shift);
}

float SArchiveBellPreview::InlineGapReveal(bool bBeforeMiddle) const
{
	using namespace ArchiveBoardLayout;
	const float MiddleReveal = MainlineCardFeedback[Middle].BranchOpacity;
	return FMath::Max(MiddleReveal, MainlineCardFeedback[bBeforeMiddle ? Start : End].BranchOpacity);
}

double SArchiveBellPreview::BoardScale() const
{
	if (ManualBoardScale.IsSet())
		return ManualBoardScale.GetValue();
	const double BaseScale = FMath::Lerp(FMath::Lerp(1., OpenedBoardScale, double(SlotOpening.GetLerp())),
		ExpandedBoardScale, double(Expansion.GetLerp()));
	return BaseScale * ExtraLayout().Z;
}

FVector2D SArchiveBellPreview::BoardTranslation() const
{
	if (ManualBoardScale.IsSet())
		return PanOffset;
	const double OpenedX = (BoardSize.X + ArchiveBoardLayout::RightClearance) * .5 * (1. - OpenedBoardScale);
	const double X = OpenedX * SlotOpening.GetLerp() * (1. - Expansion.GetLerp());
	return PanOffset + FVector2D(X * ExtraLayout().Z,
		MainlineRects[ArchiveBoardLayout::Middle].GetCenter().Y * (1. - BoardScale()));
}

void SArchiveBellPreview::SetBoardZoom(double Scale)
{
	if (!Cards || !BoardViewport)
		return;

	Scale = FMath::Clamp(Scale, MinimumBoardZoom, MaximumBoardZoom);
	const FVector2D Center = BoardViewport->GetCachedGeometry().GetLocalSize() * .5;
	const FVector2D Anchor = ViewportToBoard(Center);
	ManualBoardScale = Scale;
	PanOffset = Center - Anchor * Scale;
	Cards->Invalidate(EInvalidateWidgetReason::RenderTransform);
}

void SArchiveBellPreview::ResetBoardZoom()
{
	ManualBoardScale.Reset();
	PanOffset = FVector2D::ZeroVector;
	if (Cards)
		Cards->Invalidate(EInvalidateWidgetReason::RenderTransform);
}

FVector2D SArchiveBellPreview::ViewportToBoard(FVector2D Position) const
{
	return (Position - BoardTranslation()) / BoardScale();
}

FVector SArchiveBellPreview::ExtraLayout() const
{
	return FMath::Lerp(ExtraLayoutFrom, ExtraLayoutTo, double(ExtraSlotLayout.GetLerp()));
}

void SArchiveBellPreview::AnimateExtraLayout(EOpenSlot Slot)
{
	using namespace ArchiveBoardLayout;
	ExtraLayoutFrom = ExtraLayout();
	ExtraLayoutTo = FVector(0., 0., 1.);
	const double FrameMargin = 16.;
	const auto& Entry = Entries[Day];
	const bool bHasMiddle = Entry.MiddleMaterial != INDEX_NONE;
	const auto ShowsSlot = [&](EOpenSlot Candidate) {
		return Slot == Candidate || Entry.ExtraMaterials.Contains(Candidate);
	};
	const double BaseScale = bHasMiddle ? ExpandedBoardScale : Slot == EOpenSlot::Middle ? OpenedBoardScale : 1.;
	const double AddedWidth = MainlineRects[Middle].GetSize().X - MainlinePlusDiameter;
	if (bHasMiddle)
	{
		ExtraLayoutTo.X = ShowsSlot(EOpenSlot::BeforeEvent) ? AddedWidth : 0.;
		ExtraLayoutTo.Y = ShowsSlot(EOpenSlot::AfterEvent) ? AddedWidth : 0.;
	}
	const double TotalWidth = ExtraLayoutTo.X + ExtraLayoutTo.Y;
	if (TotalWidth > 0.)
	{
		const double FutureLeft = bHasMiddle ? ExpandedMainlineLeft(Future)
			: MainlineRects[Future].Min.X + OpeningOffsets[Future];
		const double RightEdge = (FutureLeft + MainlineRects[Future].GetSize().X + TotalWidth) * BaseScale;
		ExtraLayoutTo.Z = FMath::Min(OpenedBoardScale, (BoardSize.X + RightClearance - FrameMargin) / RightEdge);
	}
	for (const EOpenSlot Branch : {EOpenSlot::StartQuestion, EOpenSlot::StartAlert, EOpenSlot::EventQuestion,
		EOpenSlot::EventBelow, EOpenSlot::EndAbove, EOpenSlot::EndAlert})
	{
		const bool bMiddleBranch = Branch == EOpenSlot::EventQuestion || Branch == EOpenSlot::EventBelow;
		if (!ShowsSlot(Branch) || (bMiddleBranch && !bHasMiddle))
			continue;
		const bool bAbove = Branch == EOpenSlot::StartQuestion || Branch == EOpenSlot::EventQuestion || Branch == EOpenSlot::EndAbove;
		const EItem Owner = bMiddleBranch ? Middle : (Branch == EOpenSlot::EndAlert || Branch == EOpenSlot::EndAbove) ? End : Start;
		const auto& Card = MainlineRects[Owner];
		const double HalfHeight = (Owner == Middle ? MiddleCardSize().Y : Card.GetSize().Y * OpeningEndpointScale) * .5;
		const double Edge = Card.GetCenter().Y + (bAbove ? -1. : 1.) * (HalfHeight + BranchSlotRise + BranchSlotHeight * .5);
		const double Pivot = MainlineRects[Middle].GetCenter().Y;
		const double Available = (bAbove ? Pivot : BoardSize.Y - Pivot) - FrameMargin;
		ExtraLayoutTo.Z = FMath::Min3(ExtraLayoutTo.Z, OpenedBoardScale, Available / (FMath::Abs(Edge - Pivot) * BaseScale));
	}
	if (ShowsSlot(EOpenSlot::EndAlert) || ShowsSlot(EOpenSlot::EndAbove))
	{
		const double RightLimit = BoardSize.X + RightClearance - FrameMargin;
		const double EndHalfWidth = MainlineRects[End].GetSize().X * OpeningEndpointScale * .5;
		const double RightReach = BranchSlotAdvance + BranchSlotWidth;
		double BranchRight = MainlineRects[End].GetCenter().X + OpeningOffsets[End] + RightReach;
		if (bHasMiddle)
		{
			const double EndCenter = ExpandedMainlineLeft(End) + EndHalfWidth + ExtraLayoutTo.X + ExtraLayoutTo.Y;
			BranchRight = (EndCenter + RightReach) * ExpandedBoardScale;
		}
		else if (Slot == EOpenSlot::Middle)
		{
			// The opened layout keeps the end card to the left of the continuation marker.
			const double FutureLeft = FMath::Min(MainlineRects[Future].Min.X + OpenedSideReach,
				BoardSize.X + RightClearance - 18. - MainlineRects[Future].GetSize().X * OpenedBoardScale);
			BranchRight = FutureLeft + (RightReach - EndHalfWidth) * OpenedBoardScale;
		}
		ExtraLayoutTo.Z = FMath::Min(ExtraLayoutTo.Z, RightLimit / BranchRight);
	}
	for (const auto& Candidate : BranchCandidates)
	{
		const int32 ChildIndex = int32(Candidate.Key) - int32(EOpenSlot::FirstChild);
		if (ChildIndex < 0 || (!ShowsSlot(Candidate.Key) && ChildIndex / 3 != int32(SelectedExtraCard)))
			continue;
		const auto Parent = EOpenSlot(ChildIndex / 3);
		if (!bHasMiddle && (Parent == EOpenSlot::BeforeEvent || Parent == EOpenSlot::AfterEvent
			|| Parent == EOpenSlot::EventQuestion || Parent == EOpenSlot::EventBelow))
			continue;
		const FBox2D Bounds = Candidate.Value();
		const double Pivot = MainlineRects[Middle].GetCenter().Y;
		const double GrowingRight = FMath::Max(0., ExtraLayoutTo.X + ExtraLayoutTo.Y - ExtraLayoutFrom.X - ExtraLayoutFrom.Y);
		ExtraLayoutTo.Z = FMath::Min(ExtraLayoutTo.Z,
			(BoardSize.X + RightClearance - FrameMargin) / ((Bounds.Max.X + GrowingRight) * BaseScale));
		if (Bounds.Min.Y < Pivot)
			ExtraLayoutTo.Z = FMath::Min(ExtraLayoutTo.Z, (Pivot - FrameMargin) / ((Pivot - Bounds.Min.Y) * BaseScale));
		if (Bounds.Max.Y > Pivot)
			ExtraLayoutTo.Z = FMath::Min(ExtraLayoutTo.Z, (BoardSize.Y - Pivot - FrameMargin) / ((Bounds.Max.Y - Pivot) * BaseScale));
	}
	ExtraSlotLayout.Play(SharedThis(this));
}

bool SArchiveBellPreview::CanOpenBranch(const FBox2D& Parent, const FBox2D& Target,
	FVector2D From, FVector2D To, bool bStraight) const
{
	const FBox2D Candidate = Target.ExpandBy(12.);
	const FVector2D Delta = To - From;
	const FVector2D ControlA = From + FVector2D(-.10 * Delta.X, .55 * Delta.Y);
	const FVector2D ControlB = From + FVector2D(.64 * Delta.X, .81 * Delta.Y);
	for (const auto& GetOccupiedRect : OccupiedCardRects)
	{
		const FBox2D Rect = GetOccupiedRect();
		if (Rect.GetCenter().Equals(Parent.GetCenter(), 1.))
			continue;
		if (Candidate.Intersect(Rect))
			return false;
		const FBox2D Clearance = Rect.ExpandBy(8.);
		for (int32 Index = 1; Index <= 16; ++Index)
		{
			const double T = double(Index) / 16.;
			const FVector2D Point = bStraight ? FMath::Lerp(From, To, T)
				: FMath::CubicInterp(From, 3. * (ControlA - From), To, 3. * (To - ControlB), T);
			if (Clearance.IsInsideOrOn(Point))
				return false;
		}
	}
	return true;
}

FReply SArchiveBellPreview::SetOpenSlot(EOpenSlot Slot)
{
	if (OpenSlot == Slot)
		return FReply::Handled();

	const bool bOpenMiddle = Slot == EOpenSlot::Middle;
	if (bOpenMiddle || OpenSlot == EOpenSlot::Middle)
	{
		if (SlotOpening.IsPlaying())
			SlotOpening.Reverse();
		else if (bOpenMiddle)
			SlotOpening.Play(SharedThis(this));
		else
			SlotOpening.PlayReverse(SharedThis(this));
		if (bOpenMiddle)
			MiddleSlotReveal.JumpToEnd();
		bMiddleDropHovered = false;
		PreviewFadeIn.JumpToStart();
		PreviewFadeOut.JumpToStart();
	}
	OpenSlot = Slot;
	AnimateExtraLayout(Slot);
	ExtraSlotReveal.Play(SharedThis(this));
	RefreshCards();
	return FReply::Handled();
}

void SArchiveBellPreview::RefreshCards()
{
	using namespace ArchiveBoardLayout;
	Cards->ClearChildren();
	ExtraDropRects.Reset();
	BranchCandidates.Reset();
	OccupiedCardRects.Reset();
	BranchButtons.Reset();
	PlacedMiddleCard.Reset();
	const auto& Entry = Entries[Day];
	const double Baseline = MainlineRects[Middle].GetCenter().Y;
	const bool bHasEvent = Entry.MiddleMaterial != INDEX_NONE;
	const bool bShowAddEvent = !bHasEvent && OpenSlot != EOpenSlot::Middle && !Entry.bSealed;
	const auto Rect = [this](EItem Item) { return MainlineRect(Item); };
	const auto CenterCard = [this]{
		const FBox2D Drop = MainlineRect(ArchiveBoardLayout::Middle);
		const FVector2D Half = MiddleCardSize() * .5;
		return FBox2D(Drop.GetCenter() - Half, Drop.GetCenter() + Half);
	};
	using FPlacement = TFunction<FBox2D()>;
	auto Add = [this](FPlacement Position, const TSharedRef<SWidget>& Face) {
		Cards->AddSlot().Position_Lambda([Position]{ return Position().Min; })
			.Size_Lambda([Position]{ return Position().GetSize(); })[Face];
	};
	const FLinearColor Copper(.75f,.48f,.25f);
	auto Label = [Copper](const FString& Caption) {
		return SNew(STextBlock).Text(FText::FromString(Caption)).Justification(ETextJustify::Center)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 17)).ColorAndOpacity(Copper);
	};
	auto Guide = [&](FPlacement Position, FName WidgetTag, const FString& Caption, bool bCenterSlot, bool bFuture,
		EOpenSlot ExtraSlot = EOpenSlot::None) {
		const auto& Icon = bFuture ? PreviewArrowArt : AddPaperArt;
		const auto Opacity = [this, bCenterSlot, ExtraSlot] {
			return bCenterSlot ? MiddleSlotReveal.GetLerp() : ExtraSlot != EOpenSlot::None ? ExtraSlotReveal.GetLerp() : 1.f;
		};
		auto Stack = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[SNew(SBox).WidthOverride(bFuture ? 36 : 66).HeightOverride(bFuture ? 27 : 66)
					[SNew(SImage).Image(Icon.Get()).ColorAndOpacity_Lambda([Opacity] {
						return FLinearColor(1, 1, 1, Opacity());
					})]];
		if (!Caption.IsEmpty())
			Stack->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6)[Label(Caption)];
		Add(Position, SNew(SOverlay).Tag(WidgetTag).Visibility_Lambda([Opacity] {
				return Opacity() > 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden;
			})
			+ SOverlay::Slot()[SNew(SBoardDashedFrame).Opacity_Lambda(Opacity)
				.Highlighted_Lambda([this,bCenterSlot,ExtraSlot]{
					return bCenterSlot ? ShowsMiddlePreview() : ExtraSlot != EOpenSlot::None && ExtraSlot == HoveredExtraSlot;
				})
				.Available_Lambda([this,bCenterSlot]{ return bCenterSlot && ShowsMiddleTarget(); })]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Stack]);
	};
	const auto PlaceExtraCard = [&](FPlacement Position, EOpenSlot Slot, int32 MaterialIndex) {
		const auto& Material = Materials[MaterialIndex];
		const auto CardRect = [Position, Art = Material.Art] {
			return FitCard(Position(), Art);
		};
		const auto Face = MakeCard(Material.Art, Material.Title, false, {}, TAttribute<float>::CreateLambda([this, Slot] {
			return LandingExtraSlot == Slot ? ExtraCardLanding.GetLerp() : 1.f;
		}));
		Face->SetTag(FName(*FString::Printf(TEXT("BellExtraMaterial_%d"), MaterialIndex)));
		OccupiedCardRects.Add(CardRect);
		Add(CardRect, SNew(SButton)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.ContentPadding(0).HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand)
			.OnClicked_Lambda([this, Slot] {
				SelectedCard = INDEX_NONE;
				SelectedExtraCard = Slot;
				AnimateExtraLayout(OpenSlot);
				return FReply::Handled();
			})
			[Face]);
		Add(Position, SNew(SBoardDashedFrame).Visibility(EVisibility::HitTestInvisible).Opacity_Lambda([this, Slot] {
			return HoveredExtraSlot == Slot ? 1.f : 0.f;
		}).Highlighted(true));
	};
	const auto CloseSlot = [&](FPlacement Position, FName WidgetTag, int32 Owner = INDEX_NONE,
		EOpenSlot ExtraOwner = EOpenSlot::None) {
		Add([Position] {
			const FBox2D Slot = Position();
			const FVector2D TopRight(Slot.Max.X, Slot.Min.Y);
			return FBox2D(TopRight + FVector2D(-42, 4), TopRight + FVector2D(-6, 40));
		}, SNew(SButton).Tag(WidgetTag)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.Cursor(EMouseCursor::Hand).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(0)
			.AccessibleText(NSLOCTEXT("ArchiveBell", "CloseSlot", "收起槽位"))
			.OnClicked_Lambda([this, Owner, ExtraOwner] {
				SelectedCard = Owner;
				SelectedExtraCard = ExtraOwner;
				return SetOpenSlot(EOpenSlot::None);
			})
			[SNew(STextBlock).Text(FText::FromString(TEXT("×")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 25))
				.ColorAndOpacity(FLinearColor::FromSRGBColor(FColor(213, 160, 93)))]);
	};
	using FCoord = TFunction<double()>;
	auto Arrow = [&](FCoord Left, FCoord Right, TAttribute<EVisibility> Visibility = EVisibility::HitTestInvisible,
		FCoord CenterY = {}) {
		if (!CenterY)
			CenterY = [Baseline]{ return Baseline; };
		Add([Left, Right, CenterY] {
			const double EndX = Right() - BoardArrowTipClearance - BoardArrowShaftInset;
			return FBox2D({FMath::Min(Left() + 4., EndX - 1.), CenterY() - 3.}, {EndX, CenterY() + 3.});
		}, SNew(SBoardArrowShaft).Visibility(Visibility));
		Add([Right, CenterY]{
			const double EndX = Right() - BoardArrowTipClearance;
			return FBox2D({EndX - BoardArrowHeadSize.X, CenterY() - BoardArrowHeadSize.Y * .5},
				{EndX, CenterY() + BoardArrowHeadSize.Y * .5});
		}, SNew(SImage).Image(ShortArrowArt.Get()).ColorAndOpacity(ShortArrowTint).Visibility(Visibility));
	};
	const auto Core = [Rect,CenterCard,bHasEvent]{ return bHasEvent ? CenterCard() : Rect(Middle); };
	const auto Endpoint = [Rect](EItem Item) {
		const FBox2D Original = Rect(Item);
		const FVector2D Half = Original.GetSize() * (.5 * OpeningEndpointScale);
		return FBox2D(Original.GetCenter() - Half, Original.GetCenter() + Half);
	};
	OccupiedCardRects.Add([Endpoint]{ return Endpoint(Start); });
	OccupiedCardRects.Add([Endpoint]{ return Endpoint(End); });
	OccupiedCardRects.Add([Rect]{ return Rect(Future); });
	if (bHasEvent)
		OccupiedCardRects.Add(Core);
	{
		const auto AddMainlineMarker = [&](FCoord Left, FCoord Right, FName WidgetTag, EOpenSlot Slot, EItem Owner) {
			const bool bOpen = OpenSlot == Slot;
			const int32* Filled = Entry.ExtraMaterials.Find(Slot);
			if (Entry.bSealed && !Filled)
			{
				Arrow(Left, Right);
				return;
			}
			const auto Radius = [this, Slot, bShowCardOrSlot = bOpen || Filled != nullptr] {
				const FVector Extra = ExtraLayout();
				const double AddedWidth = Slot == EOpenSlot::BeforeEvent ? Extra.X : Extra.Y;
				return (MainlinePlusDiameter + (bShowCardOrSlot ? AddedWidth : 0.)) * .5;
			};
			const auto Center = [Left, Right]{ return (Left() + Right()) * .5; };
			const auto ShowButton = [this, Owner] {
				return SelectedCard == Owner || SelectedCard == Middle;
			};
			const bool bShowCardOrSlot = bOpen || Filled != nullptr;
			const auto DrawSplit = TAttribute<EVisibility>::CreateLambda([ShowButton, bShowCardOrSlot] {
				return bShowCardOrSlot || ShowButton() ? EVisibility::HitTestInvisible : EVisibility::Hidden;
			});
			if (!bShowCardOrSlot)
				Arrow(Left, Right, TAttribute<EVisibility>::CreateLambda([ShowButton] {
					return ShowButton() ? EVisibility::Hidden : EVisibility::HitTestInvisible;
				}));
			Arrow(Left, [Center, Radius]{ return Center() - Radius(); }, DrawSplit);
			Arrow([Center, Radius]{ return Center() + Radius(); }, Right, DrawSplit);
			if (bOpen || Filled)
			{
				const auto Position = [this, Center, Baseline, Radius] {
					const FVector2D Point(Center(), Baseline);
					const FVector2D SlotSize = MainlineRects[Middle].GetSize();
					const double HalfWidth = Radius();
					const FVector2D Half(HalfWidth, HalfWidth * SlotSize.Y / SlotSize.X);
					return FBox2D(Point - Half, Point + Half);
				};
				ExtraDropRects.Add(Slot, Position);
				if (Filled)
					PlaceExtraCard(Position, Slot, *Filled);
				else
				{
					Guide(Position, TEXT("BellInlineEventGuide"), FString(), false, false, Slot);
					CloseSlot(Position, TEXT("BellCloseInlineEventSlot"), ShowButton() ? SelectedCard : Owner);
				}
				return;
			}
			const auto Button = SNew(SButton).Tag(WidgetTag).ButtonStyle(&AddEventStyle).ContentPadding(0)
				.ButtonColorAndOpacity_Lambda([this, Slot] {
					return FLinearColor(1, 1, 1, InlineGapReveal(Slot == EOpenSlot::BeforeEvent));
				})
				.Visibility_Lambda([ShowButton]{ return ShowButton() ? EVisibility::Visible : EVisibility::Hidden; })
				.Cursor(EMouseCursor::Hand).OnClicked_Lambda([this, Slot]{ return SetOpenSlot(Slot); });
			BranchButtons.Add(Button);
			Add([Center, Baseline, Radius] {
				const FVector2D Point(Center(), Baseline);
				return FBox2D(Point - FVector2D(Radius()), Point + FVector2D(Radius()));
			}, Button);
		};
		if (bHasEvent)
		{
			AddMainlineMarker([Endpoint]{ return Endpoint(Start).Max.X; }, [Core]{ return Core().Min.X; },
				TEXT("BellBeforeEventPlus"), EOpenSlot::BeforeEvent, Start);
			AddMainlineMarker([Core]{ return Core().Max.X; }, [Endpoint]{ return Endpoint(End).Min.X; },
				TEXT("BellAfterEventPlus"), EOpenSlot::AfterEvent, End);
		}
		Arrow([Endpoint]{ return Endpoint(End).Max.X; }, [Rect]{ return Rect(Future).Min.X; });
	}
	if (!bHasEvent && !bShowAddEvent)
	{
		Arrow([Endpoint]{return Endpoint(Start).Max.X;}, [Core]{return Core().Min.X;});
		Arrow([Core]{return Core().Max.X;}, [Endpoint]{return Endpoint(End).Min.X;});
	}
	else if (!bHasEvent)
	{
		constexpr double Radius = MainlinePlusDiameter * .5;
		const auto Center = [Rect]{ return Rect(Middle).GetCenter(); };
		Arrow([Endpoint]{ return Endpoint(Start).Max.X; }, [Center]{ return Center().X - Radius; });
		Arrow([Center]{ return Center().X + Radius; }, [Endpoint]{ return Endpoint(End).Min.X; });
		Add([Center]{ const FVector2D Point = Center(); return FBox2D(Point - FVector2D(Radius), Point + FVector2D(Radius)); },
			SNew(SButton).Tag(TEXT("BellOpenEventSlot")).ButtonStyle(&AddEventStyle)
			.Cursor(EMouseCursor::Hand).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(0)
			.AccessibleText(NSLOCTEXT("ArchiveBell", "OpenEventSlot", "添加一段经过"))
			.OnClicked_Lambda([this]{ return SetOpenSlot(EOpenSlot::Middle); }));
	}

	const auto SelectableCard = [this](EItem Item, const TSharedRef<SWidget>& Face) {
		const FName SurfaceTags[] = {TEXT("BellCardStart"), TEXT("BellCardMiddle"), TEXT("BellCardEnd")};
		const FName CornerTags[] = {TEXT("BellSelectedStart"), TEXT("BellSelectedMiddle"), TEXT("BellSelectedEnd")};
		const auto CornerOpacity = [this, Item]{ return MainlineCardFeedback[Item].Hover; };
		const auto Surface = SNew(SOverlay).Tag(SurfaceTags[Item]).Visibility(EVisibility::Visible)
			+ SOverlay::Slot()[Face]
			+ SOverlay::Slot()
				[SNew(SBellSelectionCorners).Tag(CornerTags[Item]).Brush(CardHoverCornerArt.Get())
					.Opacity_Lambda(CornerOpacity)
					.Visibility_Lambda([CornerOpacity] {
						return CornerOpacity() > 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden;
					})];
		Surface->SetCursor(Item == Middle && !Entries[Day].bSealed ? EMouseCursor::GrabHand : EMouseCursor::Hand);
		Surface->SetRenderTransformPivot(FVector2D(.5, .5));
		Surface->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([this, Item] {
			const float BaseScale = Item == Middle ? 1.f : float(OpeningEndpointScale);
			const float PressScale = 1.f - .015f * MainlineCardFeedback[Item].Press;
			return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FScale2D(BaseScale * PressScale)));
		}));
		MainlineCardFeedback[Item].Surface = Surface;
		return Surface;
	};
	const auto PlaceEndpoint = [&](EItem Item, const TCHAR* Title) {
		// The preview keeps the left mark red and changes the right mark as the line expands.
		const auto Review = TAttribute<float>::CreateLambda([this, Item] {
			return FMath::Lerp(CardHasRedMark(Item, false) ? 0.f : 1.f,
				CardHasRedMark(Item, true) ? 0.f : 1.f, Expansion.GetLerp());
		});
		const auto Face = MakeCard(2, Title, false, Review);
		Add([Rect, Item]{ return Rect(Item); }, SelectableCard(Item, Face));
	};
	PlaceEndpoint(Start, TEXT("夜里响起\n两声钟响"));
	PlaceEndpoint(End, TEXT("守夜人发现\n门锁异常"));
	if (bHasEvent && (Entry.bHasWitness || (bShowWitnessEntry && !Entry.bSealed)))
	{
		const bool bShowQuestion = OpenSlot != EOpenSlot::LegacyWitness && !Entry.bHasWitness;
		const auto Slot = [this]{ return WitnessSlot(); };
		const auto Question = [Slot] {
			const FBox2D Target = Slot();
			const FVector2D Center(Target.GetCenter().X, Target.Max.Y);
			return FBox2D(Center - FVector2D(WitnessQuestionDiameter * .5), Center + FVector2D(WitnessQuestionDiameter * .5));
		};
		Add([Endpoint, Slot, Question, bShowQuestion] {
			const FBox2D StartFace = Endpoint(Start);
			const FBox2D Marker = Question();
			const FVector2D End = bShowQuestion ? FVector2D(Marker.Max.X, Marker.Min.Y)
				: FVector2D(Slot().GetCenter().X, Slot().Max.Y);
			return FBox2D({StartFace.GetCenter().X, End.Y}, {End.X, StartFace.Min.Y + 1.});
		}, SNew(SBellWitnessBranch).DrawRing(bShowQuestion));
		if (bShowQuestion)
		{
			Add(Question, SNew(SButton).Tag(TEXT("BellWitnessQuestion"))
				.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
				.Cursor(EMouseCursor::Hand).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(0)
				.OnClicked_Lambda([this]{ return SetOpenSlot(EOpenSlot::LegacyWitness); })
				[SNew(STextBlock).Text(FText::FromString(TEXT("?")))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 29))
					.ColorAndOpacity(ArrowCopper)]);
		}
		else if (Entry.bHasWitness)
		{
			Add(Slot, MakeCard(2, Materials[BellWitnessMaterial].Title));
		}
		else
		{
			Guide(Slot, TEXT("BellWitnessGuide"), FString(), false, false);
		}
	}
	Guide([Rect]{ return Rect(Future); }, NAME_None, TEXT("后续发展"), false, true);
	if (!bHasEvent && OpenSlot == EOpenSlot::Middle && !Entry.bSealed)
	{
		Guide([Rect]{ return Rect(Middle); }, TEXT("BellInitialMiddleGuide"), FString(), true, false);
		CloseSlot([Rect]{ return Rect(Middle); }, TEXT("BellCloseEventSlot"));
	}
	else if (bHasEvent)
	{
		Guide([Rect]{ return Rect(Middle); }, TEXT("BellLiftedMiddleGuide"), FString(), true, false);
		const auto& Material = Materials[Entry.MiddleMaterial];
		const auto Face = MakeCard(Material.Art, Material.Title, true, Material.Art == 1 ? TAttribute<float>(1.f) : TAttribute<float>());
		Face->SetTag(FName(*FString::Printf(TEXT("BellMaterial_%d"), Entry.MiddleMaterial)));
		PlacedMiddleCard = Face;
		Add([Core, Art = Material.Art]{ return FitCard(Core(), Art); }, SNew(SBox)
			.Visibility_Lambda([this] {
				return IsDraggingPlacedMiddle() ? EVisibility::Hidden : EVisibility::Visible;
			})
			[SelectableCard(Middle, Face)]);
	}
	const auto AddBranch = [&](int32 Owner, EOpenSlot ExtraOwner, int32 Direction, FName ButtonTag,
		EOpenSlot Slot, FPlacement CardRect) {
		const bool bChild = ExtraOwner != EOpenSlot::None;
		const FVector2D SlotSize = bChild ? FVector2D(168., 124.) : FVector2D(BranchSlotWidth, BranchSlotHeight);
		const auto Anchor = [CardRect, Direction] {
			const auto Card = CardRect();
			if (Direction == 0)
				return FVector2D(Card.Max.X, Card.GetCenter().Y);
			return FVector2D(Card.GetCenter().X, Direction < 0 ? Card.Min.Y : Card.Max.Y);
		};
		const FVector2D Reach(Direction == 0 ? 128. : bChild ? 118. : BranchSlotAdvance,
			Direction * (bChild ? 112. : BranchSlotRise));
		const auto CurveEnd = [Anchor, Reach]{ return Anchor() + Reach; };
		const auto Position = [CurveEnd, SlotSize] {
			const FVector2D EndPoint = CurveEnd();
			const FVector2D Min(EndPoint.X, EndPoint.Y - SlotSize.Y * .5);
			return FBox2D(Min, Min + SlotSize);
		};
		BranchCandidates.Add(Slot, Position);
		const auto CanOpen = [this, CardRect, Position, Anchor, CurveEnd, Direction] {
			return CanOpenBranch(CardRect(), Position(), Anchor(), CurveEnd(), Direction == 0);
		};
		const int32* Filled = Entry.ExtraMaterials.Find(Slot);
		if (OpenSlot == Slot || Filled)
		{
			if (Direction == 0)
				Arrow([Anchor]{ return Anchor().X; }, [CurveEnd]{ return CurveEnd().X; },
					EVisibility::HitTestInvisible, [Anchor]{ return Anchor().Y; });
			else
			{
				Add([Anchor, CurveEnd] {
					FBox2D Bounds(ForceInit);
					Bounds += Anchor();
					Bounds += CurveEnd();
					return Bounds;
				}, SNew(SBellWitnessBranch).DrawRing(false).FlipY(Direction > 0).ArrowBrush(ShortArrowArt.Get())
					.Opacity_Lambda([this, bFilled = Filled != nullptr]{ return bFilled ? 1.f : ExtraSlotReveal.GetLerp(); }));
			}
			ExtraDropRects.Add(Slot, Position);
			if (Filled)
				PlaceExtraCard(Position, Slot, *Filled);
			else
			{
				Guide(Position, TEXT("BellBranchSlotGuide"), FString(), false, false, Slot);
				CloseSlot(Position, TEXT("BellCloseBranchSlot"), Owner, ExtraOwner);
			}
			return;
		}
		if (Entry.bSealed)
			return;

		const auto IsSelected = [this, Owner, ExtraOwner, bChild] {
			return bChild ? SelectedExtraCard == ExtraOwner
				: SelectedCard == Owner && !(Owner == ArchiveBoardLayout::Middle && IsDraggingPlacedMiddle());
		};
		const auto IsAvailable = [IsSelected, CanOpen]{ return IsSelected() && CanOpen(); };
		constexpr double Stem = 75.;
		const auto ConnectorVisibility = TAttribute<EVisibility>::CreateLambda([IsAvailable] {
			return IsAvailable() ? EVisibility::HitTestInvisible : EVisibility::Hidden;
		});
		if (Direction == 0)
			Arrow([Anchor]{ return Anchor().X; }, [Anchor]{ return Anchor().X + Stem; },
				ConnectorVisibility, [Anchor]{ return Anchor().Y; });
		else
		{
			Add([Anchor, Direction] {
				const FVector2D Top = Anchor() + FVector2D(-3., Direction < 0 ? 4. - Stem : 4.);
				return FBox2D(Top, Top + FVector2D(6., Stem - 8.));
			}, SNew(SBoardArrowShaft).Vertical(true).Visibility(ConnectorVisibility));
		}
		const auto Button = SNew(SButton).Tag(ButtonTag)
			.ButtonStyle(&AddEventStyle).ContentPadding(0).Cursor(EMouseCursor::Hand)
			.ButtonColorAndOpacity_Lambda([this, Owner, bChild] {
				return FLinearColor(1, 1, 1, bChild ? 1.f : MainlineCardFeedback[Owner].BranchOpacity);
			})
			.Visibility_Lambda([IsAvailable]{ return IsAvailable() ? EVisibility::Visible : EVisibility::Hidden; })
			.OnClicked_Lambda([this, Owner, ExtraOwner, Slot, CanOpen] {
				if (!CanOpen())
					return FReply::Handled();
				SelectedCard = Owner;
				SelectedExtraCard = ExtraOwner;
				return SetOpenSlot(Slot);
			});
		BranchButtons.Add(Button);
		Add([Anchor, Direction] {
			const double Radius = MainlinePlusDiameter * .5;
			const double Distance = Stem + Radius;
			const FVector2D Center = Anchor() + FVector2D(Direction == 0 ? Distance : 0., Direction * Distance);
			return FBox2D(Center - FVector2D(Radius), Center + FVector2D(Radius));
		}, Button);
	};
	AddBranch(Start, EOpenSlot::None, -1, TEXT("BellStartBranchQuestion"), EOpenSlot::StartQuestion,
		[Endpoint]{ return Endpoint(Start); });
	AddBranch(Start, EOpenSlot::None, 1, TEXT("BellStartBranchAlert"), EOpenSlot::StartAlert,
		[Endpoint]{ return Endpoint(Start); });
	if (bHasEvent)
	{
		AddBranch(Middle, EOpenSlot::None, -1, TEXT("BellBranchQuestion"), EOpenSlot::EventQuestion, Core);
		AddBranch(Middle, EOpenSlot::None, 1, TEXT("BellMiddleBranchBelow"), EOpenSlot::EventBelow, Core);
	}
	AddBranch(End, EOpenSlot::None, -1, TEXT("BellEndBranchAbove"), EOpenSlot::EndAbove,
		[Endpoint]{ return Endpoint(End); });
	AddBranch(End, EOpenSlot::None, 1, TEXT("BellEndBranchAlert"), EOpenSlot::EndAlert,
		[Endpoint]{ return Endpoint(End); });

	for (const EOpenSlot Parent : {EOpenSlot::BeforeEvent, EOpenSlot::AfterEvent,
		EOpenSlot::StartQuestion, EOpenSlot::StartAlert, EOpenSlot::EventQuestion, EOpenSlot::EventBelow,
		EOpenSlot::EndAbove, EOpenSlot::EndAlert})
	{
		const int32* Index = Entry.ExtraMaterials.Find(Parent);
		const auto* ParentRect = ExtraDropRects.Find(Parent);
		if (!Index || !ParentRect)
			continue;
		const auto ParentFace = [Rect = *ParentRect, Art = Materials[*Index].Art]{ return FitCard(Rect(), Art); };
		const bool bUpper = Parent == EOpenSlot::StartQuestion || Parent == EOpenSlot::EventQuestion || Parent == EOpenSlot::EndAbove;
		const bool bLower = Parent == EOpenSlot::StartAlert || Parent == EOpenSlot::EventBelow || Parent == EOpenSlot::EndAlert;
		for (const int32 Direction : {-1, 0, 1})
		{
			if ((bUpper && Direction == 1) || (bLower && Direction == -1) || (!bUpper && !bLower && Direction == 0))
				continue;
			const auto Child = EOpenSlot(int32(EOpenSlot::FirstChild) + int32(Parent) * 3 + Direction + 1);
			const FName ChildTag(*FString::Printf(TEXT("BellChildPlus_%d_%d"), int32(Parent), Direction));
			AddBranch(INDEX_NONE, Parent, Direction, ChildTag, Child, ParentFace);
		}
	}
	const auto PreviewArt = [this]{ return MiddlePreviewMaterial == INDEX_NONE ? 1 : Materials[MiddlePreviewMaterial].Art; };
	Add([CenterCard, PreviewArt]{ return FitCard(CenterCard(), PreviewArt()); },
		SNew(SImage).Tag(TEXT("BellMiddlePreview")).Image_Lambda([this, PreviewArt]{ return CardArt[PreviewArt()].Get(); })
		.ColorAndOpacity_Lambda([this]{ return FLinearColor(1,1,1,MiddlePreviewOpacity * MiddlePreviewBlend()); })
		.Visibility_Lambda([this]{ return ShowsMiddlePreview() || MiddlePreviewBlend() > 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden; }));
}

void SArchiveBellPreview::Book()
{
	FEntry& E = Entries[Day];
	BeginPage(Day == 0 ? TEXT("第三日 · 我的记录") : TEXT("第五日 · 我的续记"));
	if (E.MiddleMaterial != INDEX_NONE)
		Text(FString(Materials[E.MiddleMaterial].Title).Replace(TEXT("\n"), TEXT("")), 20);
	if (E.bHasWitness) Text(TEXT("商人说，他在后巷听见了两声钟响。"), 20);
	for (const FString& P : E.Paragraphs) Text(P);
	auto Write = [this](FString Sentence){
		Button(Sentence, [this, Sentence]{ Entries[Day].Paragraphs.Add(Sentence); Book(); });
	};
	if (E.bSealed)
	{
		Text(TEXT("已封存"));
		if (Entries.Num() == 1) Button(TEXT("预览第五日的新进展"), [this]{ FEntry Next; Next.MiddleMaterial = Entries[0].MiddleMaterial; Entries.Add(MoveTemp(Next)); Day = 1; Dates(); });
	}
	else
	{
		if (E.Paragraphs.IsEmpty())
		{
			Text(TEXT("如何起笔？"));
			Write(TEXT("昨夜，后巷传来两声钟响。守夜人随后发现钟楼门锁有异。"));
			Write(TEXT("我先记下手头的见闻。至于钟声从哪里来，我还没有把握。"));
		}
		else if (E.Paragraphs.Num() == 1)
		{
			Text(TEXT("想到这里，我又记下一笔……"));
			Write(TEXT("这番解释说得通，我暂且把它留在页边。"));
			Write(TEXT("听见钟声的人没有看见钟绳。我还想听听别人的说法。"));
		}
		else Button(TEXT("封存当日记录"), [this]{ Entries[Day].bSealed = true; Book(); });
		if (!E.Paragraphs.IsEmpty()) Button(TEXT("撤回上一笔"), [this]{ Entries[Day].Paragraphs.Pop(); Book(); });
		Button(TEXT("返回整理板"), [this]{ Board(); });
	}
	if (Entries.Num() > 1) Button(TEXT("返回日期总览"), [this]{ Dates(); });
}





