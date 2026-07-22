#include "Widget/CompassWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "GameFramework/Pawn.h"
#include "Engine/Texture2D.h"
#include "Story/Flow/StoryFlowBlueprintLibrary.h"
#include "Story/Navigation/StoryNavigationSubsystem.h"
#include "Story/StoryDirector.h"

float UCompassWidget::CalculateHorizontalOffset(
	const float DirectionYaw,
	const float PlayerYaw,
	const float HalfWidth,
	const float InVisibleAngle,
	bool& bOutVisible)
{
	const float SafeAngle = FMath::Max(1.0f, InVisibleAngle);
	const float DeltaYaw = FMath::UnwindDegrees(DirectionYaw - PlayerYaw);
	bOutVisible = FMath::Abs(DeltaYaw) <= SafeAngle;
	return FMath::GetMappedRangeValueClamped(
		FVector2D(-SafeAngle, SafeAngle), FVector2D(-HalfWidth, HalfWidth), DeltaYaw);
}

float UCompassWidget::CalculateClampedMarkerOffset(
	const float DirectionYaw,
	const float PlayerYaw,
	const float HalfWidth,
	const float EdgeAngle)
{
	bool bUnused = false;
	return CalculateHorizontalOffset(DirectionYaw, PlayerYaw, HalfWidth, EdgeAngle, bUnused);
}

void UCompassWidget::NativeConstruct()
{
	Super::NativeConstruct();
	CompassRootWidget = Cast<UPanelWidget>(WidgetTree->FindWidget(TEXT("CompassRoot")));
	CompassTextWest = WidgetTree->FindWidget(TEXT("Text_West"));
	CompassTextSouth = WidgetTree->FindWidget(TEXT("Text_South"));
	CompassTextNorth = WidgetTree->FindWidget(TEXT("Text_North"));
	CompassTextEast = WidgetTree->FindWidget(TEXT("Text_East"));
	ObjectiveMarkerImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_ObjectiveMarker")));

	if (ObjectiveMarkerImage)
	{
		CenterWidgetHorizontally(CompassTextWest);
		CenterWidgetHorizontally(CompassTextSouth);
		CenterWidgetHorizontally(CompassTextNorth);
		CenterWidgetHorizontally(CompassTextEast);
		CenterWidgetHorizontally(ObjectiveMarkerImage);
		ObjectiveMarkerImage->SetVisibility(ESlateVisibility::Collapsed);
		ObjectiveMarkerImage->SetRenderOpacity(0.0f);
		return;
	}

	if (!CompassRootWidget || !WidgetTree)
	{
		return;
	}

	ObjectiveMarkerImage = WidgetTree->ConstructWidget<UImage>(
		UImage::StaticClass(), TEXT("ObjectiveMarkerImage"));
	CompassRootWidget->AddChild(ObjectiveMarkerImage);
	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(ObjectiveMarkerImage->Slot))
	{
		CanvasSlot->SetAnchors(FAnchors(0.5f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CanvasSlot->SetPosition(FVector2D::ZeroVector);
		CanvasSlot->SetAutoSize(true);
	}

	if (UTexture2D* MarkerTexture = LoadObject<UTexture2D>(
		nullptr,
		TEXT("/Game/UI/Commission/Transparent_Buttons_Icons/15_Icon_Diamond_Gold.15_Icon_Diamond_Gold")))
	{
		ObjectiveMarkerImage->SetBrushFromTexture(MarkerTexture, true);
		ObjectiveMarkerImage->SetDesiredSizeOverride(FVector2D(24.0f, 24.0f));
	}
	CenterWidgetHorizontally(CompassTextWest);
	CenterWidgetHorizontally(CompassTextSouth);
	CenterWidgetHorizontally(CompassTextNorth);
	CenterWidgetHorizontally(CompassTextEast);
	CenterWidgetHorizontally(ObjectiveMarkerImage);
	ObjectiveMarkerImage->SetVisibility(ESlateVisibility::Collapsed);
	ObjectiveMarkerImage->SetRenderOpacity(0.0f);
}

void UCompassWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* Controller = GetOwningPlayer();
	if (!Controller)
	{
		UpdateObjectiveMarkerVisibility(false, InDeltaTime);
		return;
	}

	const float PlayerYaw = Controller->GetControlRotation().Yaw;
	UpdateCardinal(CompassTextNorth, 0.0f, PlayerYaw, InDeltaTime);
	UpdateCardinal(CompassTextEast, 90.0f, PlayerYaw, InDeltaTime);
	UpdateCardinal(CompassTextSouth, 180.0f, PlayerYaw, InDeltaTime);
	UpdateCardinal(CompassTextWest, -90.0f, PlayerYaw, InDeltaTime);
	UpdateObjectiveMarker(PlayerYaw, InDeltaTime);
}

void UCompassWidget::UpdateCardinal(
	UWidget* Widget,
	const float DirectionYaw,
	const float PlayerYaw,
	const float DeltaTime)
{
	if (!Widget)
	{
		return;
	}

	bool bVisible = false;
	const float Offset = CalculateHorizontalOffset(
		DirectionYaw, PlayerYaw, GetUsableHalfWidth(Widget), VisibleAngle, bVisible);
	Widget->SetRenderTranslation(FVector2D(Offset, 0.0f));
	UpdateWidgetFade(
		Widget,
		bVisible,
		DeltaTime,
		CardinalFadeInDuration,
		CardinalFadeOutDuration);
}

void UCompassWidget::UpdateObjectiveMarker(const float PlayerYaw, const float DeltaTime)
{
	if (!ObjectiveMarkerImage)
	{
		return;
	}

	const APawn* Pawn = GetOwningPlayerPawn();
	const AStoryDirector* Director = UStoryFlowBlueprintLibrary::GetStoryDirector(this);
	const FName TargetID = Director ? Director->GetObjectiveMarkerTarget() : NAME_None;
	const UWorld* World = GetWorld();
	const UStoryNavigationSubsystem* NavigationSubsystem = World
		? World->GetSubsystem<UStoryNavigationSubsystem>()
		: nullptr;
	FVector TargetLocation = FVector::ZeroVector;
	if (!Pawn || TargetID.IsNone() || !NavigationSubsystem
		|| !NavigationSubsystem->ResolveTargetLocation(TargetID, TargetLocation))
	{
		UpdateObjectiveMarkerVisibility(false, DeltaTime);
		return;
	}

	const FVector ToTarget = TargetLocation - Pawn->GetActorLocation();
	if (ToTarget.IsNearlyZero())
	{
		UpdateObjectiveMarkerVisibility(false, DeltaTime);
		return;
	}

	const float TargetYaw = ToTarget.Rotation().Yaw;
	const float Offset = CalculateClampedMarkerOffset(
		TargetYaw, PlayerYaw, GetUsableHalfWidth(ObjectiveMarkerImage), MarkerEdgeAngle);
	ObjectiveMarkerImage->SetRenderTranslation(FVector2D(Offset, 0.0f));
	UpdateObjectiveMarkerVisibility(true, DeltaTime);
}

void UCompassWidget::UpdateObjectiveMarkerVisibility(const bool bShouldBeVisible, const float DeltaTime)
{
	UpdateWidgetFade(
		ObjectiveMarkerImage,
		bShouldBeVisible,
		DeltaTime,
		MarkerFadeInDuration,
		MarkerFadeOutDuration);
}

void UCompassWidget::UpdateWidgetFade(
	UWidget* Widget,
	const bool bShouldBeVisible,
	const float DeltaTime,
	const float FadeInDuration,
	const float FadeOutDuration) const
{
	if (!Widget)
	{
		return;
	}

	const float TargetOpacity = bShouldBeVisible ? 1.0f : 0.0f;
	const float Duration = bShouldBeVisible ? FadeInDuration : FadeOutDuration;
	if (bShouldBeVisible)
	{
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	const float NewOpacity = Duration <= 0.0f
		? TargetOpacity
		: FMath::FInterpConstantTo(
			Widget->GetRenderOpacity(),
			TargetOpacity,
			DeltaTime,
			1.0f / Duration);
	Widget->SetRenderOpacity(NewOpacity);

	if (!bShouldBeVisible && NewOpacity <= KINDA_SMALL_NUMBER)
	{
		Widget->SetRenderOpacity(0.0f);
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UCompassWidget::CenterWidgetHorizontally(UWidget* Widget) const
{
	UCanvasPanelSlot* CanvasSlot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
	if (!CanvasSlot)
	{
		return;
	}
	FAnchors Anchors = CanvasSlot->GetAnchors();
	Anchors.Minimum.X = 0.5f;
	Anchors.Maximum.X = 0.5f;
	CanvasSlot->SetAnchors(Anchors);
	FVector2D Alignment = CanvasSlot->GetAlignment();
	Alignment.X = 0.5f;
	CanvasSlot->SetAlignment(Alignment);
	FVector2D Position = CanvasSlot->GetPosition();
	Position.X = 0.0f;
	CanvasSlot->SetPosition(Position);
}

float UCompassWidget::GetUsableHalfWidth(const UWidget* Widget) const
{
	if (!CompassRootWidget || !Widget)
	{
		return CompassHalfWidth;
	}
	const float RootWidth = CompassRootWidget->GetCachedGeometry().GetLocalSize().X;
	if (RootWidth <= 1.0f)
	{
		return CompassHalfWidth;
	}
	float WidgetWidth = Widget->GetCachedGeometry().GetLocalSize().X;
	if (WidgetWidth <= 1.0f)
	{
		WidgetWidth = Widget->GetDesiredSize().X;
	}
	return FMath::Max(0.0f, RootWidth * 0.5f - WidgetWidth * 0.5f - CompassEdgePadding);
}
