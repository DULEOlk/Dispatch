#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CompassWidget.generated.h"

class UImage;
class UPanelWidget;
class UWidget;

/** Runtime logic for the visual WBP_Compass layout. */
UCLASS()
class DISPATCH_API UCompassWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static float CalculateHorizontalOffset(
		float DirectionYaw, float PlayerYaw, float HalfWidth, float VisibleAngle, bool& bOutVisible);
	static float CalculateClampedMarkerOffset(
		float DirectionYaw, float PlayerYaw, float HalfWidth, float EdgeAngle);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Compass")
	TObjectPtr<UPanelWidget> CompassRootWidget;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Compass")
	TObjectPtr<UWidget> CompassTextWest;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Compass")
	TObjectPtr<UWidget> CompassTextSouth;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Compass")
	TObjectPtr<UWidget> CompassTextNorth;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Compass")
	TObjectPtr<UWidget> CompassTextEast;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Compass")
	TObjectPtr<UImage> ObjectiveMarkerImage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Layout", meta = (ClampMin = "0.0"))
	float CompassHalfWidth = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Layout", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float VisibleAngle = 120.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Layout", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float MarkerEdgeAngle = 120.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Layout", meta = (ClampMin = "0.0"))
	float CompassEdgePadding = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Direction Icons", meta = (ClampMin = "0.0"))
	float CardinalFadeInDuration = 0.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Direction Icons", meta = (ClampMin = "0.0"))
	float CardinalFadeOutDuration = 0.25f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Objective Marker", meta = (ClampMin = "0.0"))
	float MarkerFadeInDuration = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compass|Objective Marker", meta = (ClampMin = "0.0"))
	float MarkerFadeOutDuration = 0.25f;

private:
	void UpdateCardinal(UWidget* Widget, float DirectionYaw, float PlayerYaw, float DeltaTime);
	void UpdateObjectiveMarker(float PlayerYaw, float DeltaTime);
	void UpdateObjectiveMarkerVisibility(bool bShouldBeVisible, float DeltaTime);
	void UpdateWidgetFade(UWidget* Widget, bool bShouldBeVisible, float DeltaTime, float FadeInDuration, float FadeOutDuration) const;
	void CenterWidgetHorizontally(UWidget* Widget) const;
	float GetUsableHalfWidth(const UWidget* Widget) const;
};
