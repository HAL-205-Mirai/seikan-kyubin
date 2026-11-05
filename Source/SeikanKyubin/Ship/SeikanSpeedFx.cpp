#include "Ship/SeikanSpeedFx.h"

#include "FlightCoreMath.h"
#include "Ship/SeikanShipTuning.h"

namespace
{
	/** Fading out, the lines' strength lands on 0 below this. */
	constexpr float DustStrengthFloor = 0.01f;

	/** A ship speed this far under TrailMinSpeedMs counts as at it, m/s: in a drift physics leaves the speed a hair under the cap. */
	constexpr double TrailMinSpeedToleranceMs = 0.05;

	/** The share of the lit lines the camera's speed asks for, 0-1. */
	double DustTarget(const double CameraSpeedMs, const double MinSpeedMs, const double TopSpeedMs)
	{
		return TopSpeedMs > MinSpeedMs
			? FMath::Clamp((CameraSpeedMs - MinSpeedMs) / (TopSpeedMs - MinSpeedMs), 0.0, 1.0)
			: (CameraSpeedMs > MinSpeedMs ? 1.0 : 0.0);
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

	const float Target = In.bActive ? static_cast<float>(DustTarget(CameraSpeedMs, Numbers.DustMinSpeedMs, In.TopSpeedMs)) : 0.f;
	const float Ease = Numbers.DustFollowRate > 0.f ? 1.f - FMath::Exp(-Numbers.DustFollowRate * In.Dt) : 1.f;
	Frame.DustStrength = Last.DustStrength + (Target - Last.DustStrength) * Ease;
	if (Target == 0.f && Frame.DustStrength < DustStrengthFloor)
	{
		Frame.DustStrength = 0.f;
	}

	Frame.bTrailEmit = In.bActive && In.ShipSpeedMs >= Numbers.TrailMinSpeedMs - TrailMinSpeedToleranceMs;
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
