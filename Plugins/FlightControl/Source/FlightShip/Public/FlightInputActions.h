#pragma once

#include "CoreMinimal.h"
#include "FlightInputActions.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * The flight's input action and mapping context assets (/FlightControl/Input): one action per control and the
 * mapping context that binds them to the gamepad and keyboard/mouse. Assigned on the ship's Blueprint; the assets
 * themselves are edited in the editor.
 */
USTRUCT(BlueprintType)
struct FLIGHTSHIP_API FFlightInputActions
{
	GENERATED_BODY()

	/** Axis1D, + = nose up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Pitch;

	/** Axis1D, + = turn right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Turn;

	/** Axis1D, 0..1: + = thrust (negative values are ignored). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Throttle;

	/** Boolean, held: full thrust. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ThrustButton;

	/** Boolean, held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Afterburner;

	/** Boolean, held: the handbrake (C / pad B). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Handbrake;

	/** Boolean, held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AutoLevel;

	/** Boolean, held: the mouse turns the view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FreeLook;

	/** Axis2D: mouse delta per frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Look;

	/** Axis2D: right stick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookStick;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> Context;

	/** True when every action and the context are assigned. */
	bool IsComplete() const
	{
		return Pitch && Turn && Throttle && ThrustButton && Afterburner && Handbrake && AutoLevel && FreeLook
			&& Look && LookStick && Context;
	}
};
