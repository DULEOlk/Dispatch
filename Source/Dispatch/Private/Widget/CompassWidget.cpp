#include "Widget/CompassWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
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
	CompassTextWest = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Text_West")));
	CompassTextSouth = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Text_South")));
	CompassTextNorth = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Text_North")));
	CompassTextEast = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Text_East")));
	ObjectiveMarkerImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("Image_ObjectiveMarker")));

	if (ObjectiveMarkerImage || !CompassRootWidget || !WidgetTree)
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
	ObjectiveMarkerImage->SetVisibility(ESlateVisibility::Collapsed);
}

void UCompassWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* Controller = GetOwningPlayer();
	if (!Controller)
	{
		if (ObjectiveMarkerImage) ObjectiveMarkerImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const float PlayerYaw = Controller->GetControlRotation().Yaw;
	UpdateCardinal(CompassTextNorth, 0.0f, PlayerYaw);
	UpdateCardinal(CompassTextEast, 90.0f, PlayerYaw);
	UpdateCardinal(CompassTextSouth, 180.0f, PlayerYaw);
	UpdateCardinal(CompassTextWest, -90.0f, PlayerYaw);
	UpdateObjectiveMarker(PlayerYaw);
}

void UCompassWidget::UpdateCardinal(UWidget* Widget, const float DirectionYaw, const float PlayerYaw) const
{
	if (!Widget)
	{
		return;
	}

	bool bVisible = false;
	const float Offset = CalculateHorizontalOffset(
		DirectionYaw, PlayerYaw, CompassHalfWidth, VisibleAngle, bVisible);
	Widget->SetRenderTranslation(FVector2D(Offset, 0.0f));
	Widget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UCompassWidget::UpdateObjectiveMarker(const float PlayerYaw)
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
		ObjectiveMarkerImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FVector ToTarget = TargetLocation - Pawn->GetActorLocation();
	if (ToTarget.IsNearlyZero())
	{
		ObjectiveMarkerImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const float TargetYaw = ToTarget.Rotation().Yaw;
	const float Offset = CalculateClampedMarkerOffset(
		TargetYaw, PlayerYaw, CompassHalfWidth, MarkerEdgeAngle);
	ObjectiveMarkerImage->SetRenderTranslation(FVector2D(Offset, 0.0f));
	ObjectiveMarkerImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}
