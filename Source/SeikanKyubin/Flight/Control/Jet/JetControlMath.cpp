#include "Flight/Control/Jet/JetControlMath.h"

#include "Flight/Control/FlightMath.h"

namespace JetMath
{
	namespace
	{
		/** LevelTopSpeed and CornerSpeed are divided by, so they never go below MinReferenceSpeed. */
		double ReferenceSpeed(float Speed)
		{
			return FMath::Max<double>(Speed, FlightParamLimits::MinReferenceSpeed);
		}
	}

	FJetInput ShapeInput(const FJetRawInput& Raw, const FShipFlightParams& P)
	{
		FJetInput Out;
		Out.Pitch = FlightMath::ShapeAxis(Raw.Pitch, P.StickDeadzone, P.StickExponent);
		Out.Roll = FlightMath::ShapeAxis(Raw.Roll, P.StickDeadzone, P.StickExponent);
		Out.Yaw = FlightMath::ShapeAxis(Raw.Yaw, P.StickDeadzone, P.StickExponent);
		Out.ThrottleInput = FMath::Sign(Raw.Throttle) * FlightMath::ShapeTrigger(FMath::Abs(Raw.Throttle), P.TriggerDeadzone);
		Out.bAfterburner = Raw.bAfterburner;
		Out.bAutoLevel = Raw.bAutoLevel;
		return Out;
	}

	float UpdateThrottle(float Throttle, float ThrottleInput, float Dt, const FJetControlParams& J)
	{
		if (FMath::IsNearlyZero(ThrottleInput))
		{
			return FMath::Clamp(Throttle, 0.f, 1.f);
		}
		return FMath::Clamp(Throttle + ThrottleInput * J.ThrottleChangeRate * Dt, 0.f, 1.f);
	}

	float ThrottleForSpeed(double ForwardSpeedMs, const FJetControlParams& J)
	{
		return static_cast<float>(FMath::Clamp(ForwardSpeedMs / ReferenceSpeed(J.LevelTopSpeed), 0.0, 1.0));
	}

	double DragCoefficient(const FJetControlParams& J)
	{
		return J.MaxThrustAccel / FMath::Square(ReferenceSpeed(J.LevelTopSpeed));
	}

	double ThrustAccel(float Throttle, bool bAfterburner, const FJetControlParams& J)
	{
		const double Boost = bAfterburner ? FMath::Max<double>(J.AfterburnerMultiplier, FlightParamLimits::MinAfterburnerMultiplier) : 1.0;
		return J.MaxThrustAccel * FMath::Square(FMath::Clamp<double>(Throttle, 0.0, 1.0) * Boost);
	}

	double LiftCap(double SpeedMs, const FJetControlParams& J)
	{
		const double Corner = ReferenceSpeed(J.CornerSpeed);
		const double LiftAccelMax = FMath::DegreesToRadians<double>(J.PitchRate) * Corner;
		return LiftAccelMax * FMath::Min(1.0, FMath::Square(FMath::Max(0.0, SpeedMs) / Corner));
	}

	FVector ControlAccelWorld(const FVector& Nose, const FVector& VelocityMs, const FVector& GravityMs2, const FJetCommand& Cmd, const FJetControlParams& J, float Dt)
	{
		const FVector N = Nose.GetSafeNormal();
		const double Speed = VelocityMs.Size();
		const FVector Thrust = N * ThrustAccel(Cmd.Throttle, Cmd.bAfterburner, J);
		// Capped at 1 / Dt so one step can at most bring the ship to rest, never reverse it (see the header).
		double DragRate = DragCoefficient(J) * Speed;
		if (Dt > UE_KINDA_SMALL_NUMBER)
		{
			DragRate = FMath::Min(DragRate, 1.0 / Dt);
		}
		const FVector Drag = -VelocityMs * DragRate;
		// Lift removes the velocity across the nose and carries the weight, up to what the speed allows.
		const FVector VelocityAcross = VelocityMs - N * FVector::DotProduct(VelocityMs, N);
		const FVector GravityAcross = GravityMs2 - N * FVector::DotProduct(GravityMs2, N);
		const FVector Lift = (-VelocityAcross * J.AlignGain - GravityAcross).GetClampedToMaxSize(LiftCap(Speed, J));
		return Thrust + Drag + Lift;
	}

	FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, bool bGravity, const FJetCommand& Cmd, const FJetControlParams& J, const FShipFlightParams& P, float Dt)
	{
		const FVector Gravity = FlightMath::GravityAccel(bGravity, P);
		const FVector Velocity = VelocityCmS / FlightMath::CmPerMeter;
		return (Gravity + ControlAccelWorld(ControlWorld.GetForwardVector(), Velocity, Gravity, Cmd, J, Dt)) * FlightMath::CmPerMeter;
	}

	double TurnFactor(double SpeedMs, const FJetControlParams& J)
	{
		const double Floor = FMath::Clamp<double>(J.MinTurnFactor, 0.0, FlightParamLimits::MaxTurnFactor);
		if (SpeedMs <= UE_KINDA_SMALL_NUMBER)
		{
			return Floor;
		}
		const double Corner = ReferenceSpeed(J.CornerSpeed);
		return FMath::Clamp(FMath::Min(SpeedMs / Corner, Corner / SpeedMs), Floor, 1.0);
	}

	FVector MaxPilotRates(double SpeedMs, const FJetControlParams& J)
	{
		const double Factor = TurnFactor(SpeedMs, J);
		return FVector(J.RollRate, J.PitchRate * Factor, J.YawRate * Factor);
	}

	FVector TargetPilotRates(const FJetCommand& Cmd, const FQuat& ControlWorld, double SpeedMs, const FJetControlParams& J)
	{
		const FVector Max = MaxPilotRates(SpeedMs, J);
		FVector Rates(Cmd.Roll * Max.X, Cmd.Pitch * Max.Y, Cmd.Yaw * Max.Z);
		if (Cmd.bAutoLevel)
		{
			// FCS_Jet's level-off: proportional on the pitch and roll angles. Roll is the faster axis, so it
			// wins and the pitch term becomes accurate as the wings come level. Yaw stays with the player.
			float PitchDeg = 0.f;
			float RollDeg = 0.f;
			FlightMath::PitchRollDeg(ControlWorld, PitchDeg, RollDeg);
			Rates.X = FMath::Clamp<double>(-RollDeg * J.AutoLevelGain, -Max.X, Max.X);
			Rates.Y = FMath::Clamp<double>(-PitchDeg * J.AutoLevelGain, -Max.Y, Max.Y);
		}
		return Rates;
	}

	FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, double SpeedMs, const FJetCommand& Cmd, const FJetControlParams& J)
	{
		const FVector Current = FlightMath::AngVelToPilotRates(ControlWorld.UnrotateVector(AngVelWorld));
		const FVector Accel = FlightMath::RateControl(Current, TargetPilotRates(Cmd, ControlWorld, SpeedMs, J), J.ControlInterpSpeed, J.MaxAngularAccel);
		return ControlWorld.RotateVector(FlightMath::PilotRatesToAngVel(Accel));
	}

	bool IsStickLooking(const FVector2D& Stick, const FJetControlParams& J)
	{
		return Stick.SizeSquared() > FMath::Square(J.StickLookEngageThreshold);
	}

	FVector2D UpdateFreeLook(const FVector2D& Offset, const FVector2D& MouseDelta, const FVector2D& Stick, bool bLooking, float Dt, const FJetControlParams& J)
	{
		if (!bLooking)
		{
			return FMath::Vector2DInterpTo(Offset, FVector2D::ZeroVector, Dt, J.FreeLookReturnSpeed);
		}
		// Both inputs report up as +Y (IMC_Jet flips the right stick's Y, which the engine reports as + down), so no sign flip here.
		const double PitchSign = J.bInvertFreeLookPitch ? -1.0 : 1.0;
		const double Right = MouseDelta.X * J.FreeLookSensitivity + Stick.X * J.FreeLookStickRate * Dt;
		const double Up = (MouseDelta.Y * J.FreeLookSensitivity + Stick.Y * J.FreeLookStickRate * Dt) * PitchSign;
		const double YawLimit = FMath::Clamp<double>(J.FreeLookYawLimit, 0.0, FlightParamLimits::MaxFreeLookYaw);
		const double PitchLimit = FMath::Clamp<double>(J.FreeLookPitchLimit, 0.0, FlightParamLimits::MaxFreeLookPitch);
		return FVector2D(FMath::Clamp(Offset.X + Right, -YawLimit, YawLimit), FMath::Clamp(Offset.Y + Up, -PitchLimit, PitchLimit));
	}

	FRotator ArmRotation(const FVector2D& FreeLookOffset, float MeshYawOffsetDeg)
	{
		return FRotator(FreeLookOffset.Y, MeshYawOffsetDeg + FreeLookOffset.X, 0.0);
	}

	float UpdateFOV(float CurrentFOV, bool bAfterburner, float Dt, const FJetControlParams& J)
	{
		const float Target = FMath::Clamp(J.BaseFOV + (bAfterburner ? J.AfterburnerFOVBonus : 0.f), FlightParamLimits::MinCameraFOV, FlightParamLimits::MaxCameraFOV);
		return FMath::FInterpTo(CurrentFOV, Target, Dt, J.FOVInterpSpeed);
	}
}
