#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Curves/CurveFloat.h"
#include "SKKBHudWidget.generated.h"

class USKKBSpeedMeterViewModel;
class USKKBSpeedMeterWidget;
class UViewFlowTiltBox;

namespace SKKBHudTilt
{
	/** The tilt box perspective for a field of view in degrees across the speed meter's 560-unit reference box. */
	SEIKANKYUBIN_API float PerspectiveForFov(float FovDegrees);
}

/** The new HUD layer. It owns the viewmodels, feeds them from the player's ship each tick and hands them to the child views. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USKKBHudWidget(const FObjectInitializer& ObjectInitializer);

	float GetMeterTiltFovAtSpeed(float SpeedMs) const;

	/** Sets the meter tilt's perspective for the speed and redraws the tilt. */
	void RefreshMeterTilt(float SpeedMs) const;

protected:
	/** The speed meter tilt's field of view in degrees by the ship's speed in m/s. A wider one makes the perspective stronger. */
	UPROPERTY(EditAnywhere, Category="Hud")
	FRuntimeFloatCurve MeterTiltFovBySpeed;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidget))
	TObjectPtr<USKKBSpeedMeterWidget> SpeedMeter;

	/** The box that leans the speed meter towards the screen centre. */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<UViewFlowTiltBox> MeterTilt;

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USKKBSpeedMeterViewModel> SpeedMeterViewModel;
};
