#pragma once

#include "CoreMinimal.h"
#include "FlightInput.generated.h"

/** The player's raw flight input, before shaping. Fields and comments as the source's FJetRawInput, without Roll. */
USTRUCT(BlueprintType)
struct FLIGHTCORE_API FFlightRawInput
{
	GENERATED_BODY()

	/** + = nose up (S / left stick pulled back). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Pitch = 0.f;

	/** + = turn right (D / left stick right). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Turn = 0.f;

	/** + = thrust (Shift / RT); negative values are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float Throttle = 0.f;

	/** Gamepad A held: full thrust. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bThrustButton = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bAfterburner = false;

	/** C / pad B held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bHandbrake = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	bool bAutoLevel = false;

	/** False holds the pitch: neither the button nor a centred stick levels it. Not Blueprint-exposed: only
	 *  ApplyInputBlocks writes it. */
	bool bAllowAutoLevel = true;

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

/** What the physics thread flies each step. */
struct FFlightCommand
{
	/** Each in [-1, 1]: + = nose up (invert already applied), turn right. */
	float Pitch = 0.f;
	float Turn = 0.f;
	/** Trigger pull after the trigger deadzone, full on the thrust button: [0, 1]. */
	float Thrust = 0.f;
	/** Lit while the trigger is pulled and the handbrake is not held; held alone it does nothing. */
	bool bAfterburner = false;
	/** The handbrake (C / pad B) is held; the shaping keeps the afterburner dark with it. */
	bool bHandbrake = false;
	/** The pitch flies back to level: the auto-level button, or the pitch centred. */
	bool bAutoLevel = false;
	/**
	 * A speed hold: the speed moves toward max(SpeedHoldMs, 0) by at most max(SpeedHoldRateMs2, 0) x Dt, keeping the
	 * velocity's direction (the nose's at rest). It replaces the thrust, the deceleration and the cap, and no live boost
	 * scales it; the handbrake's steering, the grip and the handbrake's backward clamp still run. A backward split is
	 * rescaled so its final speed is exactly max(the hold, the speed - the rate x Dt) when the hold is below the speed.
	 */
	bool bSpeedHold = false;
	/** The speed the hold moves toward, m/s; negative reads as 0. */
	float SpeedHoldMs = 0.f;
	/** How fast the hold may change the speed, m/s^2; negative reads as 0. */
	float SpeedHoldRateMs2 = 0.f;
};
