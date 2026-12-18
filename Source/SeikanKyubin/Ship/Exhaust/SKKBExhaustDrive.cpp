#include "Ship/Exhaust/SKKBExhaustDrive.h"

#include "FlightTelemetry.h"
#include "Ship/SKKBShipTuning.h"

namespace SKKBExhaustDriveDetail
{
	/** The prototype's moveToward: move Current toward Target by at most MaxDelta, stopping on the target. */
	float MoveToward(const float Current, const float Target, const float MaxDelta)
	{
		if (Current < Target)
		{
			return FMath::Min(Target, Current + MaxDelta);
		}
		if (Current > Target)
		{
			return FMath::Max(Target, Current - MaxDelta);
		}
		return Current;
	}
}

FSKKBExhaustInput FSKKBExhaustDrive::InputFrom(const FFlightTelemetry& Telemetry, const bool bRiding)
{
	FSKKBExhaustInput Input;
	Input.Throttle = Telemetry.Throttle;
	Input.bAfterburner = Telemetry.bAfterburner;
	Input.BoostRemaining = Telemetry.BoostRemaining;
	Input.BoostPower = Telemetry.BoostPower;
	Input.SpeedMs = Telemetry.SpeedMs;
	Input.bRiding = bRiding;
	return Input;
}

const FSKKBExhaustLevels& FSKKBExhaustDrive::Advance(const FSKKBExhaustInput& Input, const float DeltaSeconds,
	const USKKBShipTuning& Tuning)
{
	// A step of zero or less is frozen; an infinite or NaN step is refused for the same reason. Without the
	// finiteness test an infinite step slips past the comparison and poisons the warp phase and the step remainder.
	if (!(DeltaSeconds > 0.f) || !FMath::IsFinite(DeltaSeconds))
	{
		return Levels;
	}

	// The targets (Global Constraints, "States"): an active warp drives the throttle to 1; the afterburner beats a
	// weaker boost; and a boost lives only while BoostRemaining is positive, whatever stale BoostPower still holds.
	const bool bWarpActive = Input.bRiding && Input.SpeedMs >= Tuning.ExhaustWarpMinSpeedMs;
	const float TargetThrottle = FMath::Clamp(bWarpActive ? 1.f : Input.Throttle, 0.f, 1.f);
	const float TargetBurner = FMath::Clamp(
		Input.bAfterburner ? 1.f : (Input.BoostRemaining > 0.f ? Input.BoostPower : 0.f), 0.f, 1.f);
	const float TargetWarp = bWarpActive ? 1.f : 0.f;

	// The continuous ramps (PORTING-H.md section 9, "Continuous Ramps"): the throttle's rate depends on which way it
	// moves, with the prototype's 0.01/s floor; the burner and warp rates are reciprocal times with 0.02 s floors.
	const float ThrottleRate = FMath::Max(0.01f, TargetThrottle >= Levels.Throttle
		? Tuning.ExhaustThrottleRiseRate
		: Tuning.ExhaustThrottleFallRate);
	const float BurnerRate = 1.f / FMath::Max(0.02f, Tuning.ExhaustBurnerRampS);
	const float WarpRate = 1.f / FMath::Max(0.02f, Tuning.ExhaustWarpFadeS);
	Levels.Throttle = SKKBExhaustDriveDetail::MoveToward(Levels.Throttle, TargetThrottle, ThrottleRate * DeltaSeconds);
	Levels.Burner = SKKBExhaustDriveDetail::MoveToward(Levels.Burner, TargetBurner, BurnerRate * DeltaSeconds);
	Levels.AfterburnerMix = SKKBExhaustDriveDetail::MoveToward(
		Levels.AfterburnerMix, Input.bAfterburner ? 1.f : 0.f, BurnerRate * DeltaSeconds);
	Levels.WarpMix = SKKBExhaustDriveDetail::MoveToward(Levels.WarpMix, TargetWarp, WarpRate * DeltaSeconds);

	// The rainbow's phase advances every frame, whether or not the rainbow is showing (src/main.js:648).
	Levels.WarpPhase = FMath::Fmod(
		Levels.WarpPhase + DeltaSeconds / FMath::Max(0.2f, Tuning.ExhaustWarpCycleS), 1.f);

	// The discrete shape step (src/main.js:670-683): the cadence is clamped to 1..120 Hz, whole periods are consumed
	// in constant work rather than a loop, and the remainder stays in double so a long session cannot drift. Fmod
	// re-reduces the remainder to below one period, so a huge but finite step cannot leave a remainder that keeps
	// firing, and the whole-period count saturates at uint32's range instead of converting out of it (undefined
	// behaviour), so even a caller passing seconds far beyond a frame's turns the counter by a defined amount.
	const double Hz = FMath::Clamp(static_cast<double>(Tuning.ExhaustRerollHz), 1.0, 120.0);
	const double PeriodS = 1.0 / Hz;
	StepRemainderS += static_cast<double>(DeltaSeconds);
	const double WholePeriods = FMath::FloorToDouble(StepRemainderS / PeriodS);
	StepRemainderS = FMath::Fmod(StepRemainderS, PeriodS);
	Levels.Step += static_cast<uint32>(FMath::Min(WholePeriods, static_cast<double>(MAX_uint32)));
	Levels.MotionTimeS += static_cast<double>(DeltaSeconds);

	return Levels;
}

void FSKKBExhaustDrive::Reset()
{
	Levels.Throttle = 0.f;
	Levels.Burner = 0.f;
	Levels.AfterburnerMix = 0.f;
	Levels.WarpMix = 0.f;
}
