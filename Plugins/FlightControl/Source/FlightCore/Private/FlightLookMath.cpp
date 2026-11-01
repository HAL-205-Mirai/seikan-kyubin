#include "FlightLookMath.h"

#include "FlightCoreLimits.h"

namespace FlightLookMath
{
	bool IsStickLooking(const FVector2D& Stick, const FFlightControlParams& C)
	{
		return Stick.SizeSquared() > FMath::Square(C.StickLookEngageThreshold);
	}

	FVector2D UpdateFreeLook(const FVector2D& Offset, const FVector2D& MouseDelta, const FVector2D& Stick, bool bLooking, float Dt, const FFlightControlParams& C)
	{
		if (!bLooking)
		{
			return FMath::Vector2DInterpTo(Offset, FVector2D::ZeroVector, Dt, C.FreeLookReturnSpeed);
		}
		// Both inputs report up as +Y (the input mapping flips the right stick's Y, which the engine reports as + down), so no sign flip here.
		const double PitchSign = C.bInvertFreeLookPitch ? -1.0 : 1.0;
		const double Right = MouseDelta.X * C.FreeLookSensitivity + Stick.X * C.FreeLookStickRate * Dt;
		const double Up = (MouseDelta.Y * C.FreeLookSensitivity + Stick.Y * C.FreeLookStickRate * Dt) * PitchSign;
		const double YawLimit = FMath::Clamp<double>(C.FreeLookYawLimit, 0.0, FlightCoreLimits::MaxFreeLookYaw);
		const double PitchLimit = FMath::Clamp<double>(C.FreeLookPitchLimit, 0.0, FlightCoreLimits::MaxFreeLookPitch);
		return FVector2D(FMath::Clamp(Offset.X + Right, -YawLimit, YawLimit), FMath::Clamp(Offset.Y + Up, -PitchLimit, PitchLimit));
	}

	FRotator ArmRotation(const FVector2D& FreeLookOffset, float MeshYawOffsetDeg)
	{
		return FRotator(FreeLookOffset.Y, MeshYawOffsetDeg + FreeLookOffset.X, 0.0);
	}

	float UpdateFOV(float CurrentFOV, bool bAfterburner, float Dt, const FFlightControlParams& C, TOptional<float> OverrideFOV)
	{
		const float Target = OverrideFOV.IsSet() ? OverrideFOV.GetValue() : C.BaseFOV + (bAfterburner ? C.AfterburnerFOVBonus : 0.f);
		return FMath::FInterpTo(CurrentFOV, FMath::Clamp(Target, FlightCoreLimits::MinCameraFOV, FlightCoreLimits::MaxCameraFOV), Dt, C.FOVInterpSpeed);
	}
}
