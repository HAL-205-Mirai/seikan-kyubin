#include "FlightVisualTilt.h"

#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"

void FFlightVisualTilt::Reset()
{
	RollDeg = 0.f;
	PitchDeg = 0.f;
}

void FFlightVisualTilt::Update(const FFlightCommand& Cmd, float BodyPitchDeg, float Dt, const FFlightControlParams& C)
{
	const float Lim = FMath::Clamp(C.MaxPitch, 0.f, FlightCoreLimits::MaxPitch);
	const float Vis = FMath::Clamp(C.MaxVisualPitch, 0.f, FlightCoreLimits::MaxVisualPitch);
	const float TargetRoll = Cmd.Turn * FMath::Clamp(C.MaxVisualRoll, 0.f, FlightCoreLimits::MaxVisualRoll);

	// The extra pitch may only carry the body up to +/- Lim: at the limit it is 0, past it pulls back.
	float Lo = FMath::Max(-Vis, -Lim - BodyPitchDeg);
	float Hi = FMath::Min(Vis, Lim - BodyPitchDeg);
	if (BodyPitchDeg > Lim + Vis)
	{
		Lo = Hi = -Vis; // beyond reach: nose down as far as the model can
	}
	else if (BodyPitchDeg < -Lim - Vis)
	{
		Lo = Hi = Vis;
	}
	const float TargetPitch = FMath::Clamp(Cmd.Pitch * Vis, Lo, Hi);

	// FInterpTo lands on the target when the speed is not above 0, or the step is long enough to reach it.
	RollDeg = FMath::FInterpTo(RollDeg, TargetRoll, Dt, C.VisualTiltSpeed);
	PitchDeg = FMath::FInterpTo(PitchDeg, TargetPitch, Dt, C.VisualTiltSpeed);
	// The body pitched this tick and moved the window: the eased value must not sit outside it even midway.
	PitchDeg = FMath::Clamp(PitchDeg, Lo, Hi);
}

FQuat FFlightVisualTilt::MeshRotation(const FFlightBodyParams& P, const FQuat& ControlFrameOffset) const
{
	// Pitch up and roll right are both negative about their axes (see FlightCoreMath::PilotRatesToAngVel). Pitch is the outer
	// rotation, so the roll turns about the nose after the pitch has raised it.
	const FQuat Tilt = FQuat(FVector::RightVector, FMath::DegreesToRadians(-PitchDeg)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-RollDeg));
	const FQuat C = FlightCoreMath::MeshFromControl(P);
	return C * (Tilt * ControlFrameOffset) * C.Inverse();
}
