#pragma once

#include "CoreMinimal.h"
#include "SKKBSpeedMeterMotion.generated.h"

/** Tunable look of the speed meter motion. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBSpeedMeterMotionParams
{
	GENERATED_BODY()

	/** Flashes the outer glow while the afterburner burns; the fill flash and the text keep theirs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion")
	bool bBurnFlashGlow = true;

	/** Pulses per second while burning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.1", Units = "Hz"))
	float BurnFlashHz = 3.f;

	/** Share of one pulse period spent rising, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PulseRiseFraction = 0.15f;

	/** How fast the displayed fill follows the real value; higher is faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float FillInterpSpeed = 8.f;

	/** Bar lengths per second; read by the fill material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float RainbowScrollSpeed = 1.5f;

	/** Rainbows along the bar; read by the fill material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.1"))
	float RainbowRepeat = 1.f;

	/** Share of the bar length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeadGlowWidth = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bBurnFlashGlow"))
	float GlowMaxOpacity = 0.8f;

	/** Text scale goes from 1.0 to 1.0 + this value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float TextPulseAmount = 0.10f;

	/** Turns per second of the impulse bands at the ring maximum. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float DialImpulseScrollSpeed = 1.f;

	/** Turns per second of the impulse bands at the over-speed limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float DialImpulseScrollSpeedOver = 3.f;

	/** Impulse bands on the speed ring; read by the ring material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float DialImpulseCount = 3.f;

	/** Length of the fade at the front end of the ring fill, as a share of a turn; read by the ring material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float DialHeadFade = 0.08f;

	/** Colour strength of the rainbow: 1 is full colour, 0 is white; read by the fill material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainbowSaturation = 0.65f;

	/** Tail of an impulse band, as a share of the spacing between two bands; read by the ring material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float DialImpulseTailLength = 0.35f;

	/** Size of the star at the front of an impulse band, in ring widths; read by the ring material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float DialImpulseStarSize = 1.f;

	/** White flashes per second while the drift charge rises; none during the rainbow at full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.1", Units = "Hz"))
	float DriftFlashHz = 3.f;

	/** White mixed into the drift strip at the peak of a flash, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DriftFlashStrength = 0.6f;

	/** The drift flash stays on this long after the charge last rose, so a frame without a physics step keeps it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float DriftChargingHoldSeconds = 0.1f;

	/** Share of the drift strip that blends to white before the head; read by the drift material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float DriftHeadFade = 0.12f;

	/** Size of the star at the drift head, in strip heights; 0 hides it; read by the drift material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed Meter|Motion", meta = (ClampMin = "0.0"))
	float DriftStarSize = 1.f;
};

/** Which round a drawn level fills and how far: the drift strip's charge levels, the dial's speed rounds. */
struct FSKKBRoundLook
{
	/** Index of the filling round's colour. */
	int32 Segment = 0;
	/** Fill of the current round, 0..1. */
	float SegmentFill01 = 0.f;
	/** True when a full lower round stays behind the filling one. */
	bool bHasBack = false;
	bool bRainbow = false;
};

/** Memory the motion keeps between frames. */
struct FSKKBSpeedMeterMotionState
{
	bool bRainbow = false;
	bool bBurning = false;
	float BurnSeconds = 0.f;
	/** Below 0 means not started: the first step takes the real value. */
	float DisplayedEnergy01 = -1.f;
};

/** What the view draws this frame. */
struct FSKKBSpeedMeterMotionOutput
{
	int32 Level = 0;
	bool bRainbow = false;
	bool bBurning = false;
	/** The energy the bar shows: it eases toward the real value. */
	float DisplayedEnergy01 = 0.f;
	/** White mix of the fill, 0..1. */
	float Flash01 = 0.f;
	/** White glow at the head of the fill, 0..1. */
	float HeadGlow01 = 0.f;
	/** Outer glow before GlowMaxOpacity, 0..1. */
	float Glow01 = 0.f;
	float TextScale = 1.f;
};

namespace SKKBSpeedMeterMotion
{
	/** Number of thresholds at or below the energy: 0 below the first divider. */
	SEIKANKYUBIN_API int32 Level(float Energy01, TConstArrayView<float> Thresholds);

	/** One pulse of a clock, 0..1: at its peak at 0 s, a fast rise and an eased fall. */
	SEIKANKYUBIN_API float Pulse01(float Seconds, float Hz, const FSKKBSpeedMeterMotionParams& Params);

	/** Splits the drift strip value (0..1 over all charge levels) into the filling level and its fill. */
	SEIKANKYUBIN_API FSKKBRoundLook DriftLook(float Displayed01);

	/** Splits the speed into the dial's rounds: 0 to the cruise cap, to the boost cap, to the expressway top speed. */
	SEIKANKYUBIN_API FSKKBRoundLook DialLook(float SpeedMs, float CruiseCapMs, float BoostCapMs, float ExpresswayTopSpeedMs);

	/** Moves a displayed value toward its target; a displayed value below 0 snaps to the target. */
	SEIKANKYUBIN_API float Approach(float Displayed, float Target, float DeltaSeconds, float InterpSpeed);

	/** Strength of the speed ring bands, 0..1: 0 below the ramp, 1 at and above the maximum. */
	SEIKANKYUBIN_API float Impulse01(float SpeedMs, float MaxSpeedMs, float RampMs);

	/** How far the speed is above the ring maximum, 0..1: 0 at the maximum, 1 at the over-speed limit. */
	SEIKANKYUBIN_API float OverSpeed01(float SpeedMs, float MaxSpeedMs, float OverSpeedMs);

	/** Advances the motion by one frame. */
	SEIKANKYUBIN_API FSKKBSpeedMeterMotionOutput Step(FSKKBSpeedMeterMotionState& State, float Energy01, bool bAfterburner,
		float DeltaSeconds, const FSKKBSpeedMeterMotionParams& Params, TConstArrayView<float> Thresholds);
}
