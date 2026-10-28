#include "FlightVisualTilt.h"

#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"

void FFlightVisualTilt::Reset()
{
	RollDeg = 0.f;
	PitchDeg = 0.f;
}

void FFlightVisualTilt::Update(const FFlightCommand& Cmd, float Dt, const FFlightControlParams& C)
{
	const float TargetRoll = Cmd.Turn * FMath::Clamp(C.MaxVisualRoll, 0.f, FlightCoreLimits::MaxVisualRoll);
	const float TargetPitch = Cmd.Pitch * FMath::Clamp(C.MaxVisualPitch, 0.f, FlightCoreLimits::MaxVisualPitch);

	// FInterpTo lands on the target when the speed is not above 0, or the step is long enough to reach it.
	RollDeg = FMath::FInterpTo(RollDeg, TargetRoll, Dt, C.VisualTiltSpeed);
	PitchDeg = FMath::FInterpTo(PitchDeg, TargetPitch, Dt, C.VisualTiltSpeed);
}

FQuat FFlightVisualTilt::MeshRotation(const FFlightBodyParams& P) const
{
	// Pitch up and roll right are both negative about their axes (see FlightCoreMath::PilotRatesToAngVel). Pitch is the outer
	// rotation, so the roll turns about the nose after the pitch has raised it.
	const FQuat Tilt = FQuat(FVector::RightVector, FMath::DegreesToRadians(-PitchDeg)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-RollDeg));
	const FQuat C = FlightCoreMath::MeshFromControl(P);
	return C * Tilt * C.Inverse();
}
