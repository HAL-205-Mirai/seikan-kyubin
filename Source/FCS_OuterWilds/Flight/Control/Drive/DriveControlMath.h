#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/Drive/DriveControlParams.h"
#include "Flight/Control/Jet/JetControlMath.h"
#include "Flight/Control/ShipFlightParams.h"
#include "DriveControlMath.generated.h"

/** Drive-mode action values as read from Enhanced Input, before any shaping. */
USTRUCT(BlueprintType)
struct FCS_OUTERWILDS_API FDriveRawInput
{
	GENERATED_BODY()

	/** Left stick / WASD: X = turn right, Y = forward. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D Move = FVector2D::ZeroVector;

	/** Right stick: X = right, Y = up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D Look = FVector2D::ZeroVector;

	/** Mouse delta this frame: X = right, Y = up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	FVector2D LookMouse = FVector2D::ZeroVector;

	/** + = throttle up (Shift / RT), - = throttle down (Ctrl / LT). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Throttle = 0.f;

    /** Direct RT and independent right-stick camera in the arcade gamepad layout. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") bool bArcadeGamepad=false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bAfterburner = false;
};

/** What the physics thread flies each step in Drive mode, next to the Jet command's throttle and afterburner. */
struct FDriveCommand
{
	/** In [-1, 1]: + = turn right. */
	float Turn = 0.f;
	/** In [-1, 1]: + = thrust forward, - = brake / reverse. */
	float Thrust = 0.f;
	/** Each in [-1, 1]: X = nose right, Y = nose up (before the invert switch). */
	FVector2D Aim = FVector2D::ZeroVector;
};

/**
 * Pure Drive-mode flight math: no UObjects, safe to call from the physics thread. The energy model and the rate
 * controller are the Jet mode's; this adds the flat turn, the nose aim, the wing leveling and the stick thrust.
 */
namespace DriveMath
{
	/**
	 * Left stick per axis through FlightMath::ShapeAxis (turn and thrust are separate controls), right stick through
	 * the shared radial stick shaping, the mouse through the shared sensitivity.
	 */
	FCS_OUTERWILDS_API FDriveCommand ShapeInput(const FDriveRawInput& Raw, const FShipFlightParams& P);

	/** The Jet pilot's input in Drive mode: throttle and afterburner only, so it flies no attitude and no free look. */
	FCS_OUTERWILDS_API FJetRawInput JetInput(const FDriveRawInput& Raw);

	/**
	 * Extra acceleration along the nose from the left stick, m/s^2. Back brakes at full strength while moving
	 * forward; once moving backward it fades out at MaxReverseSpeed.
	 */
	FCS_OUTERWILDS_API double StickThrustAccel(float Thrust, double ForwardSpeedMs, const FDriveControlParams& D);

	/**
	 * Share of the engine's thrust (throttle and afterburner) the left stick leaves, in [0, 1]: all of it unless pulled
	 * back, none at full back. The throttle setting itself is kept, so the thrust returns when the stick is released.
	 */
	FCS_OUTERWILDS_API double EngineThrustScale(float Thrust);

	/**
	 * Commanded world angular velocity, rad/s: turn and aim yaw about world up, aim pitch about the level right
	 * axis, and the wings rolled back to level. The pitch slows to a stop at MaxPitch (and is pulled back past
	 * it); the limit looks ahead by the current pitch rate over J.ControlInterpSpeed, so the rate controller's
	 * lag does not carry the nose past it.
	 */
	FCS_OUTERWILDS_API FVector TargetAngVelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FDriveCommand& Cmd, const FDriveControlParams& D, const FJetControlParams& J);

	/** The Drive rotation law: world angular acceleration (rad/s^2) for a world angular velocity (rad/s), through the Jet rate controller. */
	FCS_OUTERWILDS_API FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FDriveCommand& Cmd, const FDriveControlParams& D, const FJetControlParams& J);

	/**
	 * The Drive translation law, cm/s^2: JetMath::LinearAccelWorld with the engine's thrust scaled by EngineThrustScale,
	 * plus StickThrustAccel along the nose.
	 */
	FCS_OUTERWILDS_API FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, bool bGravity, const FJetCommand& JetCmd, const FDriveCommand& Cmd, const FJetControlParams& J, const FDriveControlParams& D, const FShipFlightParams& P, float Dt);
}
