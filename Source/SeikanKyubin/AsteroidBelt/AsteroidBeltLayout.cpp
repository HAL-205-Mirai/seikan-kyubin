#include "AsteroidBelt/AsteroidBeltLayout.h"

#include "Math/RandomStream.h"

namespace AsteroidBeltLayoutPrivate
{
	/** Keeps the look stream (mesh, rotation, spin) off the position stream, so a look never moves a rock. */
	constexpr int32 LookSeedSalt = 0x5bd1;

	/** The ring's density: a floor plus lobes that peak at the dense arcs' phase; `DensityLobeCount` lobes around. */
	constexpr double DensityFloor = 0.15;
	constexpr double DensityLobeHeight = 0.55;
	constexpr double DensityLobeCount = 3.0;

	/** The size used when no size of the belt can be picked. */
	constexpr float FallbackRadiusCm = 100.f;

	/** The arcs need a middle radius to measure their spacing in angle against. */
	constexpr double MinArcMiddleCm = UE_KINDA_SMALL_NUMBER;
	// Bounds phase probes and placement attempts even for direct callers bypassing editor clamps.
	constexpr int32 MaxLayoutWork = 100000;

	/** Uniform in the shell's volume, not its radius: the same rule as the cargo field's shell. */
	double GetBeltShellRadius(FRandomStream& Stream, const double InnerCm, const double OuterCm)
	{
		const double InnerCubed = InnerCm * InnerCm * InnerCm;
		const double OuterCubed = OuterCm * OuterCm * OuterCm;
		return FMath::Pow(FMath::Lerp(InnerCubed, OuterCubed, double(Stream.FRand())), 1.0 / 3.0);
	}

	/**
	 * Repairs every impossible value of P and returns the result; each repair adds one note to Notes. The returned sizes
	 * are only those that can be picked (a radius and a weight above 0), never empty.
	 */
	FSKKBBeltLayoutParams NormalizeParams(const FSKKBBeltLayoutParams& P, TArray<FString>& Notes)
	{
		FSKKBBeltLayoutParams Fixed = P;
		bool bNonFinite = false;
		const auto RepairNonFinite = [&bNonFinite](auto& Value)
		{
			if (!FMath::IsFinite(Value)) { Value = 0; bNonFinite = true; }
		};
		RepairNonFinite(Fixed.InnerRadiusCm);
		RepairNonFinite(Fixed.OuterRadiusCm);
		RepairNonFinite(Fixed.HalfHeightCm);
		RepairNonFinite(Fixed.BoxExtentCm.X);
		RepairNonFinite(Fixed.BoxExtentCm.Y);
		RepairNonFinite(Fixed.BoxExtentCm.Z);
		RepairNonFinite(Fixed.SphereInnerRadiusCm);
		RepairNonFinite(Fixed.SphereOuterRadiusCm);
		RepairNonFinite(Fixed.DenseArcSpacingCm);
		RepairNonFinite(Fixed.ClearanceCm);
		if (bNonFinite) Notes.Add(TEXT("Non-finite geometry was made 0."));

		const auto MakePositive = [](auto& Value, bool& bChanged)
		{
			if (Value < 0)
			{
				Value = -Value;
				bChanged = true;
			}
		};
		bool bNegative = false;
		MakePositive(Fixed.InnerRadiusCm, bNegative);
		MakePositive(Fixed.OuterRadiusCm, bNegative);
		MakePositive(Fixed.HalfHeightCm, bNegative);
		MakePositive(Fixed.BoxExtentCm.X, bNegative);
		MakePositive(Fixed.BoxExtentCm.Y, bNegative);
		MakePositive(Fixed.BoxExtentCm.Z, bNegative);
		MakePositive(Fixed.SphereInnerRadiusCm, bNegative);
		MakePositive(Fixed.SphereOuterRadiusCm, bNegative);
		MakePositive(Fixed.DenseArcSpacingCm, bNegative);
		if (bNegative)
		{
			Notes.Add(TEXT("A negative radius, extent, half height or arc spacing was made positive."));
		}

		bool bSwapped = false;
		if (Fixed.InnerRadiusCm > Fixed.OuterRadiusCm)
		{
			Swap(Fixed.InnerRadiusCm, Fixed.OuterRadiusCm);
			bSwapped = true;
		}
		if (Fixed.SphereInnerRadiusCm > Fixed.SphereOuterRadiusCm)
		{
			Swap(Fixed.SphereInnerRadiusCm, Fixed.SphereOuterRadiusCm);
			bSwapped = true;
		}
		if (bSwapped)
		{
			Notes.Add(TEXT("An inner radius above its outer radius was swapped with it."));
		}

		if (Fixed.Count < 0)
		{
			Fixed.Count = 0;
			Notes.Add(TEXT("A negative Count was made 0."));
		}
		if (Fixed.MaxPlacementTries < 1)
		{
			Fixed.MaxPlacementTries = 1;
			Notes.Add(TEXT("MaxPlacementTries below 1 was made 1."));
		}
		if (Fixed.DenseArcCount < 0 || Fixed.DenseArcRocks < 0 || Fixed.ClearanceCm < 0.f)
		{
			Fixed.DenseArcCount = FMath::Max(Fixed.DenseArcCount, 0);
			Fixed.DenseArcRocks = FMath::Max(Fixed.DenseArcRocks, 0);
			Fixed.ClearanceCm = FMath::Max(Fixed.ClearanceCm, 0.f);
			Notes.Add(TEXT("A negative arc count, arc rock count or clearance was made 0."));
		}

		// !(x > 0) also catches NaN.
		const int32 SizeCount = Fixed.Sizes.Num();
		Fixed.Sizes.RemoveAll([](const FSKKBRockSize& Size) { return !FMath::IsFinite(Size.RadiusCm) || !(Size.RadiusCm > 0.f); });
		if (Fixed.Sizes.Num() != SizeCount)
		{
			Notes.Add(TEXT("A size without a radius was dropped."));
		}
		// A weight of 0 is how a designer switches a size off, so it is not a repair.
		Fixed.Sizes.RemoveAll([](const FSKKBRockSize& Size) { return !FMath::IsFinite(Size.Weight) || !(Size.Weight > 0.f); });
		if (Fixed.Sizes.IsEmpty())
		{
			FSKKBRockSize Fallback;
			Fallback.RadiusCm = FallbackRadiusCm;
			Fallback.Weight = 1.f;
			Fixed.Sizes.Add(Fallback);
			Notes.Add(TEXT("No size could be picked, so every rock is 100 cm."));
		}

		Fixed.MeshCount = FMath::Max(Fixed.MeshCount, 1);
		return Fixed;
	}

	/** What a candidate rock must keep clear of: bodies, swept distances, and the rocks already placed. */
	struct FBeltClearance
	{
		const TArray<FSphere>& Obstacles;
		const TArray<TInterval<double>>& SweptRadii;
		double ClearanceCm;

		/** Bodies and swept distances; the dense arcs' phase search needs only these. */
		bool IsClearOfBodies(const FVector& Point, const double RadiusCm) const
		{
			if (Point.ContainsNaN() || !FMath::IsFinite(RadiusCm)) return false;
			for (const FSphere& Obstacle : Obstacles)
			{
				if (Obstacle.Center.ContainsNaN() || !FMath::IsFinite(Obstacle.W)) return false;
				if (FVector::Dist(Point, Obstacle.Center) < RadiusCm + Obstacle.W + ClearanceCm)
				{
					return false;
				}
			}
			// A swept distance already holds its body's clearance, so only the rock's radius grows it.
			const double Distance = Point.Size();
			for (const TInterval<double>& Swept : SweptRadii)
			{
				if (!FMath::IsFinite(Swept.Min) || !FMath::IsFinite(Swept.Max)) return false;
				if (Distance >= Swept.Min - RadiusCm && Distance <= Swept.Max + RadiusCm)
				{
					return false;
				}
			}
			return true;
		}

		bool IsClearOfRocks(const TArray<FSKKBBeltRock>& Placed, const FVector& Point, const double RadiusCm) const
		{
			for (const FSKKBBeltRock& Other : Placed)
			{
				if (FVector::Dist(Point, Other.LocalCm) < RadiusCm + double(Other.RadiusCm) + ClearanceCm)
				{
					return false;
				}
			}
			return true;
		}
	};

	/** Rock `Index` of the dense arcs: arc by arc, each arc a row centred on its own angle. */
	FVector GetDensePoint(const FSKKBBeltLayoutParams& Belt, const double MiddleCm, const double Phase, const int32 Index)
	{
		const int32 Arc = Index / Belt.DenseArcRocks;
		const int32 Slot = Index % Belt.DenseArcRocks;
		const double Angle = Phase + Arc * UE_TWO_PI / Belt.DenseArcCount
			+ (Slot - 0.5 * (Belt.DenseArcRocks - 1)) * Belt.DenseArcSpacingCm / MiddleCm;
		return FVector(MiddleCm * FMath::Cos(Angle), MiddleCm * FMath::Sin(Angle), 0.0);
	}

	/** A size by weight; the weights are all above 0. */
	float PickRockRadius(FRandomStream& Stream, const TArray<FSKKBRockSize>& Sizes, const double TotalWeight)
	{
		double Remaining = double(Stream.FRand()) * TotalWeight;
		for (const FSKKBRockSize& Size : Sizes)
		{
			Remaining -= Size.Weight;
			if (Remaining < 0.0)
			{
				return Size.RadiusCm;
			}
		}
		return Sizes.Last().RadiusCm;
	}

	/** One candidate point of the shape; false when the ring's density turns the angle down (the draws still count). */
	bool DrawBeltPoint(FRandomStream& Stream, const FSKKBBeltLayoutParams& Belt, const double Phase, FVector& OutPoint)
	{
		switch (Belt.Shape)
		{
		case ESKKBBeltShape::Box:
		{
			const double X = (2.0 * Stream.FRand() - 1.0) * Belt.BoxExtentCm.X;
			const double Y = (2.0 * Stream.FRand() - 1.0) * Belt.BoxExtentCm.Y;
			const double Z = (2.0 * Stream.FRand() - 1.0) * Belt.BoxExtentCm.Z;
			OutPoint = FVector(X, Y, Z);
			return true;
		}
		case ESKKBBeltShape::Sphere:
		{
			const double RadiusCm = GetBeltShellRadius(Stream, Belt.SphereInnerRadiusCm, Belt.SphereOuterRadiusCm);
			OutPoint = Stream.VRand() * RadiusCm;
			return true;
		}
		case ESKKBBeltShape::Ring:
		default:
		{
			// The draws run in this order: angle, keep, radius, height. A turned-down angle stops before the last two.
			const double Angle = double(Stream.FRand()) * UE_TWO_PI;
			const double Keep = DensityFloor
				+ DensityLobeHeight * (0.5 + 0.5 * FMath::Cos(DensityLobeCount * (Angle - Phase)));
			if (double(Stream.FRand()) > Keep)
			{
				return false;
			}
			const double InnerSquared = FMath::Square(double(Belt.InnerRadiusCm));
			const double OuterSquared = FMath::Square(double(Belt.OuterRadiusCm));
			const double RadiusCm = FMath::Sqrt(InnerSquared + double(Stream.FRand()) * (OuterSquared - InnerSquared));
			const double Z = (2.0 * Stream.FRand() - 1.0) * Belt.HalfHeightCm;
			OutPoint = FVector(RadiusCm * FMath::Cos(Angle), RadiusCm * FMath::Sin(Angle), Z);
			return true;
		}
		}
	}
}

FSKKBBeltLayoutParams MakeDefaultBeltParams()
{
	FSKKBBeltLayoutParams Start;
	Start.Shape = ESKKBBeltShape::Ring;
	Start.InnerRadiusCm = 15700.f;
	Start.OuterRadiusCm = 17100.f;
	Start.HalfHeightCm = 1500.f;
	Start.BoxExtentCm = FVector(10000.0, 10000.0, 1500.0);
	Start.SphereInnerRadiusCm = 0.f;
	Start.SphereOuterRadiusCm = 5000.f;
	Start.Count = 180;
	Start.Seed = 12345;
	for (const float RadiusCm : { 50.f, 150.f, 250.f })
	{
		FSKKBRockSize Size;
		Size.RadiusCm = RadiusCm;
		Size.Weight = 1.f;
		Start.Sizes.Add(Size);
	}
	Start.DenseArcCount = 3;
	Start.DenseArcRocks = 7;
	Start.DenseArcSpacingCm = 520.f;
	Start.ClearanceCm = 0.f;
	Start.MaxPlacementTries = 600;
	Start.MeshCount = 1;
	return Start;
}

TArray<FSKKBBeltRock> GenerateBeltLayout(const FSKKBBeltLayoutParams& P, const TArray<FSphere>& ObstaclesLocal,
	const TArray<TInterval<double>>& SweptRadii, const FFloatInterval SpinRadSRange, int32* OutSkipped,
	FString* OutWarning)
{
	using namespace AsteroidBeltLayoutPrivate;

	TArray<FString> Notes;
	const FSKKBBeltLayoutParams Belt = NormalizeParams(P, Notes);
	int32 WorkLeft = MaxLayoutWork;

	// The position stream draws only where a rock goes; the look stream draws each index's mesh, rotation and spin,
	// whether or not the index finds a place, so a skipped rock does not shift the looks of the rocks after it.
	FRandomStream PositionStream(Belt.Seed);
	FRandomStream LookStream(Belt.Seed ^ LookSeedSalt);
	const FBeltClearance Clearance{ ObstaclesLocal, SweptRadii, double(Belt.ClearanceCm) };

	double TotalWeight = 0.0;
	double LargestRadiusCm = 0.0;
	for (const FSKKBRockSize& Size : Belt.Sizes)
	{
		TotalWeight += Size.Weight;
		LargestRadiusCm = FMath::Max(LargestRadiusCm, double(Size.RadiusCm));
	}

	const int64 DenseWanted = Belt.Shape == ESKKBBeltShape::Ring
		? int64(Belt.DenseArcCount) * int64(Belt.DenseArcRocks) : 0;
	const int32 Dense = int32(FMath::Min<int64>(Belt.Count, DenseWanted));
	const double MiddleCm = 0.5 * (double(Belt.InnerRadiusCm) + double(Belt.OuterRadiusCm));

	// The arcs' phase: the first of up to MaxPlacementTries draws where every arc rock is clear of every body.
	// It is also the phase of the ring's density lobes; without a clear phase the lobes sit at 0.
	double Phase = 0.0;
	bool bArcsClear = false;
	if (Dense > 0 && MiddleCm > MinArcMiddleCm)
	{
		for (int32 Attempt = 0; Attempt < Belt.MaxPlacementTries && !bArcsClear && WorkLeft > 0; ++Attempt)
		{
			const double Candidate = double(PositionStream.FRand()) * UE_TWO_PI;
			bArcsClear = true;
			for (int32 Index = 0; bArcsClear && Index < Dense; ++Index)
			{
				if (WorkLeft-- <= 0) { WorkLeft = 0; bArcsClear = false; break; }
				bArcsClear = Clearance.IsClearOfBodies(GetDensePoint(Belt, MiddleCm, Candidate, Index), LargestRadiusCm);
			}
			if (bArcsClear)
			{
				Phase = Candidate;
			}
		}
	}

	const auto RollLook = [&](FSKKBBeltRock& Rock)
	{
		const double MeshRoll = LookStream.FRand();
		Rock.MeshIndex = FMath::Min(int32(MeshRoll * Belt.MeshCount), Belt.MeshCount - 1);
		const FVector RotationAxis = LookStream.VRand();
		const double RotationAngle = double(LookStream.FRand()) * UE_TWO_PI;
		Rock.Rotation = FQuat(RotationAxis, RotationAngle);
		Rock.SpinAxis = LookStream.VRand();
		const float SpinMin = FMath::IsFinite(SpinRadSRange.Min) ? SpinRadSRange.Min : 0.f;
		const float SpinMax = FMath::IsFinite(SpinRadSRange.Max) ? SpinRadSRange.Max : 0.f;
		Rock.SpinRadS = FMath::Lerp(SpinMin, SpinMax, LookStream.FRand());
	};

	TArray<FSKKBBeltRock> Rocks;
	int32 Skipped = 0;

	// Dense rocks first, arc by arc. A rock that crowds an earlier one (a tight spacing) is left out on its own.
	for (int32 Index = 0; Index < Dense; ++Index)
	{
		if (WorkLeft <= 0) break;
		--WorkLeft;
		FSKKBBeltRock Rock;
		RollLook(Rock);
		Rock.RadiusCm = float(LargestRadiusCm);
		Rock.bDense = true;
		if (bArcsClear)
		{
			Rock.LocalCm = GetDensePoint(Belt, MiddleCm, Phase, Index);
			if (Clearance.IsClearOfRocks(Rocks, Rock.LocalCm, LargestRadiusCm))
			{
				Rocks.Add(Rock);
				continue;
			}
		}
		++Skipped;
	}

	for (int32 Index = Dense; Index < Belt.Count && WorkLeft > 0; ++Index)
	{
		FSKKBBeltRock Rock;
		RollLook(Rock);
		// The size is drawn once per rock, before its tries, so a rock keeps the size its weight gave it: a crowded
		// belt skips big rocks instead of quietly shrinking them.
		const float RadiusCm = PickRockRadius(PositionStream, Belt.Sizes, TotalWeight);
		bool bPlaced = false;
		for (int32 Attempt = 0; Attempt < Belt.MaxPlacementTries && !bPlaced && WorkLeft > 0; ++Attempt)
		{
			--WorkLeft;
			FVector Point;
			if (!DrawBeltPoint(PositionStream, Belt, Phase, Point)
				|| !Clearance.IsClearOfBodies(Point, RadiusCm) || !Clearance.IsClearOfRocks(Rocks, Point, RadiusCm))
			{
				continue;
			}
			Rock.LocalCm = Point;
			Rock.RadiusCm = RadiusCm;
			Rocks.Add(Rock);
			bPlaced = true;
		}
		if (!bPlaced)
		{
			++Skipped;
		}
	}
	// Includes every unattempted rock when the shared work budget runs out.
	Skipped = Belt.Count - Rocks.Num();
	if (WorkLeft == 0) Notes.Add(TEXT("Placement work limit reached; remaining rocks were skipped."));
	if (OutWarning) *OutWarning = FString::Join(Notes, TEXT("\n"));

	if (OutSkipped)
	{
		*OutSkipped = Skipped;
	}
	return Rocks;
}
