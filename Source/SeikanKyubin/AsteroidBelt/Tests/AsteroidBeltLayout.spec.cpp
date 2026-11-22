#include "Misc/AutomationTest.h"

#include "AsteroidBelt/AsteroidBeltLayout.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

namespace AsteroidBeltLayoutTest
{
	const FFloatInterval SpinRange(0.1f, 0.6f);

	TArray<FSKKBBeltRock> Layout(const FSKKBBeltLayoutParams& P, int32* OutSkipped = nullptr,
		FString* OutWarning = nullptr, const TArray<FSphere>& Obstacles = TArray<FSphere>(),
		const TArray<TInterval<double>>& Swept = TArray<TInterval<double>>())
	{
		return GenerateBeltLayout(P, Obstacles, Swept, SpinRange, OutSkipped, OutWarning);
	}

	FSKKBRockSize MakeSize(const float RadiusCm, const float Weight)
	{
		FSKKBRockSize Size;
		Size.RadiusCm = RadiusCm;
		Size.Weight = Weight;
		return Size;
	}

	/** One size, so a test chooses what a rock's radius is. */
	void UseOneSize(FSKKBBeltLayoutParams& P, const float RadiusCm)
	{
		P.Sizes = { MakeSize(RadiusCm, 1.f) };
	}

	/**
	 * A belt whose every input this spec sets itself, with numbers that are not the belt's start values: a behaviour
	 * test starts here and sets what it depends on, so retuning the start values breaks only the test that pins them.
	 */
	FSKKBBeltLayoutParams MakeTestBelt()
	{
		FSKKBBeltLayoutParams P;
		P.Shape = ESKKBBeltShape::Ring;
		P.InnerRadiusCm = 8000.f;
		P.OuterRadiusCm = 9000.f;
		P.HalfHeightCm = 800.f;
		P.BoxExtentCm = FVector(4000.0, 4000.0, 600.0);
		P.SphereInnerRadiusCm = 1500.f;
		P.SphereOuterRadiusCm = 4000.f;
		P.Count = 100;
		P.Seed = 4242;
		P.Sizes = { MakeSize(40.f, 1.f), MakeSize(100.f, 1.f), MakeSize(160.f, 1.f) };
		P.DenseArcCount = 4;
		P.DenseArcRocks = 5;
		P.DenseArcSpacingCm = 360.f;
		P.ClearanceCm = 0.f;
		P.MaxPlacementTries = 400;
		P.MeshCount = 1;
		return P;
	}

	double MiddleOf(const FSKKBBeltLayoutParams& P)
	{
		return 0.5 * (double(P.InnerRadiusCm) + double(P.OuterRadiusCm));
	}

	/** The rocks the dense arcs hold: all of them for a ring, up to Count. */
	int32 DenseOf(const FSKKBBeltLayoutParams& P)
	{
		return int32(FMath::Min<int64>(P.Count, int64(P.DenseArcCount) * int64(P.DenseArcRocks)));
	}

	/** The largest size a rock can have: the dense arcs' rocks are this large. */
	float LargestRadiusOf(const FSKKBBeltLayoutParams& P)
	{
		float Largest = 0.f;
		for (const FSKKBRockSize& Size : P.Sizes)
		{
			if (Size.RadiusCm > 0.f && Size.Weight > 0.f)
			{
				Largest = FMath::Max(Largest, Size.RadiusCm);
			}
		}
		return Largest;
	}

	double XYDistance(const FVector& Point)
	{
		return FVector2D(Point.X, Point.Y).Size();
	}

	double AngleDeg(const FVector& Point)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Point.Y, Point.X));
	}

	/** An angle wrapped into (-180, 180]. */
	double WrapDeg(const double Degrees)
	{
		return Degrees - 360.0 * FMath::CeilToDouble(Degrees / 360.0 - 0.5);
	}

	/** The angle halfway along an arc of Num rocks that starts at index First (an arc spans well under 180 degrees). */
	double ArcCentreDeg(const TArray<FSKKBBeltRock>& Rocks, const int32 First, const int32 Num)
	{
		const double Start = AngleDeg(Rocks[First].LocalCm);
		return Start + 0.5 * WrapDeg(AngleDeg(Rocks[First + Num - 1].LocalCm) - Start);
	}

	int32 CountDense(const TArray<FSKKBBeltRock>& Rocks)
	{
		int32 Dense = 0;
		for (const FSKKBBeltRock& Rock : Rocks)
		{
			Dense += Rock.bDense ? 1 : 0;
		}
		return Dense;
	}

	bool IsFiniteRock(const FSKKBBeltRock& Rock)
	{
		return FMath::IsFinite(Rock.LocalCm.SizeSquared()) && FMath::IsFinite(Rock.RadiusCm) && Rock.RadiusCm > 0.f
			&& !Rock.Rotation.ContainsNaN() && FMath::IsFinite(Rock.SpinAxis.SizeSquared())
			&& FMath::IsFinite(Rock.SpinRadS);
	}

	bool AreSameRock(const FSKKBBeltRock& A, const FSKKBBeltRock& B)
	{
		return A.LocalCm.Equals(B.LocalCm, 0.0) && A.RadiusCm == B.RadiusCm && A.MeshIndex == B.MeshIndex
			&& A.Rotation.Equals(B.Rotation, 0.0) && A.SpinAxis.Equals(B.SpinAxis, 0.0) && A.SpinRadS == B.SpinRadS
			&& A.bDense == B.bDense;
	}

	int32 CountLines(const FString& Text)
	{
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		return Lines.Num();
	}

	/** True when every rock stays at least Clearance from the others and from the obstacles. */
	bool AreRocksClear(const TArray<FSKKBBeltRock>& Rocks, const TArray<FSphere>& Obstacles, const double Clearance)
	{
		for (int32 Index = 0; Index < Rocks.Num(); ++Index)
		{
			for (const FSphere& Obstacle : Obstacles)
			{
				if (FVector::Dist(Rocks[Index].LocalCm, Obstacle.Center) < Rocks[Index].RadiusCm + Obstacle.W + Clearance)
				{
					return false;
				}
			}
			for (int32 Other = Index + 1; Other < Rocks.Num(); ++Other)
			{
				if (FVector::Dist(Rocks[Index].LocalCm, Rocks[Other].LocalCm)
					< Rocks[Index].RadiusCm + Rocks[Other].RadiusCm + Clearance)
				{
					return false;
				}
			}
		}
		return true;
	}

	int32 CountInside(const TArray<FSKKBBeltRock>& Rocks, const TArray<FSphere>& Obstacles)
	{
		int32 Inside = 0;
		for (const FSKKBBeltRock& Rock : Rocks)
		{
			for (const FSphere& Obstacle : Obstacles)
			{
				if (FVector::Dist(Rock.LocalCm, Obstacle.Center) < Rock.RadiusCm + Obstacle.W)
				{
					++Inside;
					break;
				}
			}
		}
		return Inside;
	}

	/** Rocks whose centre is in [Low - r, High + r], the band a swept body's path blocks. */
	int32 CountInBand(const TArray<FSKKBBeltRock>& Rocks, const double Low, const double High)
	{
		int32 Inside = 0;
		for (const FSKKBBeltRock& Rock : Rocks)
		{
			const double Radius = Rock.LocalCm.Size();
			Inside += (Radius >= Low - Rock.RadiusCm && Radius <= High + Rock.RadiusCm) ? 1 : 0;
		}
		return Inside;
	}
}

BEGIN_DEFINE_SPEC(FAsteroidBeltLayoutSpec, "SKKB.AsteroidBelt.Layout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAsteroidBeltLayoutSpec)

void FAsteroidBeltLayoutSpec::Define()
{
	using namespace AsteroidBeltLayoutTest;

	// The one test that writes the start values as literals.
	It("pins the belt layout start values", [this]()
	{
		const FSKKBBeltLayoutParams P = MakeDefaultBeltParams();

		TestEqual(TEXT("Shape"), P.Shape, ESKKBBeltShape::Ring);
		TestEqual(TEXT("InnerRadiusCm"), P.InnerRadiusCm, 15700.f);
		TestEqual(TEXT("OuterRadiusCm"), P.OuterRadiusCm, 17100.f);
		TestEqual(TEXT("HalfHeightCm"), P.HalfHeightCm, 1500.f);
		TestTrue(TEXT("BoxExtentCm"), P.BoxExtentCm.Equals(FVector(10000.0, 10000.0, 1500.0), 0.0));
		TestEqual(TEXT("SphereInnerRadiusCm"), P.SphereInnerRadiusCm, 0.f);
		TestEqual(TEXT("SphereOuterRadiusCm"), P.SphereOuterRadiusCm, 5000.f);
		TestEqual(TEXT("Count"), P.Count, 180);
		TestEqual(TEXT("Seed"), P.Seed, 12345);
		if (TestEqual(TEXT("Sizes.Num()"), P.Sizes.Num(), 3))
		{
			const float ExpectedRadii[] = { 50.f, 150.f, 250.f };
			for (int32 Index = 0; Index < 3; ++Index)
			{
				TestEqual(*FString::Printf(TEXT("Sizes[%d].RadiusCm"), Index), P.Sizes[Index].RadiusCm, ExpectedRadii[Index]);
				TestEqual(*FString::Printf(TEXT("Sizes[%d].Weight"), Index), P.Sizes[Index].Weight, 1.f);
			}
		}
		TestEqual(TEXT("DenseArcCount"), P.DenseArcCount, 3);
		TestEqual(TEXT("DenseArcRocks"), P.DenseArcRocks, 7);
		TestEqual(TEXT("DenseArcSpacingCm"), P.DenseArcSpacingCm, 520.f);
		TestEqual(TEXT("ClearanceCm"), P.ClearanceCm, 0.f);
		TestEqual(TEXT("MaxPlacementTries"), P.MaxPlacementTries, 600);
		TestEqual(TEXT("MeshCount"), P.MeshCount, 1);
	});

	// The two tests of the start belt derive every number from the start values they read.
	Describe("the start belt", [this]()
	{
		It("places Count rocks inside the ring", [this]()
		{
			const FSKKBBeltLayoutParams P = MakeDefaultBeltParams();
			int32 Skipped = -1;
			FString Warning;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, &Warning);

			TestEqual(TEXT("rocks"), Rocks.Num(), P.Count);
			TestEqual(TEXT("skipped"), Skipped, 0);
			TestTrue(TEXT("a clean layout warns about nothing"), Warning.IsEmpty());
			TestEqual(TEXT("dense rocks"), CountDense(Rocks), DenseOf(P));
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				const double Ring = XYDistance(Rock.LocalCm);
				if (Rock.bDense)
				{
					TestTrue(TEXT("a dense rock sits on the ring's middle"), FMath::IsNearlyEqual(Ring, MiddleOf(P), 1.0));
				}
				else
				{
					TestTrue(TEXT("a rock is inside the ring"), Ring >= P.InnerRadiusCm && Ring <= P.OuterRadiusCm);
					TestTrue(TEXT("a rock is inside the ring's height"), FMath::Abs(Rock.LocalCm.Z) <= P.HalfHeightCm);
				}
			}
		});

		It("places the arcs of the largest rocks a spacing apart", [this]()
		{
			const FSKKBBeltLayoutParams P = MakeDefaultBeltParams();
			const TArray<FSKKBBeltRock> Rocks = Layout(P);

			TArray<FSKKBBeltRock> Dense;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				if (Rock.bDense)
				{
					Dense.Add(Rock);
				}
			}
			if (!TestEqual(TEXT("dense rocks"), Dense.Num(), DenseOf(P)))
			{
				return;
			}

			for (const FSKKBBeltRock& Rock : Dense)
			{
				TestEqual(TEXT("a dense rock is the largest size"), Rock.RadiusCm, LargestRadiusOf(P));
				TestEqual(TEXT("a dense rock is on the belt's plane"), Rock.LocalCm.Z, 0.0);
			}
			// Neighbours are one spacing apart along the middle circle: a chord of the spacing's angle.
			const double Middle = MiddleOf(P);
			const double Chord = 2.0 * Middle * FMath::Sin(P.DenseArcSpacingCm / (2.0 * Middle));
			for (int32 Arc = 0; Arc < P.DenseArcCount; ++Arc)
			{
				for (int32 Rock = 0; Rock + 1 < P.DenseArcRocks; ++Rock)
				{
					const int32 Index = Arc * P.DenseArcRocks + Rock;
					TestTrue(TEXT("neighbours in an arc are a spacing apart"),
						FMath::IsNearlyEqual(FVector::Dist(Dense[Index].LocalCm, Dense[Index + 1].LocalCm), Chord, 1.0));
				}
			}
			// The arcs are spread evenly round the ring.
			if (P.DenseArcCount > 1)
			{
				for (int32 Arc = 0; Arc < P.DenseArcCount; ++Arc)
				{
					const int32 Next = (Arc + 1) % P.DenseArcCount;
					const double Gap = WrapDeg(ArcCentreDeg(Dense, Next * P.DenseArcRocks, P.DenseArcRocks)
						- ArcCentreDeg(Dense, Arc * P.DenseArcRocks, P.DenseArcRocks));
					TestTrue(TEXT("the arcs are evenly spaced"),
						FMath::IsNearlyEqual(WrapDeg(Gap - 360.0 / P.DenseArcCount), 0.0, 0.001));
				}
			}
		});
	});

	Describe("a ring", [this]()
	{
		It("fills the arcs one by one up to Count", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			// The first arc, and the second as far as its middle rock.
			const int32 Middle = (P.DenseArcRocks - 1) / 2;
			P.Count = P.DenseArcRocks + Middle + 1;
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped);

			TestEqual(TEXT("rocks"), Rocks.Num(), P.Count);
			TestEqual(TEXT("skipped"), Skipped, 0);
			TestEqual(TEXT("fewer rocks than the arcs hold: all dense"), CountDense(Rocks), P.Count);
			if (Rocks.Num() == P.Count)
			{
				const double Gap = WrapDeg(AngleDeg(Rocks[P.DenseArcRocks + Middle].LocalCm) - AngleDeg(Rocks[Middle].LocalCm));
				TestTrue(TEXT("the second arc opens one arc-step round from the first"),
					FMath::IsNearlyEqual(Gap, 360.0 / P.DenseArcCount, 0.001));
			}
		});
	});

	Describe("the draws", [this]()
	{
		It("is the same for the same seed and different for another", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.MeshCount = 3;
			const TArray<FSKKBBeltRock> First = Layout(P);
			const TArray<FSKKBBeltRock> Again = Layout(P);
			++P.Seed;
			const TArray<FSKKBBeltRock> Other = Layout(P);

			if (!TestEqual(TEXT("same count"), First.Num(), Again.Num()))
			{
				return;
			}
			bool bSame = true;
			for (int32 Index = 0; Index < First.Num(); ++Index)
			{
				bSame = bSame && AreSameRock(First[Index], Again[Index]);
			}
			TestTrue(TEXT("the same seed places the same rocks"), bSame);

			bool bDifferent = Other.Num() != First.Num();
			for (int32 Index = 0; !bDifferent && Index < First.Num(); ++Index)
			{
				bDifferent = !First[Index].LocalCm.Equals(Other[Index].LocalCm, 1.0);
			}
			TestTrue(TEXT("another seed places other rocks"), bDifferent);
		});

		It("keeps a look change from moving rocks", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.MeshCount = 1;
			const TArray<FSKKBBeltRock> One = Layout(P);
			P.MeshCount = 3;
			const TArray<FSKKBBeltRock> Three = Layout(P);

			if (!TestEqual(TEXT("same count"), One.Num(), Three.Num()))
			{
				return;
			}
			bool bSameRocks = true;
			bool bUsesAllMeshes = true;
			TSet<int32> Meshes;
			for (int32 Index = 0; Index < One.Num(); ++Index)
			{
				FSKKBBeltRock Moved = Three[Index];
				Moved.MeshIndex = One[Index].MeshIndex;
				bSameRocks = bSameRocks && AreSameRock(One[Index], Moved);
				bUsesAllMeshes = bUsesAllMeshes && One[Index].MeshIndex == 0;
				Meshes.Add(Three[Index].MeshIndex);
			}
			TestTrue(TEXT("only the mesh index changes with the mesh count"), bSameRocks);
			TestTrue(TEXT("one mesh means index 0"), bUsesAllMeshes);
			TestEqual(TEXT("three meshes are all used"), Meshes.Num(), 3);
			for (const int32 Mesh : Meshes)
			{
				TestTrue(TEXT("a mesh index is in range"), Mesh >= 0 && Mesh < 3);
			}
		});

		It("gives each rock a unit spin axis, a rotation and a spin in range", [this]()
		{
			const TArray<FSKKBBeltRock> Rocks = Layout(MakeTestBelt());

			TSet<float> Spins;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestTrue(TEXT("the spin axis is a unit vector"), FMath::IsNearlyEqual(Rock.SpinAxis.Size(), 1.0, 1e-6));
				TestTrue(TEXT("the rotation is a unit quaternion"), FMath::IsNearlyEqual(Rock.Rotation.Size(), 1.0, 1e-6));
				TestTrue(TEXT("the spin is in range"), Rock.SpinRadS >= SpinRange.Min && Rock.SpinRadS <= SpinRange.Max);
				Spins.Add(Rock.SpinRadS);
			}
			TestTrue(TEXT("the rocks do not all spin alike"), Spins.Num() > 1);
		});

		It("picks sizes by weight", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = 800;
			P.DenseArcCount = 0;
			P.Sizes = { MakeSize(10.f, 3.f), MakeSize(20.f, 1.f), MakeSize(400.f, 0.f) };
			const TArray<FSKKBBeltRock> Rocks = Layout(P);

			int32 Small = 0;
			int32 Medium = 0;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				Small += Rock.RadiusCm == 10.f ? 1 : 0;
				Medium += Rock.RadiusCm == 20.f ? 1 : 0;
			}
			TestEqual(TEXT("a weight of 0 is never picked"), Small + Medium, Rocks.Num());
			TestTrue(TEXT("a size of weight 3 is picked about three times as often as one of weight 1"),
				Small > 2.2 * Medium && Small < 4.2 * Medium);
		});

		It("draws a rock's size once, however many tries it takes", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = 1;
			P.DenseArcCount = 0;
			P.Sizes = { MakeSize(10.f, 1.f), MakeSize(20.f, 1.f) };
			// A body over most of the ring: most seeds' first try lands in it and the rock has to try again.
			const double Middle = MiddleOf(P);
			const TArray<FSphere> Obstacles = { FSphere(FVector(Middle, 0.0, 0.0), 1.7 * Middle) };

			int32 Retried = 0;
			bool bSameSizes = true;
			for (int32 Seed = 1; Seed <= 40; ++Seed)
			{
				P.Seed = Seed;
				const TArray<FSKKBBeltRock> Free = Layout(P);
				const TArray<FSKKBBeltRock> Blocked = Layout(P, nullptr, nullptr, Obstacles);
				if (!TestEqual(TEXT("a rock is placed either way"), Free.Num() + Blocked.Num(), 2))
				{
					return;
				}
				bSameSizes = bSameSizes && Free[0].RadiusCm == Blocked[0].RadiusCm;
				Retried += Free[0].LocalCm.Equals(Blocked[0].LocalCm, 1.0) ? 0 : 1;
			}
			TestTrue(TEXT("the obstacle did make rocks try again"), Retried > 0);
			TestTrue(TEXT("a rock that tries again keeps its size"), bSameSizes);
		});

		It("puts a zero-weight size nowhere, not even in the arcs", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Sizes = { MakeSize(10.f, 1.f), MakeSize(400.f, 0.f) };
			const TArray<FSKKBBeltRock> Rocks = Layout(P);

			TestEqual(TEXT("dense rocks"), CountDense(Rocks), DenseOf(P));
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestEqual(TEXT("every rock is the one size left"), Rock.RadiusCm, 10.f);
			}
		});
	});

	Describe("other shapes", [this]()
	{
		It("places a box and a sphere inside their shapes", [this]()
		{
			FSKKBBeltLayoutParams Box = MakeTestBelt();
			Box.Shape = ESKKBBeltShape::Box;
			Box.BoxExtentCm = FVector(5000.0, 5000.0, 1000.0);
			int32 BoxSkipped = -1;
			const TArray<FSKKBBeltRock> InBox = Layout(Box, &BoxSkipped);

			TestEqual(TEXT("box rocks"), InBox.Num(), Box.Count);
			TestEqual(TEXT("box skipped"), BoxSkipped, 0);
			TestEqual(TEXT("a box has no arcs"), CountDense(InBox), 0);
			bool bSpreadsOut = false;
			for (const FSKKBBeltRock& Rock : InBox)
			{
				TestTrue(TEXT("a rock is inside the box"), FMath::Abs(Rock.LocalCm.X) <= Box.BoxExtentCm.X
					&& FMath::Abs(Rock.LocalCm.Y) <= Box.BoxExtentCm.Y && FMath::Abs(Rock.LocalCm.Z) <= Box.BoxExtentCm.Z);
				bSpreadsOut = bSpreadsOut || FMath::Abs(Rock.LocalCm.Z) > 0.5 * Box.BoxExtentCm.Z;
			}
			TestTrue(TEXT("the box rocks use its height"), bSpreadsOut);

			FSKKBBeltLayoutParams Sphere = MakeTestBelt();
			Sphere.Shape = ESKKBBeltShape::Sphere;
			Sphere.SphereInnerRadiusCm = 2000.f;
			Sphere.SphereOuterRadiusCm = 5000.f;
			int32 SphereSkipped = -1;
			const TArray<FSKKBBeltRock> InSphere = Layout(Sphere, &SphereSkipped);

			TestEqual(TEXT("sphere rocks"), InSphere.Num(), Sphere.Count);
			TestEqual(TEXT("sphere skipped"), SphereSkipped, 0);
			TestEqual(TEXT("a sphere has no arcs"), CountDense(InSphere), 0);
			bool bAbove = false;
			bool bBelow = false;
			for (const FSKKBBeltRock& Rock : InSphere)
			{
				const double Radius = Rock.LocalCm.Size();
				TestTrue(TEXT("a rock is inside the shell"),
					Radius >= Sphere.SphereInnerRadiusCm - 1.0 && Radius <= Sphere.SphereOuterRadiusCm + 1.0);
				bAbove = bAbove || Rock.LocalCm.Z > 0.2 * Sphere.SphereOuterRadiusCm;
				bBelow = bBelow || Rock.LocalCm.Z < -0.2 * Sphere.SphereOuterRadiusCm;
			}
			TestTrue(TEXT("the shell rocks go in every direction"), bAbove && bBelow);
		});

		It("fills a shell by volume, not by radius", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Shape = ESKKBBeltShape::Sphere;
			P.SphereInnerRadiusCm = 1000.f;
			P.SphereOuterRadiusCm = 5000.f;
			P.Count = 1000;
			UseOneSize(P, 1.f);
			const TArray<FSKKBBeltRock> Rocks = Layout(P);

			// Half the shell's volume lies inside this radius: r^3 - Inner^3 = (Outer^3 - Inner^3) / 2.
			const double InnerCubed = FMath::Pow(double(P.SphereInnerRadiusCm), 3.0);
			const double OuterCubed = FMath::Pow(double(P.SphereOuterRadiusCm), 3.0);
			const double MedianRadius = FMath::Pow(0.5 * (InnerCubed + OuterCubed), 1.0 / 3.0);
			int32 Inside = 0;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				Inside += Rock.LocalCm.Size() < MedianRadius ? 1 : 0;
			}
			TestTrue(TEXT("about half the rocks are inside the median radius"), Inside > 430 && Inside < 570);
		});
	});

	Describe("clearance", [this]()
	{
		It("keeps rocks apart and off obstacles", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.ClearanceCm = 10.f;

			// Eight bodies on the ring's middle, each as wide as the ring.
			const double Middle = MiddleOf(P);
			const double BodyRadius = P.OuterRadiusCm - P.InnerRadiusCm;
			TArray<FSphere> Obstacles;
			for (int32 Index = 0; Index < 8; ++Index)
			{
				const double Angle = Index * UE_TWO_PI / 8.0;
				Obstacles.Add(FSphere(FVector(Middle * FMath::Cos(Angle), Middle * FMath::Sin(Angle), 0.0), BodyRadius));
			}
			const TArray<FSKKBBeltRock> Without = Layout(P);
			TestTrue(TEXT("the obstacles do matter to this layout"), CountInside(Without, Obstacles) > 0);
			TestTrue(TEXT("the layout without obstacles keeps rocks apart"), AreRocksClear(Without, TArray<FSphere>(), 10.0));

			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, nullptr, Obstacles);
			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			TestTrue(TEXT("every rock is clear of every other and of the obstacles"), AreRocksClear(Rocks, Obstacles, 10.0));
		});

		It("keeps out of swept radii", [this]()
		{
			const FSKKBBeltLayoutParams P = MakeTestBelt();
			// A band over the ring's middle: the arcs cannot sit on it and the ordinary rocks keep off it.
			const double Middle = MiddleOf(P);
			const double BandLow = Middle - 400.0;
			const double BandHigh = Middle + 100.0;
			const TArray<TInterval<double>> Swept = { TInterval<double>(BandLow, BandHigh) };

			const TArray<FSKKBBeltRock> Without = Layout(P);
			TestTrue(TEXT("the band does matter to this layout"), CountInBand(Without, BandLow, BandHigh) > 0);

			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, nullptr, TArray<FSphere>(), Swept);
			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			TestEqual(TEXT("no arc rock sits on the band"), CountDense(Rocks), 0);
			TestTrue(TEXT("ordinary rocks still find room"), Rocks.Num() > (P.Count - DenseOf(P)) / 2);
			TestEqual(TEXT("no rock touches the swept band"), CountInBand(Rocks, BandLow, BandHigh), 0);
		});

		It("does not add the clearance to a swept band", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Shape = ESKKBBeltShape::Sphere;
			P.SphereInnerRadiusCm = 2000.f;
			P.SphereOuterRadiusCm = 5000.f;
			P.Count = 200;
			P.ClearanceCm = 500.f;
			const double RockRadius = 50.0;
			UseOneSize(P, float(RockRadius));
			const double BandLow = 3000.0;
			const double BandHigh = 3100.0;
			const TArray<TInterval<double>> Swept = { TInterval<double>(BandLow, BandHigh) };
			const TArray<FSKKBBeltRock> Rocks = Layout(P, nullptr, nullptr, TArray<FSphere>(), Swept);

			// Rocks keep ClearanceCm from bodies, not from a swept band, so some sit nearer the band than that.
			int32 NearTheBand = 0;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				const double Radius = Rock.LocalCm.Size();
				NearTheBand += (Radius > BandHigh + RockRadius && Radius < BandHigh + RockRadius + P.ClearanceCm) ? 1 : 0;
			}
			TestEqual(TEXT("no rock touches the swept band"), CountInBand(Rocks, BandLow, BandHigh), 0);
			TestTrue(TEXT("a rock may sit closer to the band than the clearance"), NearTheBand > 0);
		});
	});

	Describe("a belt that cannot fit", [this]()
	{
		It("bounds the total attempts and accounts for the untried remainder", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Shape = ESKKBBeltShape::Box;
			P.Count = 1000000;
			P.MaxPlacementTries = MAX_int32;
			int32 Skipped = 0;
			FString Warning;
			const TArray<FSphere> Obstacles = { FSphere(FVector::ZeroVector, 100000.0) };
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, &Warning, Obstacles);
			TestEqual(TEXT("all accounted"), Rocks.Num() + Skipped, P.Count);
			TestEqual(TEXT("obstacle blocks all"), Rocks.Num(), 0);
			TestTrue(TEXT("work limit reported"), Warning.Contains(TEXT("work limit")));
		});
		It("rejects nonfinite geometry and sizes", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.InnerRadiusCm = std::numeric_limits<float>::quiet_NaN();
			P.OuterRadiusCm = std::numeric_limits<float>::infinity();
			P.Sizes = { MakeSize(std::numeric_limits<float>::infinity(), 1.f) };
			int32 Skipped = 0;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped);
			TestEqual(TEXT("count preserved"), Rocks.Num() + Skipped, P.Count);
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestTrue(TEXT("finite rock"), IsFiniteRock(Rock));
			}
		});
		It("keeps the count budget", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = 0;
			int32 Skipped = -1;
			TestEqual(TEXT("Count 0 places nothing"), Layout(P, &Skipped).Num(), 0);
			TestEqual(TEXT("Count 0 skips nothing"), Skipped, 0);

			// Every phase of the arcs is blocked: bodies along the ring's middle, so close that any point on it is nearer
			// to one than a largest rock can be.
			P.Count = 150;
			const double Middle = MiddleOf(P);
			const double BodyRadius = 100.0;
			const double Spacing = LargestRadiusOf(P) + BodyRadius;
			const int32 BodyCount = FMath::CeilToInt(UE_TWO_PI * Middle / Spacing);
			TArray<FSphere> Obstacles;
			for (int32 Index = 0; Index < BodyCount; ++Index)
			{
				const double Angle = Index * UE_TWO_PI / BodyCount;
				Obstacles.Add(FSphere(FVector(Middle * FMath::Cos(Angle), Middle * FMath::Sin(Angle), 0.0), BodyRadius));
			}
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, nullptr, Obstacles);

			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			TestEqual(TEXT("no arc finds a clear phase"), CountDense(Rocks), 0);
			TestTrue(TEXT("the arcs' rocks are skipped"), Skipped >= DenseOf(P));
			TestTrue(TEXT("the ordinary rocks are still placed"), Rocks.Num() > 0);
			TestTrue(TEXT("and stay clear of the bodies"), AreRocksClear(Rocks, Obstacles, 0.0));
		});

		It("skips rocks that find no free point", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Shape = ESKKBBeltShape::Box;
			P.BoxExtentCm = FVector(100.0, 100.0, 100.0);
			P.Count = 50;
			UseOneSize(P, 50.f);
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped);

			TestTrue(TEXT("not every rock fits"), Rocks.Num() < P.Count);
			TestTrue(TEXT("some fit"), Rocks.Num() > 0);
			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			TestTrue(TEXT("the rocks that fit keep apart"), AreRocksClear(Rocks, TArray<FSphere>(), 0.0));
		});

		It("skips every rock that touches a body that fills the belt", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Shape = ESKKBBeltShape::Box;
			P.BoxExtentCm = FVector(1000.0, 1000.0, 1000.0);
			P.Count = 20;
			int32 Skipped = -1;
			const TArray<FSphere> Fill = { FSphere(FVector::ZeroVector, 100000.0) };
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, nullptr, Fill);

			TestEqual(TEXT("nothing is placed"), Rocks.Num(), 0);
			TestEqual(TEXT("every rock is counted"), Skipped, P.Count);
		});

		It("skips the arc rocks that overlap, not the whole arc", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			// Neighbours closer than two largest rocks are wide.
			P.DenseArcSpacingCm = LargestRadiusOf(P);
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped);

			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			TestTrue(TEXT("rocks that crowd each other are left out"), Skipped > 0);
			TestTrue(TEXT("rocks still keep apart"), AreRocksClear(Rocks, TArray<FSphere>(), 0.0));
			TestTrue(TEXT("the arcs keep what fits"), CountDense(Rocks) > 0);
		});
	});

	Describe("normalizes bad inputs", [this]()
	{
		It("swaps a ring's inner and outer radius", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			const double Low = P.InnerRadiusCm;
			const double High = P.OuterRadiusCm;
			Swap(P.InnerRadiusCm, P.OuterRadiusCm);
			FString Warning;
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, &Warning);

			TestEqual(TEXT("rocks"), Rocks.Num() + Skipped, P.Count);
			TestEqual(TEXT("it fixes one thing"), CountLines(Warning), 1);
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestTrue(TEXT("the rock is finite"), IsFiniteRock(Rock));
				TestTrue(TEXT("the rock is inside the swapped ring"),
					XYDistance(Rock.LocalCm) >= Low - 1.0 && XYDistance(Rock.LocalCm) <= High + 1.0);
			}
		});

		It("swaps a shell's inner and outer radius", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Shape = ESKKBBeltShape::Sphere;
			const double Low = P.SphereInnerRadiusCm;
			const double High = P.SphereOuterRadiusCm;
			Swap(P.SphereInnerRadiusCm, P.SphereOuterRadiusCm);
			FString Warning;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, nullptr, &Warning);

			TestEqual(TEXT("it fixes one thing"), CountLines(Warning), 1);
			TestEqual(TEXT("rocks"), Rocks.Num(), P.Count);
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestTrue(TEXT("the rock is inside the swapped shell"),
					Rock.LocalCm.Size() >= Low - 1.0 && Rock.LocalCm.Size() <= High + 1.0);
			}
		});

		It("makes negative extents and a negative half height positive", [this]()
		{
			FSKKBBeltLayoutParams Box = MakeTestBelt();
			Box.Shape = ESKKBBeltShape::Box;
			const FVector Extent = Box.BoxExtentCm;
			Box.BoxExtentCm = FVector(-Extent.X, Extent.Y, -Extent.Z);
			FString BoxWarning;
			const TArray<FSKKBBeltRock> InBox = Layout(Box, nullptr, &BoxWarning);
			TestFalse(TEXT("a box with negative extents warns"), BoxWarning.IsEmpty());
			TestEqual(TEXT("box rocks"), InBox.Num(), Box.Count);
			for (const FSKKBBeltRock& Rock : InBox)
			{
				TestTrue(TEXT("a rock is inside the box"), FMath::Abs(Rock.LocalCm.X) <= Extent.X
					&& FMath::Abs(Rock.LocalCm.Y) <= Extent.Y && FMath::Abs(Rock.LocalCm.Z) <= Extent.Z);
			}

			FSKKBBeltLayoutParams Ring = MakeTestBelt();
			const double HalfHeight = Ring.HalfHeightCm;
			Ring.HalfHeightCm = -Ring.HalfHeightCm;
			FString RingWarning;
			const TArray<FSKKBBeltRock> InRing = Layout(Ring, nullptr, &RingWarning);
			TestFalse(TEXT("a ring with a negative half height warns"), RingWarning.IsEmpty());
			for (const FSKKBBeltRock& Rock : InRing)
			{
				TestTrue(TEXT("a rock is inside the ring's height"), FMath::Abs(Rock.LocalCm.Z) <= HalfHeight);
			}
		});

		It("falls back to one 100 cm size when no size can be picked", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = 30;
			P.Sizes.Reset();
			FString EmptyWarning;
			const TArray<FSKKBBeltRock> Empty = Layout(P, nullptr, &EmptyWarning);
			TestEqual(TEXT("an empty list warns once"), CountLines(EmptyWarning), 1);
			TestEqual(TEXT("an empty list still places Count rocks"), Empty.Num(), P.Count);
			for (const FSKKBBeltRock& Rock : Empty)
			{
				TestEqual(TEXT("the fallback size is 100 cm"), Rock.RadiusCm, 100.f);
			}

			P.Sizes = { MakeSize(50.f, 0.f), MakeSize(150.f, -1.f) };
			FString ZeroWarning;
			const TArray<FSKKBBeltRock> Zero = Layout(P, nullptr, &ZeroWarning);
			TestEqual(TEXT("sizes that all have no weight warn once"), CountLines(ZeroWarning), 1);
			for (const FSKKBBeltRock& Rock : Zero)
			{
				TestEqual(TEXT("the fallback size is 100 cm"), Rock.RadiusCm, 100.f);
			}
		});

		It("drops sizes without a radius", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = 60;
			P.Sizes = { MakeSize(0.f, 1.f), MakeSize(-30.f, 1.f), MakeSize(40.f, 1.f) };
			FString Warning;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, nullptr, &Warning);

			TestEqual(TEXT("it fixes one thing"), CountLines(Warning), 1);
			TestEqual(TEXT("rocks"), Rocks.Num(), P.Count);
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestEqual(TEXT("only the 40 cm size is left"), Rock.RadiusCm, 40.f);
			}
		});

		It("raises zero placement tries to one", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.MaxPlacementTries = 0;
			FString Warning;
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, &Warning);

			TestEqual(TEXT("it fixes one thing"), CountLines(Warning), 1);
			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			TestTrue(TEXT("one try places some rocks"), Rocks.Num() > 0);
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestTrue(TEXT("the rock is finite"), IsFiniteRock(Rock));
			}
		});

		It("treats a negative Count as 0", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = -5;
			FString Warning;
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, &Warning);

			TestEqual(TEXT("no rocks"), Rocks.Num(), 0);
			TestEqual(TEXT("nothing skipped"), Skipped, 0);
			TestEqual(TEXT("it fixes one thing"), CountLines(Warning), 1);
		});

		It("notes each fix once when everything is wrong", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			Swap(P.InnerRadiusCm, P.OuterRadiusCm);
			P.Sizes.Reset();
			P.MaxPlacementTries = 0;
			P.Count = -5;
			FString Warning;
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped, &Warning);

			TestEqual(TEXT("four fixes, four notes"), CountLines(Warning), 4);
			TestEqual(TEXT("no rocks"), Rocks.Num() + Skipped, 0);
		});

		It("survives an arc made of nothing", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.InnerRadiusCm = 0.f;
			P.OuterRadiusCm = 0.f;
			P.Count = 25;
			int32 Skipped = -1;
			const TArray<FSKKBBeltRock> Rocks = Layout(P, &Skipped);

			TestEqual(TEXT("every rock is placed or counted"), Rocks.Num() + Skipped, P.Count);
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				TestTrue(TEXT("the rock is finite"), IsFiniteRock(Rock));
			}

			FSKKBBeltLayoutParams Negative = MakeTestBelt();
			Negative.DenseArcCount = -2;
			Negative.DenseArcRocks = -7;
			Negative.DenseArcSpacingCm = -Negative.DenseArcSpacingCm;
			int32 NegativeSkipped = -1;
			const TArray<FSKKBBeltRock> NoArcs = Layout(Negative, &NegativeSkipped);
			TestEqual(TEXT("negative arcs make no arcs"), CountDense(NoArcs), 0);
			TestEqual(TEXT("every rock is placed or counted"), NoArcs.Num() + NegativeSkipped, Negative.Count);
		});
	});

	Describe("the density", [this]()
	{
		It("follows the three-lobed density", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.DenseArcCount = 0;
			P.Count = 2000;
			P.Seed = 12345;
			UseOneSize(P, 1.f);
			const TArray<FSKKBBeltRock> Rocks = Layout(P);

			int32 Crowded = 0;
			int32 Sparse = 0;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				const double Angle = AngleDeg(Rock.LocalCm);
				Crowded += (Angle > -30.0 && Angle < 30.0) ? 1 : 0;
				Sparse += (Angle >= 30.0 && Angle < 90.0) ? 1 : 0;
			}
			TestTrue(TEXT("rocks pile up where the lobe peaks"), Sparse > 0 && Crowded > 1.6 * Sparse);
		});

		It("puts the lobes where the arcs are", [this]()
		{
			FSKKBBeltLayoutParams P = MakeTestBelt();
			P.Count = 2000;
			P.Seed = 12345;
			UseOneSize(P, 1.f);
			const TArray<FSKKBBeltRock> Rocks = Layout(P);

			// The middle rock of the first arc sits at the arcs' phase.
			const int32 PhaseRock = (P.DenseArcRocks - 1) / 2;
			if (!TestTrue(TEXT("the arcs are placed"), Rocks.Num() > PhaseRock && Rocks[PhaseRock].bDense))
			{
				return;
			}
			const double Phase = AngleDeg(Rocks[PhaseRock].LocalCm);
			int32 Crowded = 0;
			int32 Sparse = 0;
			for (const FSKKBBeltRock& Rock : Rocks)
			{
				if (Rock.bDense)
				{
					continue;
				}
				// The angle past the nearest peak behind the rock, in [0, 120): the lobes repeat every 120 degrees.
				const double Past = AngleDeg(Rock.LocalCm) - Phase;
				const double FromPeak = Past - 120.0 * FMath::FloorToDouble(Past / 120.0);
				Crowded += (FromPeak < 30.0 || FromPeak > 90.0) ? 1 : 0;
				Sparse += (FromPeak >= 30.0 && FromPeak <= 90.0) ? 1 : 0;
			}
			TestTrue(TEXT("rocks pile up at the arcs"), Sparse > 0 && Crowded > 1.6 * Sparse);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
