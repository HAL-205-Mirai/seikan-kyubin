#include "Flight/Control/Drive/DriveControlMath.h"

#include "Flight/Control/FlightMath.h"

namespace DriveMath
{
	namespace
	{
		/** Horizontal right of the heading; the body's right, flattened, when the nose points straight up or down. */
		FVector LevelRight(const FQuat& ControlWorld)
		{
			FVector Right = FVector::CrossProduct(FVector::UpVector, ControlWorld.GetForwardVector());
			if (Right.SizeSquared() < UE_KINDA_SMALL_NUMBER)
			{
				Right = ControlWorld.GetRightVector();
				Right.Z = 0.0;
			}
			return Right.GetSafeNormal();
		}
	}

	FDriveCommand ShapeInput(const FDriveRawInput& Raw, const FShipFlightParams& P)
	{
		FDriveCommand Out;
		// Turn and thrust are separate controls, like Jet's pitch and roll: shaped per axis, so W + A is a full turn
		// at full thrust and a little sideways drift on the stick does not turn.
		Out.Turn = FlightMath::ShapeAxis(static_cast<float>(Raw.Move.X), P.StickDeadzone, P.StickExponent);
		Out.Thrust = FlightMath::ShapeAxis(static_cast<float>(Raw.Move.Y), P.StickDeadzone, P.StickExponent);
		Out.Aim = FlightMath::CombineLook(
			FlightMath::ShapeStick(Raw.Look, P.StickDeadzone, P.StickExponent),
			FlightMath::MouseToStick(Raw.LookMouse, P.MouseSensitivity));
		return Out;
	}

	FJetRawInput JetInput(const FDriveRawInput& Raw)
	{
		FJetRawInput Out;
		Out.Throttle = Raw.Throttle;
		Out.bAfterburner = Raw.bAfterburner;
		return Out;
	}

	double StickThrustAccel(float Thrust, double ForwardSpeedMs, const FDriveControlParams& D)
	{
		const double Accel = FMath::Clamp(Thrust, -1.f, 1.f) * static_cast<double>(D.StickThrustAccel);
		if (Thrust >= 0.f || ForwardSpeedMs >= 0.0)
		{
			return Accel;
		}
		const double MaxReverse = FMath::Max<double>(D.MaxReverseSpeed, FlightParamLimits::MinReferenceSpeed);
		return Accel * FMath::Clamp(1.0 + ForwardSpeedMs / MaxReverse, 0.0, 1.0);
	}

	double EngineThrustScale(float Thrust)
	{
		return FMath::Clamp(1.0 + FMath::Min(static_cast<double>(Thrust), 0.0), 0.0, 1.0);
	}

	FVector TargetAngVelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FDriveCommand& Cmd, const FDriveControlParams& D, const FJetControlParams& J)
	{
		float PitchDeg = 0.f;
		float RollDeg = 0.f;
		FlightMath::PitchRollDeg(ControlWorld, PitchDeg, RollDeg);
		const FVector Right = LevelRight(ControlWorld);

		// Yaw: a flat turn about world up, which leaves pitch and roll alone.
		const double YawRate = Cmd.Turn * D.TurnRate + Cmd.Aim.X * D.AimYawRate;

		// Pitch: nose up is negative about the level right axis; only rotation about that axis changes the pitch.
		const double PitchSign = D.bInvertPitch ? -1.0 : 1.0;
		double PitchRate = Cmd.Aim.Y * PitchSign * D.AimPitchRate;
		const double CurrentPitchRate = -FMath::RadiansToDegrees(FVector::DotProduct(AngVelWorld, Right));
		const double Lead = J.ControlInterpSpeed > UE_KINDA_SMALL_NUMBER ? CurrentPitchRate / J.ControlInterpSpeed : 0.0;
		const double MaxPitch = FMath::Clamp<double>(D.MaxPitch, 0.0, FlightParamLimits::MaxDrivePitch);
		const double Predicted = PitchDeg + Lead;
		PitchRate = FMath::Clamp(PitchRate, (-MaxPitch - Predicted) * D.LevelGain, (MaxPitch - Predicted) * D.LevelGain);

		// Roll: back to wings level; roll right is negative about the nose.
		const double RollRate = -RollDeg * D.LevelGain;

		return (FVector::UpVector * YawRate
			- Right * PitchRate
			- ControlWorld.GetForwardVector() * RollRate) * (UE_PI / 180.0);
	}

	FVector AngularAccelWorld(const FQuat& ControlWorld, const FVector& AngVelWorld, const FDriveCommand& Cmd, const FDriveControlParams& D, const FJetControlParams& J)
	{
		const FVector Current = FlightMath::AngVelToPilotRates(ControlWorld.UnrotateVector(AngVelWorld));
		const FVector Target = FlightMath::AngVelToPilotRates(ControlWorld.UnrotateVector(TargetAngVelWorld(ControlWorld, AngVelWorld, Cmd, D, J)));
		const FVector Accel = FlightMath::RateControl(Current, Target, J.ControlInterpSpeed, J.MaxAngularAccel);
		return ControlWorld.RotateVector(FlightMath::PilotRatesToAngVel(Accel));
	}

	FVector LinearAccelWorld(const FQuat& ControlWorld, const FVector& VelocityCmS, bool bGravity, const FJetCommand& JetCmd, const FDriveCommand& Cmd, const FJetControlParams& J, const FDriveControlParams& D, const FShipFlightParams& P, float Dt)
	{
		const FVector Nose = ControlWorld.GetForwardVector();
		const double ForwardSpeed = FVector::DotProduct(VelocityCmS, Nose) / FlightMath::CmPerMeter;
		// The Jet law includes the engine's full thrust along the nose; take back the share the back stick cuts.
		const double EngineCut = (1.0 - EngineThrustScale(Cmd.Thrust)) * JetMath::ThrustAccel(JetCmd.Throttle, JetCmd.bAfterburner, J);
		return JetMath::LinearAccelWorld(ControlWorld, VelocityCmS, bGravity, JetCmd, J, P, Dt)
			+ Nose * ((StickThrustAccel(Cmd.Thrust, ForwardSpeed, D) - EngineCut) * FlightMath::CmPerMeter);
	}
}
