#include "Expressway/ExpresswayMath.h"

namespace SKKBExpresswayMath
{
	namespace
	{
		constexpr double ExpresswayMathLn2 = 0.69314718055994530941723212145818;

		double ExpresswayMathNonNegative(double Value)
		{
			return Value > 0.0 ? Value : 0.0;
		}

		// Each gate sphere and the tube capsule read a distance as a depth: 1 at the radius, 0 at the field's edge.
		double ExpresswayMathFieldDepth(double FieldRadiusCm, double RadiusCm, double DistanceCm)
		{
			if (FieldRadiusCm <= RadiusCm)
			{
				return DistanceCm <= RadiusCm ? 1.0 : 0.0;
			}
			return FMath::Clamp((FieldRadiusCm - DistanceCm) / (FieldRadiusCm - RadiusCm), 0.0, 1.0);
		}

		double ExpresswayMathPerpendicularCm(const FVector& VectorCm, const FVector& Axis)
		{
			return (VectorCm - Axis * FVector::DotProduct(VectorCm, Axis)).Size();
		}
	}

	double FunnelCm(const FShape& Shape)
	{
		const double HalfLengthCm = FVector::Dist(Shape.GateACm, Shape.GateBCm) * 0.5;
		return FMath::Min(ExpresswayMathNonNegative(Shape.FunnelLengthCm), HalfLengthCm);
	}

	double ProfileRadiusCm(const FShape& Shape, double AlongCm)
	{
		const double LengthCm = FVector::Dist(Shape.GateACm, Shape.GateBCm);
		if (!(AlongCm >= 0.0) || AlongCm > LengthCm)
		{
			return 0.0;
		}

		const double TubeRadiusCm = ExpresswayMathNonNegative(Shape.TubeRadiusCm);
		const double Funnel = FunnelCm(Shape);
		if (Funnel <= 0.0)
		{
			return TubeRadiusCm;
		}

		const double GateRadiusCm = ExpresswayMathNonNegative(Shape.GateRadiusCm);
		if (AlongCm < Funnel)
		{
			return FMath::Lerp(GateRadiusCm, TubeRadiusCm, AlongCm / Funnel);
		}
		const double FunnelStartCm = LengthCm - Funnel;
		if (AlongCm > FunnelStartCm)
		{
			return FMath::Lerp(TubeRadiusCm, GateRadiusCm, (AlongCm - FunnelStartCm) / Funnel);
		}
		return TubeRadiusCm;
	}

	FProbe Probe(const FShape& Shape, const FVector& PointCm)
	{
		FProbe Result;
		const FVector FromACm = PointCm - Shape.GateACm;
		const FVector SegmentCm = Shape.GateBCm - Shape.GateACm;
		Result.LengthCm = SegmentCm.Size();
		Result.Axis = Result.LengthCm >= 1.0 ? SegmentCm / Result.LengthCm : FVector::ForwardVector;
		Result.AlongCm = FVector::DotProduct(FromACm, Result.Axis);

		FVector ClosestCm = Shape.GateACm;
		if (Result.LengthCm > UE_DOUBLE_SMALL_NUMBER)
		{
			const double Fraction = FMath::Clamp(
				FVector::DotProduct(FromACm, SegmentCm) / (Result.LengthCm * Result.LengthCm), 0.0, 1.0);
			ClosestCm = Shape.GateACm + SegmentCm * Fraction;
		}
		Result.ClosestCm = ClosestCm;
		Result.OffsetCm = PointCm - ClosestCm;

		const double ToAxisCm = ExpresswayMathPerpendicularCm(FromACm, Result.Axis);
		Result.bInCorridor = Result.LengthCm >= 1.0
			&& Result.AlongCm >= 0.0 && Result.AlongCm <= Result.LengthCm
			&& ToAxisCm <= ProfileRadiusCm(Shape, Result.AlongCm);

		const double GateRadiusCm = ExpresswayMathNonNegative(Shape.GateRadiusCm);
		const double GateFieldRadiusCm = ExpresswayMathNonNegative(Shape.GateFieldRadiusCm);
		const double GateADepth = ExpresswayMathFieldDepth(
			GateFieldRadiusCm, GateRadiusCm, FVector::Dist(PointCm, Shape.GateACm));
		const double GateBDepth = ExpresswayMathFieldDepth(
			GateFieldRadiusCm, GateRadiusCm, FVector::Dist(PointCm, Shape.GateBCm));

		const double Funnel = FunnelCm(Shape);
		const double CapsuleStartCm = Funnel;
		const double CapsuleEndCm = Result.LengthCm - Funnel;
		const double CapsuleAlongCm = FMath::Clamp(Result.AlongCm, CapsuleStartCm, CapsuleEndCm);
		const double CapsuleRadiusCm = ProfileRadiusCm(Shape, CapsuleAlongCm);
		double AxialExcessCm = 0.0;
		if (Result.AlongCm < CapsuleStartCm)
		{
			AxialExcessCm = CapsuleStartCm - Result.AlongCm;
		}
		else if (Result.AlongCm > CapsuleEndCm)
		{
			AxialExcessCm = Result.AlongCm - CapsuleEndCm;
		}
		const double CapsuleDistanceCm = FMath::Sqrt(AxialExcessCm * AxialExcessCm + ToAxisCm * ToAxisCm);
		const double TubeDepth = ExpresswayMathFieldDepth(
			ExpresswayMathNonNegative(Shape.TubeFieldRadiusCm), CapsuleRadiusCm, CapsuleDistanceCm);

		Result.Depth = FMath::Max3(GateADepth, GateBDepth, TubeDepth);
		Result.bInField = Result.Depth > 0.0;
		Result.bInRegion = Result.bInField || Result.bInCorridor;
		if (Result.bInCorridor)
		{
			Result.Depth = 1.0;
		}
		return Result;
	}

	bool IsApproaching(const FProbe& Probe, const FVector& VelocityCmS)
	{
		if (Probe.AlongCm >= 0.0 && Probe.AlongCm <= Probe.LengthCm)
		{
			return true;
		}

		const double AxialCmS = FVector::DotProduct(VelocityCmS, Probe.Axis);
		if (Probe.AlongCm < 0.0)
		{
			return AxialCmS >= -100.0;
		}
		return AxialCmS <= 100.0;
	}

	bool CrossesGateOpening(const FShape& Shape, const FVector& PreviousCm, const FVector& CurrentCm)
	{
		const FVector SegmentCm = Shape.GateBCm - Shape.GateACm;
		const double LengthCm = SegmentCm.Size();
		if (LengthCm < 1.0)
		{
			return false;
		}
		const FVector Axis = SegmentCm / LengthCm;
		const double CurrentAlongCm = FVector::DotProduct(CurrentCm - Shape.GateACm, Axis);
		double PlaneCm = 0.0;
		if (CurrentAlongCm < 0.0)
		{
			PlaneCm = 0.0;
		}
		else if (CurrentAlongCm > LengthCm)
		{
			PlaneCm = LengthCm;
		}
		else
		{
			return false;
		}

		// Where the straight path met that plane. A path with no axial span (or none usable) has no direction: the
		// current point stands in for the crossing.
		const double PreviousAlongCm = FVector::DotProduct(PreviousCm - Shape.GateACm, Axis);
		const double SpanCm = CurrentAlongCm - PreviousAlongCm;
		double Fraction = 1.0;
		if (FMath::Abs(SpanCm) > UE_DOUBLE_SMALL_NUMBER)
		{
			Fraction = FMath::Clamp((PlaneCm - PreviousAlongCm) / SpanCm, 0.0, 1.0);
		}
		const FVector CrossingCm = FMath::Lerp(PreviousCm, CurrentCm, Fraction);
		return ExpresswayMathPerpendicularCm(CrossingCm - Shape.GateACm, Axis) <= ProfileRadiusCm(Shape, PlaneCm);
	}

	int32 RideSign(const FVector& Axis, const FVector& VelocityCmS, const FVector& Nose)
	{
		const double AxialCmS = FVector::DotProduct(VelocityCmS, Axis);
		if (FMath::Abs(AxialCmS) >= 100.0)
		{
			return AxialCmS < 0.0 ? -1 : 1;
		}
		return FVector::DotProduct(Nose, Axis) < 0.0 ? -1 : 1;
	}

	FVector2D AlignBias(const FVector& Nose, const FVector& FlowDir, double Assist, double FullErrorDeg)
	{
		const double AssistClamped = FMath::Clamp(Assist, 0.0, 0.95);
		const double FullErrorClampedDeg = FMath::Max(FullErrorDeg, 0.1);

		// The yaw error: the signed angle about world +Z from the nose's horizontal part to the flow's. A part
		// shorter than one millimetre leaves the error at zero (a nose straight up has no heading to correct).
		const double NoseHorizontal = FVector2D(Nose.X, Nose.Y).Size();
		const double FlowHorizontal = FVector2D(FlowDir.X, FlowDir.Y).Size();
		double YawErrorDeg = 0.0;
		if (NoseHorizontal >= 1.0e-3 && FlowHorizontal >= 1.0e-3)
		{
			const double CrossZ = Nose.X * FlowDir.Y - Nose.Y * FlowDir.X;
			const double Dot = Nose.X * FlowDir.X + Nose.Y * FlowDir.Y;
			YawErrorDeg = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));
			// An exactly opposite flow has an undetermined side; atan2 may read it as -180. It counts as +180.
			if (YawErrorDeg <= -180.0)
			{
				YawErrorDeg = 180.0;
			}
		}

		// The pitch error: positive when the flow points above the nose. The clamp keeps an unnormalised vector
		// from reading asin outside its domain.
		const double PitchErrorDeg = FMath::RadiansToDegrees(
			FMath::Asin(FMath::Clamp(FlowDir.Z, -1.0, 1.0)) - FMath::Asin(FMath::Clamp(Nose.Z, -1.0, 1.0)));

		const double Turn = FMath::Clamp(YawErrorDeg / FullErrorClampedDeg, -1.0, 1.0) * AssistClamped;
		const double Pitch = FMath::Clamp(PitchErrorDeg / FullErrorClampedDeg, -1.0, 1.0) * AssistClamped;
		return FVector2D(Turn, Pitch);
	}

	void SlideFrame(const FVector& FlowDir, FVector& OutUp, FVector& OutRight)
	{
		// The flow has no up of its own: take world +Z and remove the part along the flow. A vertical flow leaves
		// nothing, so +X stands in and the slide stays finite.
		OutUp = FVector::UpVector - FlowDir * FVector::DotProduct(FlowDir, FVector::UpVector);
		if (OutUp.Size() < 1.0e-3)
		{
			OutUp = FVector::ForwardVector;
		}
		else
		{
			OutUp.Normalize();
		}
		OutRight = FVector::CrossProduct(OutUp, FlowDir);
	}

	FVector StrafeTargetMs(const FVector& FlowDir, float Turn, float Pitch, double StrafeSpeedMs)
	{
		FVector Up;
		FVector Right;
		SlideFrame(FlowDir, Up, Right);
		const double ClampedTurn = FMath::Clamp(static_cast<double>(Turn), -1.0, 1.0);
		const double ClampedPitch = FMath::Clamp(static_cast<double>(Pitch), -1.0, 1.0);
		return (Right * ClampedTurn + Up * ClampedPitch) * ExpresswayMathNonNegative(StrafeSpeedMs);
	}

	FVector PullTargetMs(const FProbe& InProbe, const FVector& VelocityCmS,
		double CenteringTimeS, double LeadS, double MaxPullSpeedMs)
	{
		const double CapMs = ExpresswayMathNonNegative(MaxPullSpeedMs);
		const double CenteringS = FMath::Max(CenteringTimeS, 0.01);
		const double LeadClampedS = ExpresswayMathNonNegative(LeadS);

		const FVector OffsetM = InProbe.OffsetCm * 0.01;
		const FVector LateralOffsetM = OffsetM - InProbe.Axis * FVector::DotProduct(OffsetM, InProbe.Axis);
		const FVector VelocityMs = VelocityCmS * 0.01;
		const FVector LateralVelocityMs = VelocityMs - InProbe.Axis * FVector::DotProduct(VelocityMs, InProbe.Axis);

		FVector TargetMs = -(LateralOffsetM + LateralVelocityMs * LeadClampedS) / CenteringS;
		const double TargetSpeedMs = TargetMs.Size();
		if (TargetSpeedMs > CapMs && TargetSpeedMs > 0.0)
		{
			TargetMs *= CapMs / TargetSpeedMs;
		}

		if (InProbe.AlongCm >= 0.0 && InProbe.AlongCm <= InProbe.LengthCm)
		{
			return TargetMs;
		}
		return TargetMs + InProbe.Axis * (InProbe.AlongCm < 0.0 ? CapMs : -CapMs);
	}

	double PullStrength(const FRichCurve* Curve, double Depth)
	{
		const double ClampedDepth = FMath::Clamp(Depth, 0.0, 1.0);
		if (Curve == nullptr || Curve->GetNumKeys() == 0)
		{
			return ClampedDepth;
		}
		return FMath::Clamp(static_cast<double>(Curve->Eval(static_cast<float>(ClampedDepth))), 0.0, 1.0);
	}

	double EaseOutSpeed(double V0, double ElapsedS, double DurationS)
	{
		if (!(DurationS > 0.0))
		{
			return 0.0;
		}
		const double U = FMath::Clamp(ElapsedS / DurationS, 0.0, 1.0);
		return V0 * (1.0 - (3.0 * U * U - 2.0 * U * U * U));
	}

	double FadeRateMs2(double SpeedMs, double HalfLifeS)
	{
		const double HalfLifeClampedS = FMath::Max(HalfLifeS, 0.01);
		return ExpresswayMathLn2 / HalfLifeClampedS * ExpresswayMathNonNegative(SpeedMs);
	}

	bool IsFaded(double SpeedMs, double FloorMs)
	{
		return SpeedMs <= FloorMs + 0.5;
	}
}
