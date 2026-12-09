#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Curves/CurveFloat.h"
#include "Score/SKKBScoreComponent.h"
#include "UI/Hud/SKKBHudOrderFrame.h"
#include "SKKBHudWidget.generated.h"

class USKKBHudComboWidget;
class USKKBHudDestinationArrowWidget;
class USKKBHudMissionBarWidget;
class USKKBHudOrderTicketWidget;
class USKKBHudScoreViewModel;
class USKKBHudScoreWidget;
class USKKBHudTimeViewModel;
class USKKBHudWaypointLayerWidget;
class USKKBSpeedMeterViewModel;
class USKKBSpeedMeterWidget;
class UViewFlowTiltBox;
class ASKKBShipPawn;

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

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudScoreWidget> Score;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<UUserWidget> Time;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudComboWidget> Combo;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudOrderTicketWidget> OrderTicket;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudMissionBarWidget> MissionBar;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudWaypointLayerWidget> WaypointLayer;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudDestinationArrowWidget> DestinationArrow;

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void FeedCarriedOrder(const ASKKBShipPawn& Ship, float DeltaSeconds);

	FSKKBHudOrderTracker OrderTracker;

	/** Keeps the last carried order alive after the board drops it, so the tracker can read its final state. */
	UPROPERTY(Transient)
	TObjectPtr<const UDeliveryOrder> LastCarriedOrder;

	/** The tick's one drain of the score queue: this widget is the queue's only reader, and later components read the notices from here. */
	FSKKBScoreDrain LastScoreDrain;

	UPROPERTY(Transient)
	TObjectPtr<USKKBSpeedMeterViewModel> SpeedMeterViewModel;

	UPROPERTY(Transient)
	TObjectPtr<USKKBHudScoreViewModel> ScoreViewModel;

	UPROPERTY(Transient)
	TObjectPtr<USKKBHudTimeViewModel> TimeViewModel;
};
