#include "FlightCoreMath.h"

namespace FlightCoreMath
{
	FVector2D ShapeStick(const FVector2D& Raw, float Deadzone, float Exponent)
	{
		const double Dz = FMath::Clamp<double>(Deadzone, 0.0, FlightCoreLimits::MaxDeadzone);
		const double Exp = FMath::Max<double>(Exponent, FlightCoreLimits::MinStickExponent);
		const double Magnitude = Raw.Size();
		if (Magnitude <= Dz || Magnitude <= UE_KINDA_SMALL_NUMBER)
		{
			return FVector2D::ZeroVector;
		}
		const double Scaled = (FMath::Min(Magnitude, 1.0) - Dz) / (1.0 - Dz);
		return Raw / Magnitude * FMath::Pow(Scaled, Exp);
	}

	float ShapeAxis(float Raw, float Deadzone, float Exponent)
	{
		const float Magnitude = static_cast<float>(ShapeStick(FVector2D(FMath::Abs(Raw), 0.0), Deadzone, Exponent).X);
		return FMath::Clamp(FMath::Sign(Raw) * Magnitude, -1.f, 1.f);
	}

	float ShapeTrigger(float Raw, float Deadzone)
	{
		const float Dz = FMath::Clamp(Deadzone, 0.f, FlightCoreLimits::MaxDeadzone);
		const float Value = FMath::Clamp(Raw, 0.f, 1.f);
		return Value <= Dz ? 0.f : (Value - Dz) / (1.f - Dz);
	}

	FVector2D MouseToStick(const FVector2D& MouseDelta, float Sensitivity)
	{
		return FVector2D(
			FMath::Clamp(MouseDelta.X * Sensitivity, -1.0, 1.0),
			FMath::Clamp(MouseDelta.Y * Sensitivity, -1.0, 1.0));
	}

	FVector2D CombineLook(const FVector2D& Stick, const FVector2D& Mouse)
	{
		return FVector2D(
			FMath::Abs(Mouse.X) > FMath::Abs(Stick.X) ? Mouse.X : Stick.X,
			FMath::Abs(Mouse.Y) > FMath::Abs(Stick.Y) ? Mouse.Y : Stick.Y);
	}

	FQuat MeshFromControl(const FFlightBodyParams& P)
	{
		return FQuat(FRotator(0.0, P.MeshYawOffsetDeg, 0.0));
	}

	FQuat ControlToWorld(const FQuat& MeshWorld, const FFlightBodyParams& P)
	{
		return MeshWorld * MeshFromControl(P);
	}

	void PitchRollDeg(const FQuat& ControlWorld, float& OutPitchDeg, float& OutRollDeg)
	{
		const FVector Forward = ControlWorld.GetForwardVector();
		const FVector Right = ControlWorld.GetRightVector();
		const FVector Up = ControlWorld.GetUpVector();
		OutPitchDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Forward.Z, -1.0, 1.0))));
		OutRollDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-Right.Z, Up.Z)));
	}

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

	FVector PilotRatesToAngVel(const FVector& PilotRatesDeg)
	{
		// Roll right lowers +Y toward -Z (negative about +X); pitch up raises +X toward +Z
		// (negative about +Y); yaw right turns +X toward +Y (positive about +Z).
		return FVector(-PilotRatesDeg.X, -PilotRatesDeg.Y, PilotRatesDeg.Z) * (UE_PI / 180.0);
	}

	FVector AngVelToPilotRates(const FVector& AngVelRad)
	{
		return FVector(-AngVelRad.X, -AngVelRad.Y, AngVelRad.Z) * (180.0 / UE_PI);
	}

	FVector RateControl(const FVector& CurrentPilotRates, const FVector& TargetPilotRates, float Gain, float MaxAccel)
	{
		const FVector Accel = (TargetPilotRates - CurrentPilotRates) * Gain;
		const double Cap = MaxAccel;
		return FVector(FMath::Clamp(Accel.X, -Cap, Cap), FMath::Clamp(Accel.Y, -Cap, Cap), FMath::Clamp(Accel.Z, -Cap, Cap));
	}

	FVector TorqueForAngularAccel(const FQuat& InertiaWorld, const FVector& PrincipalInertia, const FVector& AlphaWorld)
	{
		const FVector AlphaLocal = InertiaWorld.UnrotateVector(AlphaWorld);
		return InertiaWorld.RotateVector(PrincipalInertia * AlphaLocal);
	}

	FQuat IntegrateRotation(const FQuat& Rotation, const FVector& AngVelWorld, float Dt)
	{
		const double Speed = AngVelWorld.Size();
		if (Speed * Dt <= UE_SMALL_NUMBER)
		{
			return Rotation;
		}
		const FQuat Delta(AngVelWorld / Speed, Speed * Dt);
		return (Delta * Rotation).GetNormalized();
	}
}
