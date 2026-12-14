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

	double LookFlarePower(double FlarePower)
	{
		return FlarePower > 1.0 ? FlarePower : 1.0;
	}

	FTransform WarpGateTransform(const SKKBExpresswayMath::FShape& Shape, int32 GateIndex, double OpeningRadiusCm,
		const FVector& SizeScale)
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

		const double LookOpeningCm = OpeningRadiusCm > 0.0 ? OpeningRadiusCm : WarpGateInnerRadiusCm;
		const double LookScale = Shape.GateRadiusCm > 0.0 ? Shape.GateRadiusCm / LookOpeningCm : 0.0;
		// NaN fails the comparison, so it reads as 1 like 0 and below.
		const auto LookAxisScale = [](const double AxisScale) { return AxisScale > 0.0 ? AxisScale : 1.0; };
		return FTransform(FRotationMatrix::MakeFromYZ(LookOutward, LookUp).ToQuat(), LookLocationCm,
			FVector(LookAxisScale(SizeScale.X), LookAxisScale(SizeScale.Y), LookAxisScale(SizeScale.Z)) * LookScale);
	}

	double WarpGateStarOutlineRadiusCm(const double NotchRadiusCm, const double MeshAngleRad)
	{
		if (!(NotchRadiusCm > 0.0))
		{
			return 0.0;
		}
		// The angle to the nearest tip: tips repeat every 72 degrees from 90, so the offset folds into +-36 degrees.
		const double LookPeriodRad = UE_DOUBLE_TWO_PI / 5.0;
		double LookOffsetRad = FMath::Fmod(MeshAngleRad - UE_DOUBLE_HALF_PI, LookPeriodRad);
		if (LookOffsetRad > LookPeriodRad * 0.5)
		{
			LookOffsetRad -= LookPeriodRad;
		}
		else if (LookOffsetRad < -LookPeriodRad * 0.5)
		{
			LookOffsetRad += LookPeriodRad;
		}
		const double LookT = FMath::Abs(LookOffsetRad);
		const double LookSin36 = FMath::Sin(UE_DOUBLE_PI / 5.0);
		const double LookCos36 = FMath::Cos(UE_DOUBLE_PI / 5.0);
		const double LookTipRadiusCm = WarpGateStarTipRatio * NotchRadiusCm;
		return LookTipRadiusCm * NotchRadiusCm * LookSin36
			/ (NotchRadiusCm * LookSin36 * FMath::Cos(LookT) + (LookTipRadiusCm - NotchRadiusCm * LookCos36) * FMath::Sin(LookT));
	}

	FVector FunnelLocalPointCm(const SKKBExpresswayMath::FShape& Shape, const double OpeningRadiusCm,
		const FVector& SizeScale, const double FlarePower, const double AlongFromGateCm, const double MeshAngleRad)
	{
		const FVector LookScale = WarpGateTransform(Shape, 0, OpeningRadiusCm, SizeScale).GetScale3D();
		const double LookNotchCm = OpeningRadiusCm > 0.0 ? OpeningRadiusCm : WarpGateInnerRadiusCm;
		const double LookCos = FMath::Cos(MeshAngleRad);
		const double LookSin = FMath::Sin(MeshAngleRad);

		const double LookStarRadiusCm = WarpGateStarOutlineRadiusCm(LookNotchCm, MeshAngleRad);
		const FVector LookStar(LookScale.X * LookStarRadiusCm * LookCos, 0.0, LookScale.Z * LookStarRadiusCm * LookSin);
		const double LookTubeRadiusCm = FMath::Max(Shape.TubeRadiusCm, 0.0);
		const FVector LookCircle(LookTubeRadiusCm * LookCos, 0.0, LookTubeRadiusCm * LookSin);

		const double LookFunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
		const double LookU = LookFunnelCm > 0.0 ? FMath::Clamp(1.0 - AlongFromGateCm / LookFunnelCm, 0.0, 1.0) : 0.0;
		const double LookWeight = FMath::Pow(LookU, LookFlarePower(FlarePower));

		FVector LookPoint = LookCircle + (LookStar - LookCircle) * LookWeight;
		LookPoint.Y = -AlongFromGateCm;
		return LookPoint;
	}

	double LookProfileRadiusCm(const SKKBExpresswayMath::FShape& Shape, const double AlongCm,
		const double FlarePower)
	{
		const double LookLengthCm = FVector::Dist(Shape.GateACm, Shape.GateBCm);
		if (!(AlongCm >= 0.0) || AlongCm > LookLengthCm)
		{
			return 0.0;
		}

		const double LookTubeRadiusCm = FMath::Max(Shape.TubeRadiusCm, 0.0);
		const double LookFunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
		if (LookFunnelCm <= 0.0)
		{
			return LookTubeRadiusCm;
		}

		// The radius leaves the tube as u^n, with u = 1 at a gate and 0 at that funnel's mouth: 1 is the straight
		// taper, higher exponents flare harder toward the gate and meet the tube flat. Gate B mirrors gate A's funnel.
		const double LookFlare = LookFlarePower(FlarePower);
		const double LookGateRadiusCm = FMath::Max(Shape.GateRadiusCm, 0.0);
		const double LookRadiusGainCm = LookGateRadiusCm - LookTubeRadiusCm;
		if (AlongCm < LookFunnelCm)
		{
			const double LookU = FMath::Clamp(1.0 - AlongCm / LookFunnelCm, 0.0, 1.0);
			return LookTubeRadiusCm + LookRadiusGainCm * FMath::Pow(LookU, LookFlare);
		}
		const double LookFunnelStartCm = LookLengthCm - LookFunnelCm;
		if (AlongCm > LookFunnelStartCm)
		{
			const double LookU = FMath::Clamp(1.0 - (LookLengthCm - AlongCm) / LookFunnelCm, 0.0, 1.0);
			return LookTubeRadiusCm + LookRadiusGainCm * FMath::Pow(LookU, LookFlare);
		}
		return LookTubeRadiusCm;
	}

	double TunnelInsideAmount(const SKKBExpresswayMath::FShape& Shape, const FVector& PointCm, double GateFadeCm,
		double WallFadeCm, double FlarePower)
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
		// The camera layer follows the drawn tunnel, so its wall fade reads the flare's radius, not the ride's taper.
		const double LookProfileCm = LookProfileRadiusCm(Shape, LookProbe.AlongCm, FlarePower);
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
