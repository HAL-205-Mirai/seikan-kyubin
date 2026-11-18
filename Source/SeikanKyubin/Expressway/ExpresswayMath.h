#pragma once

#include "CoreMinimal.h"
#include "Curves/RichCurve.h"

namespace SKKBExpresswayMath
{
	// The two gates and the tube between them, all in world centimetres.
	struct SEIKANKYUBIN_API FShape
	{
		FVector GateACm = FVector::ZeroVector;
		FVector GateBCm = FVector::ZeroVector;
		double GateRadiusCm = 0.0;
		double GateFieldRadiusCm = 0.0;
		double FunnelLengthCm = 0.0;
		double TubeRadiusCm = 0.0;
		double TubeFieldRadiusCm = 0.0;
	};

	// The funnel length clamped to [0, half the distance between the gates].
	SEIKANKYUBIN_API double FunnelCm(const FShape& Shape);

	// The corridor radius at AlongCm, 0 outside [0, L]. The funnel tapers each gate's radius to the tube radius.
	SEIKANKYUBIN_API double ProfileRadiusCm(const FShape& Shape, double AlongCm);

	// Where PointCm sits relative to the shape, in world centimetres.
	struct SEIKANKYUBIN_API FProbe
	{
		FVector Axis = FVector::ForwardVector;
		double LengthCm = 0.0;
		double AlongCm = 0.0;
		FVector OffsetCm = FVector::ZeroVector;
		FVector ClosestCm = FVector::ZeroVector;
		bool bInCorridor = false;
		bool bInField = false;
		bool bInRegion = false;
		// 1 in the corridor; in a field, 1 at the profile and 0 at the field's edge.
		double Depth = 0.0;
	};

	SEIKANKYUBIN_API FProbe Probe(const FShape& Shape, const FVector& PointCm);

	// True beside the tube, and in a cap unless the axial velocity clearly points out of the corridor.
	SEIKANKYUBIN_API bool IsApproaching(const FProbe& Probe, const FVector& VelocityCmS);

	// Whether the straight path from PreviousCm to CurrentCm leaves the corridor through a gate's opening. It needs
	// CurrentCm past a gate plane (before A or beyond B); the path's crossing of that plane is then its point at the
	// plane, and the crossing counts only when it lies within the profile radius at that end (the gate's own opening;
	// the edge counts). A path that left through the wall first crosses the plane outside the opening: false, even
	// though CurrentCm is past the plane. With PreviousCm equal to CurrentCm (no previous sample) the current point is
	// the crossing. False when CurrentCm is between the planes, and for a shape with no corridor (both gates at one
	// point).
	SEIKANKYUBIN_API bool CrossesGateOpening(const FShape& Shape, const FVector& PreviousCm, const FVector& CurrentCm);

	// +1 when riding from gate A to gate B, -1 the other way; the velocity decides first, then the nose.
	SEIKANKYUBIN_API int32 RideSign(const FVector& Axis, const FVector& VelocityCmS, const FVector& Nose);

	// The slide's frame across a flow: Up is world +Z with its part along FlowDir removed (world +X when FlowDir is
	// vertical), and Right = Up x FlowDir. Both are unit and perpendicular; FlowDir must be unit. The shape handles
	// use this same frame, so a change here moves both the slide and the handles.
	SEIKANKYUBIN_API void SlideFrame(const FVector& FlowDir, FVector& OutUp, FVector& OutRight);

	// The steer bias that turns the nose toward the flow: (Turn, Pitch) in [-1, 1], each an error angle divided by
	// FullErrorDeg and clamped, then scaled by the assist clamped to [0, 0.95]. The yaw error is the signed angle
	// about world +Z from the nose's horizontal part to the flow's, 0 when either is shorter than 1 mm and +180
	// for an exactly opposite flow; the pitch error is asin(FlowDir.Z) - asin(Nose.Z).
	SEIKANKYUBIN_API FVector2D AlignBias(const FVector& Nose, const FVector& FlowDir, double Assist,
		double FullErrorDeg);

	// The slide the stick asks for across the flow, m/s, world: StrafeSpeedMs * (clamp(Turn) * Right + clamp(Pitch) *
	// Up). Up is world +Z with its part along FlowDir removed (world +X when that leaves under 1 mm, a vertical
	// flow); Right is Up x FlowDir, so + Turn slides right of the flow and + Pitch slides up. A negative speed reads
	// as 0.
	SEIKANKYUBIN_API FVector StrafeTargetMs(const FVector& FlowDir, float Turn, float Pitch, double StrafeSpeedMs);

	// The lateral velocity the pull aims at, m/s; in a cap, plus a constant draw toward the corridor.
	SEIKANKYUBIN_API FVector PullTargetMs(const FProbe& Probe, const FVector& VelocityCmS,
		double CenteringTimeS, double LeadS, double MaxPullSpeedMs);

	// The curve at the depth clamped to [0, 1], with the output clamped too; an empty curve reads as the depth.
	SEIKANKYUBIN_API double PullStrength(const FRichCurve* Curve, double Depth);

	// The speed left by an ease-out from V0 to zero over DurationS: V0 * (1 - smoothstep(u)), u = clamp(ElapsedS /
	// DurationS, 0, 1). It holds at V0, halves at the midpoint and ends gently; a duration of 0 or below returns 0.
	SEIKANKYUBIN_API double EaseOutSpeed(double V0, double ElapsedS, double DurationS);

	// The exponential decay rate of a half-life in m/s^2.
	SEIKANKYUBIN_API double FadeRateMs2(double SpeedMs, double HalfLifeS);

	// True once SpeedMs is within 0.5 m/s of FloorMs: a fade has reached the floor it runs down to.
	SEIKANKYUBIN_API bool IsFaded(double SpeedMs, double FloorMs);
}
