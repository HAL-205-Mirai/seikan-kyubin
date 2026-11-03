#include "FlightChaseCamera.h"

#include "FlightControlMath.h"
#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"

namespace
{
	/** The boom's pitch stays this far short of vertical, so its yaw stays defined. */
	constexpr double MaxBoomPitchDeg = 89.0;

	/** A view this close to vertical (|Z| of the unit view) has no horizon to keep level against world up. */
	constexpr double MaxLevelViewZ = 0.999;

	/** The share of the way an exponential ease covers in Dt at Rate (all of it at Rate 0). */
	double EaseAlpha(double Rate, double Dt)
	{
		return Rate > 0.0 ? 1.0 - FMath::Exp(-Rate * Dt) : 1.0;
	}
}

void FFlightChaseCamera::Reset()
{
	bStarted = false;
}

FQuat FFlightChaseCamera::Update(const FVector& ShipCm, const FVector& Nose, const FVector2D& FreeLookDeg, double SpeedMs,
	float Dt, bool bSnap, const FFlightControlParams& C)
{
	const FRotator Boom = BoomRotation(Nose, FreeLookDeg);
	const FVector Desired = BoomPoint(ShipCm, Boom, C);
	const float TiltTarget = FMath::Clamp(C.CameraSpeedTiltDeg, 0.f, FlightCoreLimits::MaxCameraSpeedTilt)
		* static_cast<float>(SpeedRatio(SpeedMs, C));
	const double LagSpeed = FMath::Max<double>(C.CameraLagSpeed, 0.0);
	if (!bStarted || bSnap)
	{
		LocationCm = Desired;
		TiltDeg = TiltTarget;
		bStarted = true;
	}
	else if (Dt > 0.f)
	{
		LocationCm = LagSpeed > 0.0 ? FMath::Lerp(LocationCm, Desired, EaseAlpha(LagSpeed, Dt)) : Desired;
		TiltDeg += (TiltTarget - TiltDeg) * static_cast<float>(EaseAlpha(FMath::Max<double>(C.CameraTiltInterpSpeed, 0.0), Dt));
	}

	// Aim from the lagged position so the ship stays centred, the horizon level against world up; a view straight up
	// or down levels against the boom's right instead. Then lift the view by the tilt.
	FVector View = ShipCm - LocationCm;
	if (View.IsNearlyZero())
	{
		View = Boom.Vector();
	}
	const FVector ViewDir = View.GetSafeNormal();
	const FQuat Look = FMath::Abs(ViewDir.Z) < MaxLevelViewZ
		? FRotationMatrix::MakeFromXZ(ViewDir, FVector::UpVector).ToQuat()
		: FRotationMatrix::MakeFromXY(ViewDir, FRotationMatrix(Boom).GetUnitAxis(EAxis::Y)).ToQuat();
	return Look * FRotator(TiltDeg, 0.0, 0.0).Quaternion();
}

FRotator FFlightChaseCamera::BoomRotation(const FVector& Nose, const FVector2D& FreeLookDeg)
{
	const FRotator Level = Nose.Rotation();
	return FRotator(FMath::Clamp(Level.Pitch + FreeLookDeg.Y, -MaxBoomPitchDeg, MaxBoomPitchDeg), Level.Yaw + FreeLookDeg.X, 0.0);
}

FVector FFlightChaseCamera::BoomPoint(const FVector& ShipCm, const FRotator& Boom, const FFlightControlParams& C)
{
	const FRotationMatrix Frame(Boom);
	return ShipCm - Frame.GetUnitAxis(EAxis::X) * (FMath::Max<double>(C.ArmLength, 0.0) * FlightCoreMath::CmPerMeter)
		+ Frame.GetUnitAxis(EAxis::Z) * (static_cast<double>(C.CameraHeight) * FlightCoreMath::CmPerMeter);
}

double FFlightChaseCamera::SpeedRatio(double SpeedMs, const FFlightControlParams& C)
{
	const double Top = FlightControlMath::SpeedLimit(true, C);
	return Top > 0.0 ? FMath::Clamp(SpeedMs / Top, 0.0, 1.0) : 0.0;
}

float FFlightChaseCamera::TargetFOV(double SpeedMs, const FFlightControlParams& C, const TOptional<float>& OverrideFOV)
{
	const float Target = OverrideFOV.IsSet()
		? OverrideFOV.GetValue()
		: C.BaseFOV + FMath::Max(C.AfterburnerFOVBonus, 0.f) * static_cast<float>(SpeedRatio(SpeedMs, C));
	return FMath::Clamp(Target, FlightCoreLimits::MinCameraFOV, FlightCoreLimits::MaxCameraFOV);
}

float FFlightChaseCamera::UpdateFOV(float CurrentFOV, double SpeedMs, float Dt, const FFlightControlParams& C,
	const TOptional<float>& OverrideFOV)
{
	if (Dt <= 0.f)
	{
		return CurrentFOV;
	}
	const float Target = TargetFOV(SpeedMs, C, OverrideFOV);
	return CurrentFOV + (Target - CurrentFOV) * static_cast<float>(EaseAlpha(FMath::Max<double>(C.FOVInterpSpeed, 0.0), Dt));
}
