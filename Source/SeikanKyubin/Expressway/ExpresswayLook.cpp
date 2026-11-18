#include "Expressway/ExpresswayLook.h"

namespace SKKBExpresswayLook
{
	namespace
	{
		// One fade of the tunnel's inside amount: a smoothstep from 0 at the edge to 1 a whole fade inside. A fade of
		// 0 or below is a step instead; the caller has already decided the point is inside the tunnel.
		double ExpresswayLookFade(double DistanceCm, double FadeCm)
		{
			if (!(FadeCm > 0.0))
			{
				return 1.0;
			}
			const double LookT = FMath::Clamp(DistanceCm / FadeCm, 0.0, 1.0);
			return LookT * LookT * (3.0 - 2.0 * LookT);
		}
	}

	FTransform WarpGateTransform(const SKKBExpresswayMath::FShape& Shape, int32 GateIndex)
	{
		const FVector LookLocationCm = GateIndex == 0 ? Shape.GateACm : Shape.GateBCm;

		// The shape's own axis, with the math's fallback for a shape with no drawable length: +X.
		const FVector LookSegmentCm = Shape.GateBCm - Shape.GateACm;
		const double LookLengthCm = LookSegmentCm.Size();
		const FVector LookAxis = LookLengthCm >= 1.0 ? LookSegmentCm / LookLengthCm : FVector::ForwardVector;

		// Outward is away from the tunnel: A faces from B toward A, B from A toward B. With the +X fallback axis
		// that reads A: -X, B: +X.
		const FVector LookOutward = GateIndex == 0 ? -LookAxis : LookAxis;

		// The gate's up follows the slide, so it stays level with the world and a vertical axis falls back to +X.
		FVector LookUp;
		FVector LookRight;
		SKKBExpresswayMath::SlideFrame(LookOutward, LookUp, LookRight);

		const double LookScale = Shape.GateRadiusCm > 0.0 ? Shape.GateRadiusCm / WarpGateInnerRadiusCm : 0.0;
		return FTransform(FRotationMatrix::MakeFromYZ(LookOutward, LookUp).ToQuat(), LookLocationCm,
			FVector(LookScale));
	}

	double TunnelInsideAmount(const SKKBExpresswayMath::FShape& Shape, const FVector& PointCm, double GateFadeCm,
		double WallFadeCm)
	{
		const SKKBExpresswayMath::FProbe LookProbe = SKKBExpresswayMath::Probe(Shape, PointCm);
		if (LookProbe.LengthCm < 1.0)
		{
			return 0.0;
		}
		// The two gate planes; written so a NaN reads as outside too.
		if (!(LookProbe.AlongCm >= 0.0) || LookProbe.AlongCm > LookProbe.LengthCm)
		{
			return 0.0;
		}
		const double LookProfileCm = SKKBExpresswayMath::ProfileRadiusCm(Shape, LookProbe.AlongCm);
		if (!(LookProfileCm > 0.0))
		{
			return 0.0;
		}
		const double LookOffsetCm = LookProbe.OffsetCm.Size();
		if (!(LookOffsetCm < LookProfileCm))
		{
			return 0.0;
		}

		return ExpresswayLookFade(LookProfileCm - LookOffsetCm, WallFadeCm)
			* ExpresswayLookFade(LookProbe.AlongCm, GateFadeCm)
			* ExpresswayLookFade(LookProbe.LengthCm - LookProbe.AlongCm, GateFadeCm);
	}
}
