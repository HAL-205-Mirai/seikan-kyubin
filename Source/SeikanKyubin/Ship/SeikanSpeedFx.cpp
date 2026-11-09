#include "Ship/SeikanSpeedFx.h"

#include "FlightCoreMath.h"
#include "Ship/SeikanShipTuning.h"

namespace
{
	/** Fading out, an effect's strength lands on 0 below this. */
	constexpr float SpeedFxStrengthFloor = 0.01f;

	/** How far a speed is from MinSpeedMs to FullSpeedMs, 0-1; a switch at MinSpeedMs when they leave no room between them. */
	double SpeedFxShare(const double SpeedMs, const double MinSpeedMs, const double FullSpeedMs)
	{
		return FullSpeedMs > MinSpeedMs
			? FMath::Clamp((SpeedMs - MinSpeedMs) / (FullSpeedMs - MinSpeedMs), 0.0, 1.0)
			: (SpeedMs > MinSpeedMs ? 1.0 : 0.0);
	}

	/** A strength moved toward Target at Rate per second (0 = at once). */
	float SpeedFxEase(const float Strength, const float Target, const float Rate, const float Dt)
	{
		const float Ease = Rate > 0.f ? 1.f - FMath::Exp(-Rate * Dt) : 1.f;
		const float Eased = Strength + (Target - Strength) * Ease;
		return Target == 0.f && Eased < SpeedFxStrengthFloor ? 0.f : Eased;
	}
}

FSeikanSpeedFxFrame FSeikanSpeedFx::Step(const FSeikanSpeedFxInput& In, const USeikanShipTuning& Numbers)
{
	if (In.Dt <= 0.f)
	{
		// The last frame's jump has been handed over already; a step without time must not ask for it again.
		Last.bTrailJumped = false;
		return Last;
	}

	// Coming back to the ship: what the camera did while away is not flow. The tips keep their history, so a jump
	// made in the same step as the change of possession is still reported.
	if (In.bActive != bWasActive)
	{
		bHasPreviousCamera = false;
		bWasActive = In.bActive;
	}

	const double JumpCm = static_cast<double>(Numbers.TrailJumpResetM) * FlightCoreMath::CmPerMeter;
	const bool bTipJumped = bHasPreviousTips
		&& (FVector::DistSquared(In.TipLeftCm, PreviousTipLeftCm) > FMath::Square(JumpCm)
			|| FVector::DistSquared(In.TipRightCm, PreviousTipRightCm) > FMath::Square(JumpCm));

	// A tip's jump or a camera cut is not flow: it would light every line for one frame.
	const bool bCameraCut = bHasPreviousCamera
		&& FVector::DistSquared(In.CameraCm, PreviousCameraCm) > FMath::Square(JumpCm);
	const FVector DeltaCm = bHasPreviousCamera && !bTipJumped && !bCameraCut ? In.CameraCm - PreviousCameraCm : FVector::ZeroVector;
	PreviousCameraCm = In.CameraCm;
	PreviousTipLeftCm = In.TipLeftCm;
	PreviousTipRightCm = In.TipRightCm;
	bHasPreviousCamera = true;
	bHasPreviousTips = true;

	const FVector VelocityMs = DeltaCm / (static_cast<double>(In.Dt) * FlightCoreMath::CmPerMeter);
	const double CameraSpeedMs = VelocityMs.Size();
	const double MaxFlowMs = FMath::Max<double>(Numbers.DustMaxFlowMs, 0.0);
	const double FlowScale = CameraSpeedMs > MaxFlowMs ? MaxFlowMs / CameraSpeedMs : 1.0;

	FSeikanSpeedFxFrame Frame;
	Frame.FlowMs = VelocityMs * FlowScale;

	const float DustGoal = In.bActive ? static_cast<float>(SpeedFxShare(CameraSpeedMs, Numbers.DustMinSpeedMs, In.TopSpeedMs)) : 0.f;
	Frame.DustStrength = SpeedFxEase(Last.DustStrength, DustGoal, Numbers.DustFollowRate, In.Dt);

	// New points fade out before the tips stop laying them, so a trail never ends in a bright flat cut.
	const float TrailGoal = In.bActive ? static_cast<float>(SpeedFxShare(In.ShipSpeedMs, Numbers.TrailMinSpeedMs, Numbers.TrailFullSpeedMs)) : 0.f;
	Frame.TrailStrength = SpeedFxEase(Last.TrailStrength, TrailGoal, Numbers.TrailFollowRate, In.Dt);
	Frame.bTrailEmit = In.bActive && Frame.TrailStrength > 0.f;
	Frame.TrailLifetimeS = In.ShipSpeedMs > 0.0
		? FMath::Min(Numbers.TrailLifetimeS, static_cast<float>(Numbers.TrailMaxLengthM / In.ShipSpeedMs))
		: Numbers.TrailLifetimeS;
	Frame.bTrailJumped = bTipJumped;

	Last = Frame;
	return Frame;
}

FVector2D FSeikanSpeedFx::ViewExtents(const float HorizontalFOVDeg, const float Aspect)
{
	const double HalfWidth = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(HorizontalFOVDeg) * 0.5));
	return FVector2D(HalfWidth, Aspect > 0.f ? HalfWidth / Aspect : HalfWidth);
}
