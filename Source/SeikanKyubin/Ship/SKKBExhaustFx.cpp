#include "Ship/SKKBExhaustFx.h"

#include "FlightTelemetry.h"
#include "Ship/SKKBShipTuning.h"

namespace
{
	/** A level this close to its target snaps to it, so a fade lands on exactly 0. */
	constexpr float ExhaustFxSnap = 1e-4f;

	/** The shortest mote lifetime the spawn cap divides by, s. */
	constexpr float ExhaustFxMinMoteLifetimeS = 0.1f;

	/** Level moved toward Target at RiseS or FallS per second; a time of 0 or less jumps. */
	float ExhaustFxStepLevel(const float Level, const float Target, const float RiseS, const float FallS, const float Dt)
	{
		const float Time = Target > Level ? RiseS : FallS;
		if (Time <= 0.f)
		{
			return FMath::Clamp(Target, 0.f, 1.f);
		}

		const float Move = Dt / Time;
		const float Next = Target > Level ? FMath::Min(Level + Move, Target) : FMath::Max(Level - Move, Target);
		return FMath::Clamp(FMath::Abs(Target - Next) <= ExhaustFxSnap ? Target : Next, 0.f, 1.f);
	}
}

FSKKBExhaustFrame FSKKBExhaustFx::Step(const FSKKBExhaustInput& In, const USKKBShipTuning& Numbers)
{
	if (In.Dt <= 0.f)
	{
		return Last;
	}

	const float ThrustTarget = FMath::Clamp(In.Throttle, 0.f, 1.f);
	// The afterburner and a running boost light the burner. A stale BoostPower is ignored: only the seconds left
	// count. The flight core already clears the power when a boost ends; this guard keeps the exhaust from relying on
	// it.
	const float BoostTarget = In.BoostRemainingS > 0.f ? In.BoostPower : 0.f;
	const float BurnerTarget = FMath::Clamp(FMath::Max(In.bAfterburner ? 1.f : 0.f, BoostTarget), 0.f, 1.f);

	FSKKBExhaustFrame Frame;
	Frame.ThrustLevel = ExhaustFxStepLevel(Last.ThrustLevel, ThrustTarget, Numbers.ExhaustRiseS, Numbers.ExhaustFallS, In.Dt);
	Frame.BurnerLevel = ExhaustFxStepLevel(Last.BurnerLevel, BurnerTarget, Numbers.ExhaustRiseS, Numbers.ExhaustFallS, In.Dt);
	// The plume's pair chases the same targets from the same step: it rises at the motes' rate but falls over its own,
	// longer ExhaustPlumeFallS.
	Frame.PlumeThrustLevel = ExhaustFxStepLevel(Last.PlumeThrustLevel, ThrustTarget, Numbers.ExhaustRiseS,
		Numbers.ExhaustPlumeFallS, In.Dt);
	Frame.PlumeBurnerLevel = ExhaustFxStepLevel(Last.PlumeBurnerLevel, BurnerTarget, Numbers.ExhaustRiseS,
		Numbers.ExhaustPlumeFallS, In.Dt);
	// The nozzle chases the same targets on its own, slower ramps: it cools down after the motes and the haze stop.
	Frame.NozzleThrustLevel = ExhaustFxStepLevel(Last.NozzleThrustLevel, ThrustTarget, Numbers.ExhaustNozzleRiseS,
		Numbers.ExhaustNozzleFallS, In.Dt);
	Frame.NozzleBurnerLevel = ExhaustFxStepLevel(Last.NozzleBurnerLevel, BurnerTarget, Numbers.ExhaustNozzleRiseS,
		Numbers.ExhaustNozzleFallS, In.Dt);
	FillValues(Frame, Numbers);

	Last = Frame;
	return Frame;
}

const FSKKBExhaustFrame& FSKKBExhaustFx::Reset(const USKKBShipTuning& Numbers)
{
	Last = FSKKBExhaustFrame();
	FillValues(Last, Numbers);
	return Last;
}

const FSKKBExhaustFrame& FSKKBExhaustFx::Refresh(const USKKBShipTuning& Numbers)
{
	FillValues(Last, Numbers);
	return Last;
}

const FSKKBExhaustFrame& FSKKBExhaustFx::GetLast() const
{
	return Last;
}

void FSKKBExhaustFx::FillValues(FSKKBExhaustFrame& Frame, const USKKBShipTuning& Numbers)
{
	const float ThrustLevel = Frame.ThrustLevel;
	const float BurnerLevel = Frame.BurnerLevel;
	Frame.bLit = ThrustLevel > 0.f || BurnerLevel > 0.f || Frame.PlumeThrustLevel > 0.f || Frame.PlumeBurnerLevel > 0.f;
	Frame.NozzleIntensity = NozzleIntensityAt(Numbers, Frame.NozzleThrustLevel, Frame.NozzleBurnerLevel);
	Frame.HazeStrength = Blend(Numbers.ExhaustHazeStrength, Numbers.ExhaustHazeBurnerStrength, ThrustLevel, BurnerLevel);
	Frame.HazeLengthM = Blend(Numbers.ExhaustHazeLengthM, Numbers.ExhaustHazeBurnerLengthM, ThrustLevel, BurnerLevel);
	Frame.HazeWidthM = Blend(Numbers.ExhaustHazeWidthM, Numbers.ExhaustHazeBurnerWidthM, ThrustLevel, BurnerLevel);

	const float MotesPerSecond = Blend(Numbers.ExhaustMotesPerSecond, Numbers.ExhaustMotesBurnerPerSecond, ThrustLevel, BurnerLevel);
	const float MoteLifetimeS = FMath::Max(Numbers.ExhaustMoteLifetimeS, ExhaustFxMinMoteLifetimeS);
	Frame.MotesPerSecond = FMath::Min(MotesPerSecond, SKKBExhaust::MaxLiveMotes / MoteLifetimeS);

	// The plume follows its own levels. They start falling on the same input drop as the motes' and the haze's, which
	// take ExhaustFallS, but take ExhaustPlumeFallS, so the plume shrinks and fades for longer; the nozzle cools on its
	// own slower fall at the same time.
	const float PlumeThrustLevel = Frame.PlumeThrustLevel;
	const float PlumeBurnerLevel = Frame.PlumeBurnerLevel;
	Frame.PlumeLengthM = Blend(Numbers.ExhaustPlumeLengthM, Numbers.ExhaustPlumeBurnerLengthM, PlumeThrustLevel,
		PlumeBurnerLevel);
	Frame.PlumeIntensity = Blend(Numbers.ExhaustPlumeIntensity, Numbers.ExhaustPlumeBurnerIntensity, PlumeThrustLevel,
		PlumeBurnerLevel);
}

FSKKBExhaustInput FSKKBExhaustFx::InputFromTelemetry(const FFlightTelemetry& T, const float Dt)
{
	FSKKBExhaustInput In;
	In.Throttle = T.Throttle;
	In.bAfterburner = T.bAfterburner;
	In.BoostRemainingS = T.BoostRemaining;
	In.BoostPower = T.BoostPower;
	In.Dt = Dt;
	return In;
}

float FSKKBExhaustFx::Blend(const float Full, const float Burner, const float ThrustLevel, const float BurnerLevel)
{
	return FMath::Lerp(FMath::Lerp(0.f, Full, ThrustLevel), Burner, BurnerLevel);
}

float FSKKBExhaustFx::NozzleIntensityAt(const USKKBShipTuning& Numbers, const float NozzleThrustLevel,
	const float NozzleBurnerLevel)
{
	// The blend runs from the idle glow, not from 0: at rest the nozzle keeps ExhaustNozzleIdleIntensity.
	const float Idle = Numbers.ExhaustNozzleIdleIntensity;
	return Idle + Blend(Numbers.GlowThrusterIntensity - Idle, Numbers.ExhaustNozzleBurnerIntensity - Idle,
		NozzleThrustLevel, NozzleBurnerLevel);
}
