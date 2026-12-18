#include "FlightControlMath.h"

#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"
#include "FlightDriftMode.h"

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
		const float SteerExponent = P.StickExponent * C.SteerExponentScale;
		Out.Pitch = FlightCoreMath::ShapeAxis(Raw.Pitch, P.StickDeadzone, SteerExponent) * (C.bInvertPitch ? -1.f : 1.f);
		Out.Turn = FlightCoreMath::ShapeAxis(Raw.Turn, P.StickDeadzone, SteerExponent);
		// The pad's A button gives full thrust. The afterburner still needs the trigger (or Shift) itself, so A alone
		// flies at full thrust without it. This is decided here rather than with an input chord: UE's chord blocker
		// would silence the button whenever the trigger is touched.
		const float Trigger = FlightCoreMath::ShapeTrigger(FMath::Max(Raw.Throttle, 0.f), P.TriggerDeadzone);
		Out.Thrust = Raw.bThrustButton ? 1.f : Trigger;
		Out.bHandbrake = Raw.bHandbrake;
		// The handbrake holds the afterburner dark: the drift's speed ignores the afterburner anyway, and lighting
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

	namespace DriftSteering
	{
		/** Speeds under this are at rest for the drift's slip and turns, m/s. */
		constexpr double RestSpeedMs = 1e-4;

		/** A boost's timer this small is the subtraction's rounding dust, not a running boost, s. */
		constexpr float BoostDoneSeconds = 1e-6f;

		/** Slip between the velocity and the nose, deg; 0 at rest (under RestSpeedMs). */
		double SlipDeg(const FVector& VelocityMs, const FVector& UnitNose)
		{
			const double Speed = VelocityMs.Size();
			if (Speed < RestSpeedMs)
			{
				return 0.0;
			}
			const double CosSlip = FMath::Clamp(FVector::DotProduct(VelocityMs, UnitNose) / Speed, -1.0, 1.0);
			return FMath::RadiansToDegrees(FMath::Acos(CosSlip));
		}

		/**
		 * The velocity turned toward the nose by at most MaxAngleRad, in the plane of the two, the magnitude kept.
		 * Nothing turns at rest, when the angle is already 0, or when the velocity and the nose are antiparallel
		 * (no turning plane then; the prototype's rotateVelocityToward lets it be too).
		 */
		FVector TurnedToward(const FVector& VelocityMs, const FVector& Nose, double MaxAngleRad)
		{
			if (MaxAngleRad <= 0.0)
			{
				return VelocityMs;
			}
			const double Speed = VelocityMs.Size();
			if (Speed < RestSpeedMs)
			{
				return VelocityMs;
			}
			const double NoseSpeed = Nose.Size();
			if (NoseSpeed <= UE_KINDA_SMALL_NUMBER)
			{
				return VelocityMs;
			}
			const FVector AcrossAxis = FVector::CrossProduct(VelocityMs, Nose / NoseSpeed);
			const double Perpendicular = FMath::Sqrt(AcrossAxis.SizeSquared());
			if (Perpendicular < Speed * 1e-6)
			{
				return VelocityMs;
			}
			const double SlipRad = FMath::Acos(FMath::Clamp(FVector::DotProduct(VelocityMs, Nose) / (Speed * NoseSpeed), -1.0, 1.0));
			if (SlipRad < 1e-6)
			{
				return VelocityMs;
			}
			const double Angle = FMath::Min(SlipRad, MaxAngleRad);
			return FQuat(AcrossAxis / Perpendicular, Angle).RotateVector(VelocityMs);
		}

		/** A rate in 1/s floored at 0: a negative gain cannot turn the velocity the wrong way. */
		double RatePerSecond(float Value)
		{
			return FMath::Max<double>(Value, 0.0);
		}

		/** A speed-floored-at-zero cap, m/s. */
		double SpeedCap(float Value)
		{
			return FMath::Max<double>(Value, 0.0);
		}

		/** The speed a speed hold moves to this step, m/s. */
		double HeldSpeedMs(const FFlightCommand& Cmd, double Speed, float Dt)
		{
			const double HoldSpeed = FMath::Max(static_cast<double>(Cmd.SpeedHoldMs), 0.0);
			const double HoldStep = FMath::Max(static_cast<double>(Cmd.SpeedHoldRateMs2), 0.0) * static_cast<double>(Dt);
			return HoldSpeed >= Speed ? FMath::Min(HoldSpeed, Speed + HoldStep) : FMath::Max(HoldSpeed, Speed - HoldStep);
		}

		/**
		 * The drift button's speed rule, m/s: toward the target, up at Acceleration, down at Deceleration (an over-cap
		 * glide's rate while it runs above the target); the glide ends at or below the target.
		 */
		double DriftButtonSpeedMs(FFlightDriftState& S, double Speed, double Target, const FFlightControlParams& C, float Dt)
		{
			double NextSpeed;
			if (Speed > Target)
			{
				const double DecelRate = RatePerSecond(C.Deceleration);
				const double Rate = S.OverCapGlideRateMs2 > 0.f ? FMath::Max(static_cast<double>(S.OverCapGlideRateMs2), DecelRate) : DecelRate;
				NextSpeed = FMath::Max(Target, Speed - Rate * Dt);
			}
			else
			{
				NextSpeed = FMath::Min(Target, Speed + RatePerSecond(C.Acceleration) * Dt);
			}
			if (NextSpeed <= Target)
			{
				S.OverCapGlideRateMs2 = 0.f;
			}
			return NextSpeed;
		}

		/**
		 * The boost scales the speed toward DriftBoostSpeed, only while the slip is at most 90 deg (12.4): a bounce back
		 * can meet a live boost, and only the forward-looking speed may use it.
		 */
		FVector WithLiveBoost(const FFlightDriftState& S, const FVector& Next, const FVector& UnitNose, const FFlightControlParams& C, float Dt)
		{
			if (S.BoostRemaining <= 0.f)
			{
				return Next;
			}
			const double NextSpeed = Next.Size();
			if (NextSpeed > 0.0 && FVector::DotProduct(Next, UnitNose) >= -1e-9 * NextSpeed)
			{
				const double Target = FMath::Min(SpeedCap(C.DriftBoostSpeed),
					NextSpeed + RatePerSecond(C.DriftBoostAccel) * static_cast<double>(S.BoostPower) * Dt);
				if (Target > NextSpeed)
				{
					return Next * (Target / NextSpeed);
				}
			}
			return Next;
		}

		/** Ready (the handbrake held, no side picked): normal flight's thrust along the nose, with the drift button's speed rule. */
		FVector ReadyVelocityMs(FFlightDriftState& S, const FVector& VelocityMs, const FVector& UnitNose, double Speed, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt)
		{
			const double NextSpeed = DriftButtonSpeedMs(S, Speed, DriftSpeedMs(Cmd.Thrust, C), C, Dt);
			FVector Next;
			if (NextSpeed < Speed)
			{
				Next = VelocityMs * (NextSpeed / Speed);
			}
			else
			{
				Next = VelocityMs + UnitNose * (RatePerSecond(C.Acceleration) * Dt);
				const double PushedSpeed = Next.Size();
				if (PushedSpeed > NextSpeed)
				{
					Next *= NextSpeed / PushedSpeed;
				}
			}
			return WithLiveBoost(S, Next, UnitNose, C, Dt);
		}

		/** The drift mode: the path's direction by NextPathDirection, the speed by the speed hold or the drift button's rule. */
		FVector DriftingVelocityMs(FFlightDriftState& S, const FVector& VelocityMs, const FVector& UnitNose, double Speed, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt)
		{
			const FVector Direction = FlightDriftMode::NextPathDirection(S, VelocityMs, UnitNose, Cmd.Turn, C, Dt);
			if (Cmd.bSpeedHold)
			{
				S.OverCapGlideRateMs2 = 0.f;
				return Direction * HeldSpeedMs(Cmd, Speed, Dt);
			}
			return WithLiveBoost(S, Direction * DriftButtonSpeedMs(S, Speed, DriftSpeedMs(Cmd.Thrust, C), C, Dt), UnitNose, C, Dt);
		}
	}

	double DriftSpeedMs(float Thrust, const FFlightControlParams& C)
	{
		return FMath::Lerp(DriftSteering::SpeedCap(C.DriftHoldSpeed), DriftSteering::SpeedCap(C.DriftMaxSpeed), static_cast<double>(FMath::Clamp(Thrust, 0.f, 1.f)));
	}

	void UpdateDrift(FFlightDriftState& S, const FVector& VelocityMs, const FFlightCommand& Cmd, bool bHandbrakeCancelled, const FFlightControlParams& C, float Dt)
	{
		if (!(Dt > 0.f) || !FMath::IsFinite(Dt))
		{
			return;
		}
		const bool bWasDrifting = S.bDrifting;
		if (Cmd.bHandbrake)
		{
			S.Direction = FlightDriftMode::DirectionAfter(S.Direction, Cmd.Turn, VelocityMs.Size(), static_cast<float>(DriftSteering::SpeedCap(C.DriftMinSpeed)));
			FlightDriftMode::AdvanceSlide(S, C, Dt);
			// The charge is drift time: it runs in the drift mode and pauses (keeps its value) while the grip is lost.
			if (S.Direction != 0 && S.GripLossRemaining <= 0.f)
			{
				const float SecondsPerLevel = FMath::Max(C.DriftSecondsPerLevel, FlightCoreLimits::MinDriftSecondsPerLevel);
				S.ChargeSeconds = FMath::Min(S.ChargeSeconds + Dt, FlightCoreLimits::DriftChargeLevels * SecondsPerLevel);
			}
		}
		else
		{
			// Off the handbrake the drift mode ends, and the charge is spent: granted as a boost on the held-to-released
			// edge alone, dropped otherwise (a cancelled release discards it). A boost with no seconds never runs, so it
			// is neither granted, counted nor reported.
			const int32 Level = FlightDriftCharge::Level(S.ChargeSeconds, C.DriftSecondsPerLevel);
			if (S.bHandbrakeHeld && Level >= 1 && !bHandbrakeCancelled && C.DriftBoostSeconds > 0.f)
			{
				S.BoostRemaining = C.DriftBoostSeconds;
				S.BoostPower = static_cast<float>(Level) / FlightCoreLimits::DriftChargeLevels;
				S.LastBoostLevel = Level;
				++S.BoostCount;
			}
			S.ChargeSeconds = 0.f;
			S.Direction = 0;
			S.Slide = 0.f;
			S.SlideRate = 0.f;
			S.SlideAccel = 0.f;
			S.bSlideBroken = false;
		}
		S.bDrifting = S.Direction != 0;
		if (S.bDrifting != bWasDrifting)
		{
			++S.DriftTransitions;
		}
		S.bHandbrakeHeld = Cmd.bHandbrake;
	}

	FVector NextVelocityMs(FFlightDriftState& S, const FVector& VelocityMs, const FVector& Nose, const FFlightCommand& Cmd, const FFlightControlParams& C, float Dt)
	{
		if (Dt <= 0.f)
		{
			return VelocityMs;
		}
		const double NoseSpeed = Nose.Size();
		const FVector UnitNose = NoseSpeed > UE_KINDA_SMALL_NUMBER ? Nose / NoseSpeed : FVector::ForwardVector;
		const double Speed = VelocityMs.Size();
		FVector Next = VelocityMs;

		if (S.Direction != 0)
		{
			Next = DriftSteering::DriftingVelocityMs(S, VelocityMs, UnitNose, Speed, Cmd, C, Dt);
		}
		else if (FVector::DotProduct(VelocityMs, UnitNose) < 0.0)
		{
			// The backward split (design 15.5): a backward velocity outside the drift mode is nobody's thrust problem.
			// Its backward part brakes to a stop (at most 0) at the braking rate -- a pulled trigger brakes at least as
			// fast as none -- and its sideways part turns onto the nose at the align gain, like a right-angle slip.
			// No thrust is gained through it, no boost scales it, and no magnitude cap slows it.
			S.OverCapGlideRateMs2 = 0.f;
			const double Along = FVector::DotProduct(VelocityMs, UnitNose);
			const FVector Across = VelocityMs - UnitNose * Along;
			const double BrakeRate = Cmd.Thrust > 0.f
				? FMath::Max(static_cast<double>(Cmd.Thrust) * DriftSteering::RatePerSecond(C.Acceleration), DriftSteering::RatePerSecond(C.Deceleration))
				: DriftSteering::RatePerSecond(C.Deceleration);
			const double AlongNext = Along < 0.0 ? FMath::Min(0.0, Along + BrakeRate * Dt) : Along;
			const double Gain = S.GripLossRemaining > 0.f ? 0.0 : DriftSteering::RatePerSecond(C.AlignGain);
			const FVector AcrossNext = DriftSteering::TurnedToward(Across, UnitNose,
				FMath::DegreesToRadians(90.0) * (1.0 - FMath::Exp(-Gain * Dt)));
			Next = UnitNose * AlongNext + AcrossNext;
			// A speed hold below the speed rescales the split so the step ends at the hold's speed exactly: the split's
			// own braking and grip would otherwise land the speed somewhere else. A zero-length result stays zero. A hold
			// at or above the speed leaves the split alone, so a hold never speeds a ship up backward.
			if (Cmd.bSpeedHold)
			{
				const double HoldSpeed = FMath::Max(static_cast<double>(Cmd.SpeedHoldMs), 0.0);
				if (HoldSpeed < Speed)
				{
					const double HoldStep = FMath::Max(static_cast<double>(Cmd.SpeedHoldRateMs2), 0.0) * static_cast<double>(Dt);
					const double HeldSpeed = FMath::Max(HoldSpeed, Speed - HoldStep);
					const double ResultSpeed = Next.Size();
					if (ResultSpeed > 0.0)
					{
						Next *= HeldSpeed / ResultSpeed;
					}
				}
			}
		}
		else
		{
			if (Cmd.bSpeedHold)
			{
				// The speed hold replaces the thrust, the deceleration and the cap: the speed moves toward the hold at
				// the hold's rate, keeping the velocity's direction (the nose's at rest), and no boost scales it.
				S.OverCapGlideRateMs2 = 0.f;
				const FVector Direction = Speed > DriftSteering::RestSpeedMs ? VelocityMs / Speed : UnitNose;
				Next = Direction * DriftSteering::HeldSpeedMs(Cmd, Speed, Dt);
			}
			else if (Cmd.bHandbrake)
			{
				Next = DriftSteering::ReadyVelocityMs(S, VelocityMs, UnitNose, Speed, Cmd, C, Dt);
			}
			else
			{
				// Design 4.2: the cap first (the afterburner's TopSpeed), the thrust along the nose, then the boost, the
				// grip turn and the backward-slip sweep.
				const double Cap = SpeedLimit(Cmd.bAfterburner, C);
				const double DecelRate = DriftSteering::RatePerSecond(C.Deceleration);
				const bool bGliding = S.OverCapGlideRateMs2 > 0.f && Speed > Cap;
				const double OverCapRate = bGliding ? FMath::Max(static_cast<double>(S.OverCapGlideRateMs2), DecelRate) : DecelRate;
				if (bGliding)
				{
					Next = VelocityMs * FMath::Max(Cap, Speed - OverCapRate * Dt) / Speed;
				}
				else if (Cmd.Thrust <= 0.f)
				{
					if (Speed > 0.0)
					{
						Next = VelocityMs * FMath::Max(0.0, Speed - DecelRate * Dt) / Speed;
					}
				}
				else if (Speed > Cap)
				{
					Next = VelocityMs * FMath::Max(Cap, Speed - DecelRate * Dt) / Speed;
				}
				else
				{
					Next = VelocityMs + UnitNose * (static_cast<double>(Cmd.Thrust) * DriftSteering::RatePerSecond(C.Acceleration) * Dt);
					const double NextSpeed = Next.Size();
					if (NextSpeed > Cap)
					{
						Next = Next * (Cap / NextSpeed);
					}
				}
				if (Next.Size() <= Cap)
				{
					S.OverCapGlideRateMs2 = 0.f;
				}
				Next = DriftSteering::WithLiveBoost(S, Next, UnitNose, C, Dt);
			}
			// The grip turns the whole velocity onto the nose in its plane, magnitude kept, at AlignGain: nothing under
			// contact grip loss.
			const double Gain = S.GripLossRemaining > 0.f ? 0.0 : DriftSteering::RatePerSecond(C.AlignGain);
			if (Gain > 0.0)
			{
				const double SlipDegrees = DriftSteering::SlipDeg(Next, UnitNose);
				if (SlipDegrees > 0.0)
				{
					Next = DriftSteering::TurnedToward(Next, UnitNose,
						FMath::DegreesToRadians(SlipDegrees * (1.0 - FMath::Exp(-Gain * Dt))));
				}
			}
		}

		// The boost's timer and the grip loss run down every step, whichever branch ran. The power rides the timer:
		// with no time left -- none granted, the boost over, a 0-second boost, or only the subtraction's dust --
		// no power is left for the telemetry to read stale.
		if (S.BoostRemaining > 0.f)
		{
			S.BoostRemaining = FMath::Max(S.BoostRemaining - Dt, 0.f);
			if (S.BoostRemaining < DriftSteering::BoostDoneSeconds)
			{
				S.BoostRemaining = 0.f;
			}
		}
		if (S.BoostRemaining <= 0.f)
		{
			S.BoostPower = 0.f;
		}
		S.GripLossRemaining = FMath::Max(S.GripLossRemaining - Dt, 0.f);
		return Next;
	}

	FVector LinearAccelWorld(FFlightDriftState& S, const FQuat& ControlWorld, const FVector& VelocityCmS, const FFlightCommand& Cmd, bool bHandbrakeCancelled, const FFlightControlParams& C, float Dt)
	{
		if (!(Dt > UE_KINDA_SMALL_NUMBER) || !FMath::IsFinite(Dt))
		{
			return FVector::ZeroVector;
		}
		const FVector VelocityMs = VelocityCmS / FlightCoreMath::CmPerMeter;
		const FVector Nose = ControlWorld.GetForwardVector();
		UpdateDrift(S, VelocityMs, Cmd, bHandbrakeCancelled, C, Dt);
		const FVector VelocityNextMs = NextVelocityMs(S, VelocityMs, Nose, Cmd, C, Dt);
		return ((VelocityNextMs - VelocityMs) / Dt) * FlightCoreMath::CmPerMeter;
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

	FVector TargetAngVelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C, const FFlightDriftState& Drift, const FVector& OwnVelocityMs)
	{
		float PitchDeg = 0.f;
		float RollDeg = 0.f;
		FlightCoreMath::PitchRollDeg(ControlWorld, PitchDeg, RollDeg);
		const FVector Right = FlightCoreMath::LevelRight(ControlWorld);
		const double PitchMax = FMath::Max<double>(C.PitchRate, 0.0);
		// A negative gain would level off the wrong way, banking or pitching harder: floor it at 0.
		const double LevelGain = FMath::Max<double>(C.AutoLevelGain, 0.0);
		// Turn: a flat turn about world up, which leaves pitch and roll alone. Outside the drift mode it depends on
		// nothing but the stick; in it the drift's slide decides.
		const double TurnRate = Drift.Direction != 0
			? FlightDriftMode::NoseYawTargetDeg(Drift, Cmd.Turn, OwnVelocityMs, ControlWorld.GetForwardVector(), FMath::RadiansToDegrees(AngVelWorld.Z), C)
			: Cmd.Turn * FMath::Max<double>(C.TurnRate, 0.0);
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

	FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FFlightCommand& Cmd, const FFlightControlParams& C, const FFlightDriftState& Drift, const FVector& OwnVelocityMs)
	{
		const FVector Target = TargetAngVelWorld(ControlWorld, AngVelWorld, Cmd, C, Drift, OwnVelocityMs);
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
