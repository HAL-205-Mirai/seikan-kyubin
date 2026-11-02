#include "FlightControlMath.h"

#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"

namespace FlightControlMath
{
	namespace
	{
		/** Fastest the wings roll back to level, deg/s: 140 deg/s, the source's default roll rate. */
		constexpr double WingLevelMaxRateDeg = 140.0;

		/** Nose within ~5.7 deg of vertical: no heading to turn with. */
		constexpr double MinFlatNoseSq = 1e-2;
	}

	FFlightCommand ShapeInput(const FFlightRawInput& Raw, const FFlightBodyParams& P, const FFlightControlParams& C)
	{
		FFlightCommand Out;
		Out.Pitch = FlightCoreMath::ShapeAxis(Raw.Pitch, P.StickDeadzone, P.StickExponent) * (C.bInvertPitch ? -1.f : 1.f);
		Out.Turn = FlightCoreMath::ShapeAxis(Raw.Turn, P.StickDeadzone, P.StickExponent);
		// The pad's A button gives full thrust. The afterburner still needs the trigger (or Shift) itself, so A alone
		// flies at full thrust without it. This is decided here rather than with an input chord: UE's chord blocker
		// would silence the button whenever the trigger is touched.
		const float Trigger = FlightCoreMath::ShapeTrigger(FMath::Max(Raw.Throttle, 0.f), P.TriggerDeadzone);
		Out.Thrust = Raw.bThrustButton ? 1.f : Trigger;
		Out.bHandbrake = Raw.bHandbrake;
		// The handbrake holds the afterburner dark: the drift's speed cap ignores the afterburner anyway, and lighting
		// it would fire its FOV bonus and events for nothing.
		Out.bAfterburner = Raw.bAfterburner && Trigger > 0.f && !Raw.bHandbrake;
		// Whether the trigger is pulled makes no difference: a centred pitch levels off whenever it is released. A block
		// can take the level-off away too, so blocking the pitch and auto-level together holds the attitude.
		Out.bAutoLevel = Raw.bAllowAutoLevel && (Raw.bAutoLevel || FMath::IsNearlyZero(Out.Pitch));
		return Out;
	}

	double SpeedLimit(bool bAfterburner, const FFlightControlParams& C)
	{
		const double Boost = bAfterburner ? FMath::Max<double>(C.AfterburnerMultiplier, FlightCoreLimits::MinAfterburnerMultiplier) : 1.0;
		return FMath::Max<double>(C.TopSpeed, 0.0) * Boost;
	}

	double ForwardAccel(double ForwardSpeedMs, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt)
	{
		const bool bThrust = Cmd.Thrust > 0.f;
		const double Target = bThrust ? SpeedLimit(Cmd.bAfterburner, C) : 0.0;
		const double ThrustRate = Cmd.Thrust * FMath::Max<double>(C.Acceleration, 0.0);
		const double DecelRate = FMath::Max<double>(C.Deceleration, 0.0);
		// Speeding up toward the limit takes the pull's share of Acceleration; slowing down (and stopping a backward
		// drift once the trigger is released) takes Deceleration. A backward drift with the trigger pulled slows at
		// least as hard as with it released, so a light pull never brakes more weakly than no pull.
		const double Rate = bThrust && ForwardSpeedMs < Target
			? (ForwardSpeedMs < 0.0 ? FMath::Max(ThrustRate, DecelRate) : ThrustRate)
			: DecelRate;
		const double Gap = Target - ForwardSpeedMs;
		const double Accel = FMath::Sign(Gap) * Rate;
		return Dt > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Accel, -FMath::Abs(Gap) / Dt, FMath::Abs(Gap) / Dt) : Accel;
	}

	FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt)
	{
		const FVector Nose = ControlWorld.GetForwardVector();
		const FVector Velocity = VelocityCmS / FlightCoreMath::CmPerMeter;
		const double ForwardSpeed = FVector::DotProduct(Velocity, Nose);
		const FVector Across = Velocity - Nose * ForwardSpeed;
		// Capped at 1 / Dt so one step can at most cancel the sideways speed, never reverse it (see the header).
		double AlignRate = FMath::Max<double>(C.AlignGain, 0.0);
		if (Dt > UE_KINDA_SMALL_NUMBER)
		{
			AlignRate = FMath::Min(AlignRate, 1.0 / Dt);
		}
		return (Nose * ForwardAccel(ForwardSpeed, Cmd, C, Dt) - Across * AlignRate) * FlightCoreMath::CmPerMeter;
	}

	FVector LimitPitch(const FQuat& ControlWorld, const FVector& AngVelWorld, const FVector& TargetAngVelWorld, const FFlightControlParams& C)
	{
		float PitchDeg = 0.f;
		float RollDeg = 0.f;
		FlightCoreMath::PitchRollDeg(ControlWorld, PitchDeg, RollDeg);
		const FVector Right = FlightCoreMath::LevelRight(ControlWorld);
		// Nose up is negative about the level right axis; rotation about any other axis leaves the world pitch alone.
		const double Commanded = -FMath::RadiansToDegrees(FVector::DotProduct(TargetAngVelWorld, Right));
		const double Current = -FMath::RadiansToDegrees(FVector::DotProduct(AngVelWorld, Right));
		const double Lead = C.ControlInterpSpeed > UE_KINDA_SMALL_NUMBER ? Current / C.ControlInterpSpeed : 0.0;
		const double MaxPitch = FMath::Clamp<double>(C.MaxPitch, 0.0, FlightCoreLimits::MaxPitch);
		const double Predicted = PitchDeg + Lead;
		// A negative gain would put the clamp's lower bound above its upper bound and turn the limit into a permanent
		// nose-up command, the flip it exists to prevent: floor it at 0 (0 holds the pitch).
		const double LimitGain = FMath::Max<double>(C.PitchLimitGain, 0.0);
		const double Limited = FMath::Clamp(Commanded, (-MaxPitch - Predicted) * LimitGain, (MaxPitch - Predicted) * LimitGain);
		return TargetAngVelWorld - Right * FMath::DegreesToRadians(Limited - Commanded);
	}

	FVector TargetAngVelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C)
	{
		float PitchDeg = 0.f;
		float RollDeg = 0.f;
		FlightCoreMath::PitchRollDeg(ControlWorld, PitchDeg, RollDeg);
		const FVector Right = FlightCoreMath::LevelRight(ControlWorld);
		const double PitchMax = FMath::Max<double>(C.PitchRate, 0.0);
		// A negative gain would level off the wrong way, banking or pitching harder: floor it at 0.
		const double LevelGain = FMath::Max<double>(C.AutoLevelGain, 0.0);
		// Turn: a flat turn about world up, which leaves pitch and roll alone. Nothing here depends on speed. The
		// handbrake multiplies it, floored at 0 so a negative multiplier is no turn, never a reversed one.
		double TurnRate = Cmd.Turn * FMath::Max<double>(C.TurnRate, 0.0);
		if (Cmd.bHandbrake)
		{
			TurnRate *= FMath::Max<double>(C.DriftTurnMultiplier, 0.0);
		}
		// Pitch: nose up is negative about the level right axis.
		const double PitchRate = Cmd.bAutoLevel ? FMath::Clamp<double>(-PitchDeg * LevelGain, -PitchMax, PitchMax) : Cmd.Pitch * PitchMax;
		// Wings: back to level whatever knocked them; roll right is negative about the nose.
		const double WingRate = FMath::Clamp<double>(-RollDeg * LevelGain, -WingLevelMaxRateDeg, WingLevelMaxRateDeg);
		// Degrees to radians in double precision, so the commanded rates come back exactly as the tuning gives them.
		const FVector Target = FVector::UpVector * FMath::DegreesToRadians(TurnRate)
			- Right * FMath::DegreesToRadians(PitchRate)
			- ControlWorld.GetForwardVector() * FMath::DegreesToRadians(WingRate);
		return LimitPitch(ControlWorld, AngVelWorld, Target, C);
	}

	FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C)
	{
		const FVector Target = TargetAngVelWorld(ControlWorld, AngVelWorld, Cmd, C);
		const FVector Current = FlightCoreMath::AngVelToPilotRates(ControlWorld.UnrotateVector(AngVelWorld));
		const FVector TargetRates = FlightCoreMath::AngVelToPilotRates(ControlWorld.UnrotateVector(Target));
		const FVector Accel = FlightCoreMath::RateControl(Current, TargetRates, C.ControlInterpSpeed, C.MaxAngularAccel);
		const FVector AccelWorld = ControlWorld.RotateVector(FlightCoreMath::PilotRatesToAngVel(Accel));
		// The level frame turns with the nose's heading. That is W.Z less what a roll about the pitched nose adds to it:
		// d(heading)/dt = W.Z - Nose.Z * (W . Flat) / |Flat|^2, Flat the nose flattened onto the ground.
		const FVector Nose = ControlWorld.GetForwardVector();
		const FVector Flat(Nose.X, Nose.Y, 0.0);
		const double FlatSq = Flat.SizeSquared();
		const double HeadingRate = FlatSq > MinFlatNoseSq ? AngVelWorld.Z - Nose.Z * FVector::DotProduct(Flat, AngVelWorld) / FlatSq : 0.0;
		// Turn the body's rates with that frame so a lag in pitch stays a pitch lag; the swing itself is capped.
		const FVector Swing = FVector::CrossProduct(FVector::UpVector * HeadingRate, AngVelWorld)
			.GetClampedToMaxSize(FMath::DegreesToRadians(FMath::Max<double>(C.MaxAngularAccel, 0.0)));
		return AccelWorld + Swing;
	}
}
