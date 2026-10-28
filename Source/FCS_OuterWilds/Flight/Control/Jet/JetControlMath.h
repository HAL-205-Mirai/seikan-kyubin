#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/Jet/JetControlParams.h"
#include "Flight/Control/ShipFlightParams.h"
#include "JetControlMath.generated.h"

/** Jet-mode action values as read from Enhanced Input, before any shaping. */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FJetRawInput
{
	GENERATED_BODY()

	/** + = nose up (S / stick pulled back). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Pitch = 0.f;

	/** + = roll right (D / stick right). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Roll = 0.f;

	/** + = yaw right (E / RB). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Yaw = 0.f;

	/** + = throttle up (Shift / RT), - = throttle down (Ctrl / LT). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Throttle = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bAfterburner = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bAutoLevel = false;

	/** Right mouse button held: the mouse turns the view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bFreeLook = false;

	/** Mouse delta this frame: X = right, Y = up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D Look = FVector2D::ZeroVector;

	/** Right stick: X = right, Y = up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D LookStick = FVector2D::ZeroVector;
};

/** Jet flight input after deadzones and curves. */
struct FJetInput
{
	/** Each in [-1, 1]: + = nose up, roll right, yaw right. */
	float Pitch = 0.f;
	float Roll = 0.f;
	float Yaw = 0.f;
	/** Throttle change command in [-1, 1]. */
	float ThrottleInput = 0.f;
	bool bAfterburner = false;
	bool bAutoLevel = false;
};

/** What the physics thread flies each step in Jet mode. */
struct FJetCommand
{
	/** Each in [-1, 1]: + = nose up, roll right, yaw right. */
	float Pitch = 0.f;
	float Roll = 0.f;
	float Yaw = 0.f;
	/** Throttle setting in [0, 1]. */
	float Throttle = 0.f;
	bool bAfterburner = false;
	bool bAutoLevel = false;
};

/** Pure Jet-mode flight math (Battlefield 6-style energy model): no UObjects, safe to call from the physics thread. */
namespace JetMath
{
	/** Sticks through FlightMath::ShapeAxis with the shared stick tuning; the throttle through the trigger deadzone. */
	FCS_OUTERWILDS_API FJetInput ShapeInput(const FJetRawInput& Raw, const FShipFlightParams& P);

	/** Throttle setting after Dt seconds of ThrottleInput, clamped to [0, 1]; held when the input is zero. */
	FCS_OUTERWILDS_API float UpdateThrottle(float Throttle, float ThrottleInput, float Dt, const FJetControlParams& J);

	/** Throttle whose level-flight speed is ForwardSpeedMs (used on entering Jet mode). */
	FCS_OUTERWILDS_API float ThrottleForSpeed(double ForwardSpeedMs, const FJetControlParams& J);

	/** Quadratic drag coefficient, 1/m: full throttle levels off at LevelTopSpeed. */
	FCS_OUTERWILDS_API double DragCoefficient(const FJetControlParams& J);

	/** Thrust along the nose, m/s^2. */
	FCS_OUTERWILDS_API double ThrustAccel(float Throttle, bool bAfterburner, const FJetControlParams& J);

	/** Most lift acceleration available at this speed, m/s^2. */
	FCS_OUTERWILDS_API double LiftCap(double SpeedMs, const FJetControlParams& J);

	/**
	 * Thrust + drag + lift in world space, m/s^2 (gravity itself is not included). Nose is the control-frame
	 * forward vector, VelocityMs the body velocity, GravityMs2 the gravity acceleration the body feels.
	 * Dt is the integration step, s: drag never removes more than the current speed in one step, since explicit
	 * quadratic drag diverges once the drag coefficient times speed exceeds 2 / Dt.
	 */
	FCS_OUTERWILDS_API FVector ControlAccelWorld(const FVector& Nose, const FVector& VelocityMs, const FVector& GravityMs2, const FJetCommand& Cmd, const FJetControlParams& J, float Dt);

	/** The full Jet translation law: gravity plus ControlAccelWorld, cm/s^2, for a body velocity in cm/s and a step of Dt seconds. */
	FCS_OUTERWILDS_API FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, bool bGravity, const FJetCommand& Cmd, const FJetControlParams& J, const FShipFlightParams& P, float Dt);

	/** Speed-dependent turn factor in [MinTurnFactor, 1]: peaks at CornerSpeed, falls linearly below it and as 1/speed above it. */
	FCS_OUTERWILDS_API double TurnFactor(double SpeedMs, const FJetControlParams& J);

	/** Max pilot rates at this speed, deg/s (X = roll, Y = pitch, Z = yaw; FlightMath's pilot convention). */
	FCS_OUTERWILDS_API FVector MaxPilotRates(double SpeedMs, const FJetControlParams& J);

	/** Commanded pilot rates: input times MaxPilotRates, with pitch and roll replaced by FCS_Jet's level-off law while auto-leveling. */
	FCS_OUTERWILDS_API FVector TargetPilotRates(const FJetCommand& Cmd, const FQuat& ControlWorld, double SpeedMs, const FJetControlParams& J);

	/** The Jet rotation law: world angular acceleration (rad/s^2) for a world angular velocity (rad/s). */
	FCS_OUTERWILDS_API FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, double SpeedMs, const FJetCommand& Cmd, const FJetControlParams& J);

	/** True once the (shaped) right stick is deflected past StickLookEngageThreshold. */
	FCS_OUTERWILDS_API bool IsStickLooking(const FVector2D& Stick, const FJetControlParams& J);

	/** Free-look offset (deg; X = yaw right, Y = pitch up) after one frame, or eased back to centre when not looking. */
	FCS_OUTERWILDS_API FVector2D UpdateFreeLook(const FVector2D& Offset, const FVector2D& MouseDelta, const FVector2D& Stick, bool bLooking, float Dt, const FJetControlParams& J);

	/** Spring-arm relative rotation: the free-look offset on top of the arm's MeshYawOffsetDeg yaw. */
	FCS_OUTERWILDS_API FRotator ArmRotation(const FVector2D& FreeLookOffset, float MeshYawOffsetDeg);

	/** Field of view after one frame, easing toward BaseFOV (+ AfterburnerFOVBonus while the afterburner is lit). */
	FCS_OUTERWILDS_API float UpdateFOV(float CurrentFOV, bool bAfterburner, float Dt, const FJetControlParams& J);
}
