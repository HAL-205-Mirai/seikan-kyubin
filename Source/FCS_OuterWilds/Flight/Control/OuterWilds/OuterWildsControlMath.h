#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipFlightParams.h"
#include "OuterWildsControlMath.generated.h"

/** Outer Wilds-mode action values as read from Enhanced Input, before any shaping. */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FShipRawInput
{
	GENERATED_BODY()

	/** Left stick / WASD: X = right, Y = forward. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D Translate = FVector2D::ZeroVector;

	/** Right stick: X = yaw right, Y = pitch up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D Look = FVector2D::ZeroVector;

	/** Mouse delta this frame: X = right, Y = up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D LookMouse = FVector2D::ZeroVector;

	/** Right trigger / Space, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float ThrustUp = 0.f;

	/** Left trigger / Left Ctrl, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float ThrustDown = 0.f;

	/** +1 = roll right (right wing down), -1 = roll left. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Roll = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bAutoLevel = false;

	/** Brake key held: stop and hover (see OuterWildsMath::BrakeAccelWorld). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bBrake = false;
};

/** Outer Wilds-mode input after deadzones and curves. */
struct FShipInput
{
	/** X = right, Y = forward; inside the unit circle. */
	FVector2D Translate = FVector2D::ZeroVector;
	/** X = yaw right, Y = pitch up; each in [-1, 1]. */
	FVector2D Look = FVector2D::ZeroVector;
	/** +1 = full up thrust, -1 = full down thrust. */
	float Vertical = 0.f;
	/** +1 = roll right, -1 = roll left. */
	float Roll = 0.f;
	bool bAutoLevel = false;
	/** The brake flies the ship: the other fields are zero and bAutoLevel is on. */
	bool bBrake = false;
	/** Toggled by the player; when false the ship is in zero-g. */
	bool bGravity = true;
};

/**
 * Pure Outer Wilds-mode flight math (six-direction thrusters, rate-controlled rotation): no UObjects, safe to
 * call from the physics thread.
 */
namespace OuterWildsMath
{
	/** Deadzones and curves; while the brake is held, nothing but the brake and auto-level. */
	FCS_OUTERWILDS_API FShipInput ShapeInput(const FShipRawInput& Raw, const FShipFlightParams& P);

	/** Thrust acceleration in the control frame, m/s^2. */
	FCS_OUTERWILDS_API FVector ThrustAccelControl(const FShipInput& In, const FShipFlightParams& P);

	/** The control-frame thrust input (forward, right, up; each clamped to [-1, 1]) that gives AccelControl, m/s^2: ThrustAccelControl's inverse, for the gauge. */
	FCS_OUTERWILDS_API FVector ThrustInputForAccel(const FVector& AccelControl, const FShipFlightParams& P);

	/**
	 * The brake's thrust in world space, m/s^2 (gravity not included). Its own thrusters push against VelocityMs, BrakeGain
	 * per second of it up to BrakeAccel; with gravity on, the bottom thrusters carry the weight along the ship's up, up to
	 * UpAccel (nothing while the ship is on its side or upside down; auto-level rights it first).
	 */
	FCS_OUTERWILDS_API FVector BrakeAccelWorld(const FQuat& ControlWorld, const FVector& VelocityMs, bool bGravity, const FShipFlightParams& P);

	/** The full translation law: thrust (or the brake) plus gravity (when In.bGravity), cm/s^2, for a body velocity in cm/s. */
	FCS_OUTERWILDS_API FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, const FShipInput& In, const FShipFlightParams& P);

	/** Commanded pilot rates, deg/s: stick/roll input, with pitch and roll replaced while auto-leveling. */
	FCS_OUTERWILDS_API FVector TargetPilotRates(const FShipInput& In, const FQuat& ControlWorld, const FShipFlightParams& P);

	/** FlightMath::RateControl with the mode's RateGain and MaxAngularAccel; returns deg/s^2 in pilot convention. */
	FCS_OUTERWILDS_API FVector RateControl(const FVector& CurrentPilotRates, const FVector& TargetPilotRates, const FShipFlightParams& P);

	/** The full rotation law: world angular acceleration (rad/s^2) for a world angular velocity (rad/s). */
	FCS_OUTERWILDS_API FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FShipInput& In, const FShipFlightParams& P);
}
