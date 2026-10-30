#include "Flight/Control/OuterWilds/OuterWildsControlMath.h"

#include "Flight/Control/FlightMath.h"

namespace OuterWildsMath
{
	FShipInput ShapeInput(const FShipRawInput& Raw, const FShipFlightParams& P)
	{
		FShipInput Out;
		if (Raw.bBrake)
		{
			// The brake takes over: no thrust or turn from the player; the ship levels itself.
			Out.bBrake = true;
			Out.bAutoLevel = true;
			return Out;
		}
		Out.Translate = FlightMath::ShapeStick(Raw.Translate, P.StickDeadzone, P.StickExponent);
		Out.Look = FlightMath::CombineLook(
			FlightMath::ShapeStick(Raw.Look, P.StickDeadzone, P.StickExponent),
			FlightMath::MouseToStick(Raw.LookMouse, P.MouseSensitivity));
		Out.Vertical = FlightMath::ShapeTrigger(Raw.ThrustUp, P.TriggerDeadzone) - FlightMath::ShapeTrigger(Raw.ThrustDown, P.TriggerDeadzone);
		Out.Roll = FMath::Clamp(Raw.Roll, -1.f, 1.f);
		Out.bAutoLevel = Raw.bAutoLevel;
		return Out;
	}

	FVector ThrustAccelControl(const FShipInput& In, const FShipFlightParams& P)
	{
		const double Forward = In.Translate.Y;
		const double Right = In.Translate.X;
		return FVector(
			Forward >= 0.0 ? Forward * P.ForwardAccel : Forward * P.BackAccel,
			Right * P.LateralAccel,
			In.Vertical >= 0.f ? In.Vertical * P.UpAccel : In.Vertical * P.DownAccel);
	}

	FVector ThrustInputForAccel(const FVector& AccelControl, const FShipFlightParams& P)
	{
		const auto Axis = [](double Accel, float Positive, float Negative)
		{
			const double Max = Accel >= 0.0 ? Positive : Negative;
			return Max > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Accel / Max, -1.0, 1.0) : 0.0;
		};
		return FVector(
			Axis(AccelControl.X, P.ForwardAccel, P.BackAccel),
			Axis(AccelControl.Y, P.LateralAccel, P.LateralAccel),
			Axis(AccelControl.Z, P.UpAccel, P.DownAccel));
	}

	FVector BrakeAccelWorld(const FQuat& ControlWorld, const FVector& VelocityMs, bool bGravity, const FShipFlightParams& P)
	{
		const FVector Stop = (-VelocityMs * P.BrakeGain).GetClampedToMaxSize(FMath::Max(P.BrakeAccel, 0.f));
		const FVector Up = ControlWorld.GetUpVector();
		if (!bGravity || Up.Z <= UE_KINDA_SMALL_NUMBER)
		{
			return Stop;
		}
		// Tilted, the bottom thrusters push harder so their vertical share still equals the weight.
		return Stop + Up * FMath::Min(static_cast<double>(P.Gravity) / Up.Z, static_cast<double>(P.UpAccel));
	}

	FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, const FShipInput& In, const FShipFlightParams& P)
	{
		const FVector Thrust = In.bBrake
			? BrakeAccelWorld(ControlWorld, VelocityCmS / FlightMath::CmPerMeter, In.bGravity, P)
			: ControlWorld.RotateVector(ThrustAccelControl(In, P));
		return (Thrust + FlightMath::GravityAccel(In.bGravity, P)) * FlightMath::CmPerMeter;
	}

	FVector TargetPilotRates(const FShipInput& In, const FQuat& ControlWorld, const FShipFlightParams& P)
	{
		const double PitchSign = P.bInvertPitch ? -1.0 : 1.0;
		FVector Rates(In.Roll * P.RollRate, In.Look.Y * PitchSign * P.MaxPitchRate, In.Look.X * P.MaxYawRate);

		if (In.bAutoLevel)
		{
			// Rotate the control up vector onto world up about a horizontal axis. That axis is
			// perpendicular to the control up vector, so leveling never needs yaw.
			const FVector Up = ControlWorld.GetUpVector();
			FVector Axis = FVector::CrossProduct(Up, FVector::UpVector);
			const double SinAngle = Axis.Size();
			const double Angle = FMath::Atan2(SinAngle, FVector::DotProduct(Up, FVector::UpVector));
			if (SinAngle > UE_KINDA_SMALL_NUMBER)
			{
				Axis /= SinAngle;
			}
			else
			{
				// Level (angle 0) or exactly inverted (angle pi): roll about the nose.
				Axis = ControlWorld.GetForwardVector();
			}
			const FVector Level = FlightMath::AngVelToPilotRates(ControlWorld.UnrotateVector(Axis * (P.LevelGain * Angle)));
			Rates.X = FMath::Clamp<double>(Level.X, -P.RollRate, P.RollRate);
			Rates.Y = FMath::Clamp<double>(Level.Y, -P.MaxPitchRate, P.MaxPitchRate);
		}
		return Rates;
	}

	FVector RateControl(const FVector& CurrentPilotRates, const FVector& TargetPilotRates, const FShipFlightParams& P)
	{
		return FlightMath::RateControl(CurrentPilotRates, TargetPilotRates, P.RateGain, P.MaxAngularAccel);
	}

	FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FShipInput& In, const FShipFlightParams& P)
	{
		const FVector Current = FlightMath::AngVelToPilotRates(ControlWorld.UnrotateVector(AngVelWorld));
		const FVector Accel = RateControl(Current, TargetPilotRates(In, ControlWorld, P), P);
		return ControlWorld.RotateVector(FlightMath::PilotRatesToAngVel(Accel));
	}
}
