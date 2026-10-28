#include "FlightControlMath.h"

#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"

namespace FlightControlMath
{
	FFlightCommand ShapeInput(const FFlightRawInput& Raw, const FFlightBodyParams& P, const FFlightControlParams& C)
	{
		FFlightCommand Out;
		Out.Pitch = FlightCoreMath::ShapeAxis(Raw.Pitch, P.StickDeadzone, P.StickExponent) * (C.bInvertPitch ? -1.f : 1.f);
		Out.Turn = FlightCoreMath::ShapeAxis(Raw.Turn, P.StickDeadzone, P.StickExponent);
		Out.Thrust = FlightCoreMath::ShapeTrigger(FMath::Max(Raw.Throttle, 0.f), P.TriggerDeadzone);
		Out.bAfterburner = Raw.bAfterburner && Out.Thrust > 0.f;
		// Whether the trigger is pulled makes no difference: a centred pitch levels off whenever it is released.
		Out.bAutoLevel = Raw.bAutoLevel || FMath::IsNearlyZero(Out.Pitch);
		return Out;
	}

	double SpeedLimit(bool bAfterburner, const FFlightControlParams& C)
	{
		const double Boost = bAfterburner ? FMath::Max<double>(C.AfterburnerMultiplier, FlightCoreLimits::MinAfterburnerMultiplier) : 1.0;
		return C.TopSpeed * Boost;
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
}
