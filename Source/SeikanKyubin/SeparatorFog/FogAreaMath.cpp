#include "SeparatorFog/FogAreaMath.h"

namespace FogAreaPrivate
{
	double BoxDistance(const FVector& Local, const FVector& Extent)
	{
		const FVector Outside = Local.GetAbs() - Extent;
		return Outside.ComponentMax(FVector::ZeroVector).Size() + FMath::Min(Outside.GetMax(), 0.0);
	}

	// Inigo Quilez's first-order estimate: exact on the axes, and close elsewhere for the fade it drives.
	double EllipsoidDistance(const FVector& Local, const FVector& Radii)
	{
		const double Scaled = (Local / Radii).Size();
		const double Gradient = (Local / (Radii * Radii)).Size();
		return Gradient > UE_DOUBLE_SMALL_NUMBER ? Scaled * (Scaled - 1.0) / Gradient : -Radii.GetMin();
	}

	double DonutDistance(const FVector& Local, const double RingRadius, const double TubeRadius)
	{
		return FVector2D(FVector2D(Local.X, Local.Y).Size() - RingRadius, Local.Z).Size() - TubeRadius;
	}
}

double FogAreaMath::SignedDistance(const FShape& Shape, const FVector& Local)
{
	switch (Shape.Kind)
	{
	case EFogAreaShape::Sphere: return FogAreaPrivate::EllipsoidDistance(Local, Shape.ExtentCm);
	case EFogAreaShape::Donut: return FogAreaPrivate::DonutDistance(Local, Shape.RingRadiusCm, Shape.TubeRadiusCm);
	default: return FogAreaPrivate::BoxDistance(Local, Shape.ExtentCm);
	}
}

double FogAreaMath::StepsAtDistance(const double NearSteps, const double FarSteps, const double OutsideCm, const double FarFromCm)
{
	if (FarFromCm <= 0.0) return NearSteps;
	const double TowardFar = FMath::Clamp(OutsideCm / FarFromCm, 0.0, 1.0);
	return FMath::Lerp(NearSteps, FMath::Min(FarSteps, NearSteps), TowardFar);
}

FVector FogAreaMath::BoundsHalfExtent(const FShape& Shape)
{
	if (Shape.Kind != EFogAreaShape::Donut) return Shape.ExtentCm;
	const double Outer = Shape.RingRadiusCm + Shape.TubeRadiusCm;
	return FVector(Outer, Outer, Shape.TubeRadiusCm);
}

double FogAreaMath::CorridorWallDistance(const FCorridor& Corridor, const FVector& PointCm)
{
	const FVector SegmentCm = Corridor.EndCm - Corridor.StartCm;
	const double LengthCm = FMath::Max(SegmentCm.Size(), 1.0);
	const FVector Axis = SegmentCm / LengthCm;
	const FVector FromStartCm = PointCm - Corridor.StartCm;
	const double AlongCm = FromStartCm | Axis;
	const double FromAxisCm = (FromStartCm - Axis * AlongCm).Size();
	// Negative past a gate.
	const double FromNearerGateCm = FMath::Min(AlongCm, LengthCm - AlongCm);
	const double TowardGate = Corridor.FunnelCm > 0.0 ? FMath::Clamp(1.0 - FromNearerGateCm / Corridor.FunnelCm, 0.0, 1.0) : 0.0;
	const double WallRadiusCm = Corridor.TubeRadiusCm + (Corridor.GateRadiusCm - Corridor.TubeRadiusCm) * FMath::Pow(TowardGate, Corridor.FlarePower);
	if (FromNearerGateCm >= 0.0) return FromAxisCm - WallRadiusCm;
	return FVector2D(FMath::Max(FromAxisCm - WallRadiusCm, 0.0), FromNearerGateCm).Size();
}

TArray<FogAreaMath::FCorridor> FogAreaMath::CorridorsThroughArea(const FShape& Shape, const FVector& OriginCm, const FQuat& Rotation,
	TArrayView<const FCorridor> Corridors, const double ReachCm)
{
	const FVector HalfExtent = BoundsHalfExtent(Shape);
	const auto ToLocal = [&](const FVector& World) { return Rotation.UnrotateVector(World - OriginCm); };
	TArray<FCorridor> Through;
	for (const FCorridor& Corridor : Corridors)
	{
		const FVector Start = ToLocal(Corridor.StartCm);
		const FVector End = ToLocal(Corridor.EndCm);
		const double WidestCm = FMath::Max(Corridor.TubeRadiusCm, Corridor.GateRadiusCm) + ReachCm;
		const FBox Reached(-HalfExtent - WidestCm, HalfExtent + WidestCm);
		if (FMath::LineBoxIntersection(Reached, Start, End, End - Start)) Through.Add(Corridor);
	}
	Through.Sort([&](const FCorridor& A, const FCorridor& B)
	{
		return FMath::PointDistToSegmentSquared(OriginCm, A.StartCm, A.EndCm) < FMath::PointDistToSegmentSquared(OriginCm, B.StartCm, B.EndCm);
	});
	return Through;
}

bool FogAreaMath::BoundsOverlap(const FShape& ShapeA, const FVector& OriginA, const FQuat& RotationA,
	const FShape& ShapeB, const FVector& OriginB, const FQuat& RotationB)
{
	// Separating axis test for two boxes: the 3 + 3 face axes and the 9 cross products of their edges.
	const FVector HalfA = BoundsHalfExtent(ShapeA);
	const FVector HalfB = BoundsHalfExtent(ShapeB);
	const FVector AxesA[3] = { RotationA.GetAxisX(), RotationA.GetAxisY(), RotationA.GetAxisZ() };
	const FVector AxesB[3] = { RotationB.GetAxisX(), RotationB.GetAxisY(), RotationB.GetAxisZ() };
	const FVector Between = OriginB - OriginA;
	const auto Reach = [](const FVector (&Axes)[3], const FVector& Half, const FVector& Axis)
	{
		return Half.X * FMath::Abs(Axes[0] | Axis) + Half.Y * FMath::Abs(Axes[1] | Axis) + Half.Z * FMath::Abs(Axes[2] | Axis);
	};
	const auto Separates = [&](const FVector& Axis)
	{
		// Parallel edges give no axis; the face axes already decide that case.
		if (Axis.SizeSquared() < UE_DOUBLE_KINDA_SMALL_NUMBER) return false;
		return FMath::Abs(Between | Axis) > Reach(AxesA, HalfA, Axis) + Reach(AxesB, HalfB, Axis);
	};
	for (const FVector& Axis : AxesA) if (Separates(Axis)) return false;
	for (const FVector& Axis : AxesB) if (Separates(Axis)) return false;
	for (const FVector& EdgeA : AxesA) for (const FVector& EdgeB : AxesB) if (Separates(EdgeA ^ EdgeB)) return false;
	return true;
}
