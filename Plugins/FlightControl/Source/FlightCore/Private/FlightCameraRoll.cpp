#include "FlightCameraRoll.h"

#include "FlightCoreLimits.h"

void FFlightCameraRoll::Reset()
{
	RollDeg = 0.f;
}

void FFlightCameraRoll::Update(float YawRateDeg, float Dt, const FFlightControlParams& C)
{
	if (Dt <= 0.f)
	{
		return; // nothing moves without a step
	}
	// The yaw rate's share of the turn rate; no share to take without a turn rate, so none.
	const float TurnRate = FMath::Max(C.TurnRate, 0.f);
	const float Share = TurnRate > 0.f ? FMath::Clamp(YawRateDeg / TurnRate, -1.f, 1.f) : 0.f;
	float Target = Share * FMath::Clamp(C.CameraRollMax, 0.f, FlightCoreLimits::MaxCameraRoll);
	if (FMath::Abs(Share) < FMath::Max(C.CameraRollDeadzone, 0.f))
	{
		Target = 0.f; // inside the deadzone the camera does not roll
	}
	const float Speed = FMath::Max(C.CameraRollInterpSpeed, 0.f);
	if (Speed <= 0.f)
	{
		RollDeg = Target;
		return;
	}
	RollDeg += (Target - RollDeg) * (1.f - FMath::Exp(-Speed * Dt));
}
