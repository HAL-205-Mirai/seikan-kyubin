#include "Misc/AutomationTest.h"
#include "World/SolarSystemLayout.h"
#include "World/SolarSystemPreset.h"
#include "World/WorldBoundaryMath.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSolarSystemLayoutSpec, "FCS.World.SolarSystemLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr uint32 LayoutSeed = 12345;
	static constexpr double PositionTolerance = 0.01;
	static constexpr double DotTolerance = 1.0e-3;
	static constexpr double GoldenAxisTolerance = 1.0;
	static constexpr double AngleTolerance = 1.0e-3;

	static const FSolarSystemGeneratorDefaults& CdoGeneratorDefaults()
	{
		return GetDefault<USolarSystemPreset>()->GeneratorDefaults;
	}

	void ExpectNear(const TCHAR* What, double Actual, double Expected, double Tolerance)
	{
		TestTrue(
			*FString::Printf(TEXT("%s: got %.4f, expected %.4f (tol %.4f)"), What, Actual, Expected, Tolerance),
			FMath::IsNearlyEqual(Actual, Expected, Tolerance));
	}

	bool SameRecord(const FPlanetLayout& A, const FPlanetLayout& B) const
	{
		return A.Id == B.Id
			&& A.Position.Equals(B.Position, 0.0)
			&& A.VisualRadius == B.VisualRadius
			&& A.CollisionRadius == B.CollisionRadius
			&& A.OrbitRadius == B.OrbitRadius
			&& A.OrbitAngleDegrees == B.OrbitAngleDegrees
			&& A.OrbitNormal.Equals(B.OrbitNormal, 0.0)
			&& A.Color == B.Color;
	}

END_DEFINE_SPEC(FSolarSystemLayoutSpec)

void FSolarSystemLayoutSpec::Define()
{
	It("constrains collision spheres against translated spherical and rotated box boundaries", [this]()
	{
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Centre = FVector(10, 20, 30);
		Boundary.Extent = 100.0;
		FVector Centre = Boundary.Centre + FVector(20, 30, 0);
		FVector Velocity(50, 7, 0);
		const FVector InsideCentre = Centre;
		const FVector InsideVelocity = Velocity;
		TestTrue(TEXT("inside sphere accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("inside sphere position unchanged"), Centre.Equals(InsideCentre, 0.0));
		TestTrue(TEXT("inside sphere velocity unchanged"), Velocity.Equals(InsideVelocity, 0.0));
		Centre = Boundary.Centre + FVector(90, 0, 0);
		TestTrue(TEXT("boundary sphere accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("boundary sphere position unchanged"), Centre.Equals(Boundary.Centre + FVector(90, 0, 0), 0.0));
		TestTrue(TEXT("boundary sphere outward velocity removed"), Velocity.Equals(FVector(0, 7, 0), 0.001));
		Centre = Boundary.Centre + FVector(120, 0, 0);
		Velocity = FVector(50, 7, 0);
		TestTrue(TEXT("sphere accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("sphere position"), Centre.Equals(Boundary.Centre + FVector(90, 0, 0), 0.001));
		TestTrue(TEXT("sphere tangent preserved"), Velocity.Equals(FVector(0, 7, 0), 0.001));
		Velocity = FVector(-5, 7, 0);
		TestTrue(TEXT("inward sphere accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("inward boundary sphere position unchanged"), Centre.Equals(Boundary.Centre + FVector(90, 0, 0), 0.0));
		TestTrue(TEXT("sphere inward preserved"), Velocity.Equals(FVector(-5, 7, 0), 0.001));

		Boundary.Shape = WorldBoundaryMath::EShape::Box;
		Boundary.Rotation = FRotator(0, 90, 0).Quaternion();
		Centre = Boundary.Centre + Boundary.Rotation.RotateVector(FVector(20, 30, 5));
		Velocity = Boundary.Rotation.RotateVector(FVector(4, -6, 8));
		const FVector InsideBoxCentre = Centre;
		const FVector InsideBoxVelocity = Velocity;
		TestTrue(TEXT("inside box accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("inside box position unchanged"), Centre.Equals(InsideBoxCentre, 0.001));
		TestTrue(TEXT("inside box velocity unchanged"), Velocity.Equals(InsideBoxVelocity, 0.001));
		Centre = Boundary.Centre + Boundary.Rotation.RotateVector(FVector(100, -100, 5));
		Velocity = Boundary.Rotation.RotateVector(FVector(-4, 6, 8));
		TestTrue(TEXT("inward box accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("inward box position clamped"), Centre.Equals(Boundary.Centre + Boundary.Rotation.RotateVector(FVector(90, -90, 5)), 0.001));
		TestTrue(TEXT("box inward velocity preserved"), Velocity.Equals(Boundary.Rotation.RotateVector(FVector(-4, 6, 8)), 0.001));
		Centre = Boundary.Centre + Boundary.Rotation.RotateVector(FVector(110, -120, 5));
		Velocity = Boundary.Rotation.RotateVector(FVector(4, -6, 8));
		TestTrue(TEXT("box accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("box corner position"), Centre.Equals(Boundary.Centre + Boundary.Rotation.RotateVector(FVector(90, -90, 5)), 0.001));
		TestTrue(TEXT("box tangent preserved"), Velocity.Equals(Boundary.Rotation.RotateVector(FVector(0, 0, 8)), 0.001));
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (int32 Sign : {-1, 1})
			{
				FVector LocalCentre = FVector::ZeroVector;
				FVector LocalVelocity = FVector::ZeroVector;
				LocalCentre[Axis] = Sign * 200.0;
				LocalVelocity[Axis] = Sign * 1000.0;
				Centre = Boundary.Centre + Boundary.Rotation.RotateVector(LocalCentre);
				Velocity = Boundary.Rotation.RotateVector(LocalVelocity);
				TestTrue(TEXT("box face accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
				LocalCentre[Axis] = Sign * 90.0;
				TestTrue(TEXT("box face position"), Centre.Equals(Boundary.Centre + Boundary.Rotation.RotateVector(LocalCentre), 0.001));
				TestTrue(TEXT("box outward velocity removed"), Velocity.IsNearlyZero(0.001));
			}
		}
		Velocity = FVector(3, -4, 5);
		const FVector Before = Centre;
		TestFalse(TEXT("oversized sphere rejected"), WorldBoundaryMath::Constrain(Boundary, 100.0, Centre, Velocity));
		TestTrue(TEXT("invalid input leaves position unchanged"), Centre.Equals(Before, 0.0));
		const FVector BeforeVelocity = Velocity;
		TestFalse(TEXT("nonfinite radius rejected"), WorldBoundaryMath::Constrain(Boundary, std::numeric_limits<double>::quiet_NaN(), Centre, Velocity));
		TestTrue(TEXT("nonfinite input leaves position unchanged"), Centre.Equals(Before, 0.0));
		TestTrue(TEXT("nonfinite input leaves velocity unchanged"), Velocity.Equals(BeforeVelocity, 0.0));
		Boundary.Extent = std::numeric_limits<double>::infinity();
		TestFalse(TEXT("nonfinite extent rejected"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("nonfinite extent leaves position unchanged"), Centre.Equals(Before, 0.0));
		TestTrue(TEXT("nonfinite extent leaves velocity unchanged"), Velocity.Equals(BeforeVelocity, 0.0));
	});

	It("preserves exact position and velocity inside a rotated box", [this]()
	{
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Shape = WorldBoundaryMath::EShape::Box;
		Boundary.Centre = FVector(10.25, -20.5, 30.75);
		Boundary.Rotation = FRotator(17, 43, 29).Quaternion();
		Boundary.Extent = 100.0;
		FVector Centre(23.125, -13.375, 44.625);
		FVector Velocity(4.125, -6.375, 8.625);
		const FVector OriginalCentre = Centre;
		const FVector OriginalVelocity = Velocity;
		TestTrue(TEXT("inside box accepted"), WorldBoundaryMath::Constrain(Boundary, 10.0, Centre, Velocity));
		TestTrue(TEXT("inside position exactly unchanged"), Centre.Equals(OriginalCentre, 0.0));
		TestTrue(TEXT("inside velocity exactly unchanged"), Velocity.Equals(OriginalVelocity, 0.0));
	});

	It("corrects a stationary sphere when the boundary moves", [this]()
	{
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Extent = 100.0;
		FVector Position(80, 0, 0);
		FVector Velocity = FVector::ZeroVector;
		Boundary.Centre = FVector(-20, 0, 0);
		TestTrue(TEXT("moved boundary accepted"), WorldBoundaryMath::ConstrainBody(Boundary, 10.0,
			FVector::ZeroVector, FVector::ZeroVector, FQuat::Identity, FVector::ZeroVector, Position, Velocity));
		TestTrue(TEXT("stationary sphere moved inside"), Position.Equals(FVector(70, 0, 0), 0.001));
		TestTrue(TEXT("stationary velocity preserved"), Velocity.IsNearlyZero());
	});

	It("emits one boundary contact until the sphere separates", [this]()
	{
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Centre = FVector(10, 20, 30);
		Boundary.Extent = 100.0;
		WorldBoundaryMath::FContactState Contact;
		FVector Point;
		TestFalse(TEXT("initial correction is silent"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(100, 0, 0), Point));
		TestFalse(TEXT("inside arms contact"), Contact.Sample(Boundary, 10.0, Boundary.Centre, Point));
		TestTrue(TEXT("first contact"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(95, 0, 0), Point));
		TestTrue(TEXT("sphere surface point"), Point.Equals(Boundary.Centre + FVector(100, 0, 0), 0.001));
		TestFalse(TEXT("sliding does not repeat"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(90, 0, 0), Point));
		TestFalse(TEXT("less than hysteresis does not arm"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(89, 0, 0), Point));
		TestFalse(TEXT("still no repeated contact"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(90, 0, 0), Point));
		Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(87, 0, 0), Point);
		TestTrue(TEXT("contact after separation"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(90, 0, 0), Point));
		Contact.Reset();
		TestFalse(TEXT("reset suppresses contact"), Contact.Sample(Boundary, 10.0, Boundary.Centre + FVector(90, 0, 0), Point));

		Boundary.Shape = WorldBoundaryMath::EShape::Box;
		Boundary.Rotation = FRotator(0, 90, 0).Quaternion();
		Contact.Sample(Boundary, 10.0, Boundary.Centre, Point);
		TestTrue(TEXT("rotated box contact"), Contact.Sample(Boundary, 10.0,
			Boundary.Centre + Boundary.Rotation.RotateVector(FVector(95, 20, 0)), Point));
		TestTrue(TEXT("rotated box surface point"), Point.Equals(
			Boundary.Centre + Boundary.Rotation.RotateVector(FVector(100, 20, 0)), 0.001));
	});

	It("constrains a rotated offset sphere using its centre velocity", [this]()
	{
		WorldBoundaryMath::FBoundary Boundary;
		Boundary.Extent = 100.0;
		FVector Position(85, 0, 0);
		FVector Velocity(0, 3, 0);
		const FQuat Rotation = FRotator(0, 90, 0).Quaternion();
		TestTrue(TEXT("body accepted"), WorldBoundaryMath::ConstrainBody(Boundary, 10.0, FVector(0, -10, 0),
			FVector::ZeroVector, Rotation, FVector(0, 0, -1), Position, Velocity));
		TestTrue(TEXT("offset sphere is inside boundary"), Position.Equals(FVector(80, 0, 0), 0.001));
		TestTrue(TEXT("tangential centre velocity is preserved"), Velocity.Equals(FVector(0, 3, 0), 0.001));
		Position = FVector(90, -10, 0);
		Velocity = FVector::ZeroVector;
		TestTrue(TEXT("rotating body accepted"), WorldBoundaryMath::ConstrainBody(Boundary, 10.0, FVector(0, 10, 0),
			FVector::ZeroVector, FQuat::Identity, FVector(0, 0, -1), Position, Velocity));
		TestTrue(TEXT("outward rotation is balanced at the sphere centre"), Velocity.Equals(FVector(-10, 0, 0), 0.001));
	});

	It("emits ten planets on the orbit radius table", [this]()
	{
		const float ExpectedRadii[] = {
			2400.f, 4000.f, 5800.f, 7800.f, 10000.f, 12400.f, 15000.f, 17800.f, 20800.f, 24000.f};
		const TCHAR* const ExpectedHex[] = {
			TEXT("#35b9ce"), TEXT("#ef9451"), TEXT("#8a7bdf"), TEXT("#71bd72"), TEXT("#e46f98"),
			TEXT("#e1c962"), TEXT("#5287df"), TEXT("#c2dadb"), TEXT("#c85b52"), TEXT("#9ea85d"),
		};
		const FSolarSystemGeneratorDefaults& GeneratorDefaults = CdoGeneratorDefaults();

		TestEqual(TEXT("WorldBoundary"), GeneratorDefaults.WorldBoundary, 26000.f);
		TestEqual(TEXT("VisualRadius"), GeneratorDefaults.VisualRadius, 400.f);
		TestEqual(TEXT("TiltMaxDegrees"), GeneratorDefaults.TiltMaxDegrees, 30.f);

		// The literals above are the gold values, so the CDO must match them exactly.
		if (TestEqual(TEXT("default orbit radii count"), GeneratorDefaults.OrbitRadii.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(ExpectedRadii))))
		{
			for (int32 Index = 0; Index < GeneratorDefaults.OrbitRadii.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("default orbit %d"), Index), GeneratorDefaults.OrbitRadii[Index], ExpectedRadii[Index]);
			}
		}

		if (TestEqual(TEXT("default palette count"), GeneratorDefaults.Palette.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(ExpectedHex))))
		{
			for (int32 Index = 0; Index < GeneratorDefaults.Palette.Num(); ++Index)
			{
				const FLinearColor ExpectedColor = FLinearColor::FromSRGBColor(FColor::FromHex(ExpectedHex[Index]));
				TestTrue(*FString::Printf(TEXT("default color %d"), Index), GeneratorDefaults.Palette[Index].Equals(ExpectedColor));
			}
		}

		const TArray<FPlanetLayout> Planets = SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed);
		if (!TestEqual(TEXT("count"), Planets.Num(), static_cast<int32>(UE_ARRAY_COUNT(ExpectedRadii))))
		{
			return;
		}

		for (int32 Index = 0; Index < Planets.Num(); ++Index)
		{
			const FPlanetLayout& Planet = Planets[Index];
			const FString Id = FString::Printf(TEXT("planet-%d"), Index);
			TestEqual(*FString::Printf(TEXT("id %d"), Index), Planet.Id, Id);
			TestEqual(*FString::Printf(TEXT("orbit %d"), Index), Planet.OrbitRadius, ExpectedRadii[Index]);
			TestEqual(*FString::Printf(TEXT("visual %d"), Index), Planet.VisualRadius, 400.f);
			const float ExpectedCollision = Index == 1 ? static_cast<float>(1600.0 / 3.0) : 400.f;
			TestEqual(*FString::Printf(TEXT("collision %d"), Index), Planet.CollisionRadius, ExpectedCollision);
			const FLinearColor ExpectedColor = FLinearColor::FromSRGBColor(FColor::FromHex(ExpectedHex[Index]));
			TestTrue(
				*FString::Printf(TEXT("color %d"), Index),
				Planet.Color.Equals(ExpectedColor));
		}
	});

	It("separates orbits by the distinct gaps 1600 through 3200", [this]()
	{
		const float ExpectedGaps[] = {1600.f, 1800.f, 2000.f, 2200.f, 2400.f, 2600.f, 2800.f, 3000.f, 3200.f};
		const FSolarSystemGeneratorDefaults& GeneratorDefaults = CdoGeneratorDefaults();
		const TArray<FPlanetLayout> Planets = SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed);
		if (!TestEqual(TEXT("count"), Planets.Num(), 10))
		{
			return;
		}

		float PreviousGap = 0.f;
		for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(ExpectedGaps)); ++Index)
		{
			const float Gap = Planets[Index + 1].OrbitRadius - Planets[Index].OrbitRadius;
			TestEqual(*FString::Printf(TEXT("gap %d"), Index), Gap, ExpectedGaps[Index]);
			const float Clearance = Gap - 2.f * GeneratorDefaults.VisualRadius;
			TestTrue(
				*FString::Printf(TEXT("gap %d: gap - 2x radius = %.1f, need 800"), Index, Clearance),
				Clearance >= 800.f);
			if (Index > 0)
			{
				TestTrue(*FString::Printf(TEXT("gap %d distinct"), Index), Gap != PreviousGap);
			}
			PreviousGap = Gap;
		}
	});

	It("places each planet on its tilted orbit", [this]()
	{
		const TArray<FPlanetLayout> Planets = SolarSystemLayout::GenerateSolarSystemLayout(CdoGeneratorDefaults(), LayoutSeed);
		if (!TestEqual(TEXT("count"), Planets.Num(), 10))
		{
			return;
		}

		for (int32 Index = 0; Index < Planets.Num(); ++Index)
		{
			const FPlanetLayout& Planet = Planets[Index];
			const FString Label = FString::Printf(TEXT("planet-%d"), Index);
			ExpectNear(*FString::Printf(TEXT("%s |position|"), *Label), Planet.Position.Size(), Planet.OrbitRadius, PositionTolerance);

			const double Dot = FVector::DotProduct(Planet.Position, Planet.OrbitNormal);
			ExpectNear(*FString::Printf(TEXT("%s dot"), *Label), Dot, 0.0, DotTolerance);

			const FVector& Normal = Planet.OrbitNormal;
			const double SinTilt = FMath::Sqrt(FMath::Square(Normal.X) + FMath::Square(Normal.Y));
			ExpectNear(
				*FString::Printf(TEXT("%s |Z|"), *Label),
				FMath::Abs(Planet.Position.Z),
				Planet.OrbitRadius * SinTilt,
				PositionTolerance);
			ExpectNear(*FString::Printf(TEXT("%s |normal|"), *Label), Normal.Size(), 1.0, 1.0e-6);
		}
	});

	It("keeps collision spheres apart and inside the world boundary", [this]()
	{
		const FSolarSystemGeneratorDefaults& GeneratorDefaults = CdoGeneratorDefaults();
		const TArray<FPlanetLayout> Planets = SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed);
		if (!TestEqual(TEXT("count"), Planets.Num(), 10))
		{
			return;
		}

		for (int32 Index = 0; Index < Planets.Num(); ++Index)
		{
			const double OuterEdge = Planets[Index].Position.Size() + Planets[Index].CollisionRadius;
			TestTrue(
				*FString::Printf(TEXT("planet-%d collision outer edge %.1f"), Index, OuterEdge),
				OuterEdge <= GeneratorDefaults.WorldBoundary);
		}

		for (int32 A = 0; A < Planets.Num(); ++A)
		{
			for (int32 B = A + 1; B < Planets.Num(); ++B)
			{
				const double Distance = FVector::Distance(Planets[A].Position, Planets[B].Position);
				const double Limit = static_cast<double>(Planets[A].CollisionRadius) + static_cast<double>(Planets[B].CollisionRadius);
				TestTrue(
					*FString::Printf(TEXT("planet-%d vs planet-%d distance %.1f over %.1f"), A, B, Distance, Limit),
					Distance > Limit);
			}
		}
	});

	It("repeats for the same seed and moves when the seed changes", [this]()
	{
		const FSolarSystemGeneratorDefaults& GeneratorDefaults = CdoGeneratorDefaults();
		const TArray<FPlanetLayout> First = SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed);
		const TArray<FPlanetLayout> Second = SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed);
		if (!TestEqual(TEXT("count"), First.Num(), Second.Num()) || !TestEqual(TEXT("ten"), First.Num(), 10))
		{
			return;
		}

		for (int32 Index = 0; Index < First.Num(); ++Index)
		{
			TestTrue(*FString::Printf(TEXT("planet-%d stable"), Index), SameRecord(First[Index], Second[Index]));
		}

		const TArray<FPlanetLayout> Other = SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed + 1);
		if (!TestEqual(TEXT("other count"), Other.Num(), First.Num()))
		{
			return;
		}

		bool bPlacementDiffers = false;
		for (int32 Index = 0; Index < First.Num(); ++Index)
		{
			const bool bSamePlace = First[Index].Position.Equals(Other[Index].Position, 0.0)
				&& First[Index].OrbitNormal.Equals(Other[Index].OrbitNormal, 0.0);
			bPlacementDiffers |= !bSamePlace;
		}
		TestTrue(TEXT("seed 12346 changes node or tilt"), bPlacementDiffers);
	});

	It("keeps the layout finite when the outer radius is zero", [this]()
	{
		FSolarSystemGeneratorDefaults GeneratorDefaults = CdoGeneratorDefaults();
		GeneratorDefaults.OrbitRadii.Last() = 0.f;

		const TArray<FPlanetLayout> Planets =
			SolarSystemLayout::GenerateSolarSystemLayout(GeneratorDefaults, LayoutSeed);
		if (!TestEqual(TEXT("count"), Planets.Num(), CdoGeneratorDefaults().OrbitRadii.Num()))
		{
			return;
		}

		for (int32 Index = 0; Index < Planets.Num(); ++Index)
		{
			const FPlanetLayout& Planet = Planets[Index];
			TestFalse(*FString::Printf(TEXT("planet-%d position is not NaN"), Index), Planet.Position.ContainsNaN());
			TestTrue(*FString::Printf(TEXT("planet-%d angle is finite"), Index),
				FMath::IsFinite(Planet.OrbitAngleDegrees));
			TestTrue(*FString::Printf(TEXT("planet-%d normal X is finite"), Index),
				FMath::IsFinite(Planet.OrbitNormal.X));
			TestTrue(*FString::Printf(TEXT("planet-%d normal Y is finite"), Index),
				FMath::IsFinite(Planet.OrbitNormal.Y));
			TestTrue(*FString::Printf(TEXT("planet-%d normal Z is finite"), Index),
				FMath::IsFinite(Planet.OrbitNormal.Z));
		}
	});

	It("matches the prototype table for seed 12345", [this]()
	{
		// Prototype (X, Y, Z). UE position is (X, Z, Y) * 100.
		const FVector Source[] = {
			FVector(-23.158, 0.123, -6.299),
			FVector(8.389, -0.178, -39.110),
			FVector(-57.384, -0.859, -8.386),
			FVector(-73.243, -3.527, 26.590),
			FVector(98.869, -4.629, -14.266),
			FVector(31.620, 6.020, -119.749),
			FVector(70.107, -2.263, -132.589),
			FVector(-165.717, -38.972, -51.989),
			FVector(-191.211, 79.470, 19.670),
			FVector(39.594, 100.481, -214.327),
		};

		const TArray<FPlanetLayout> Planets = SolarSystemLayout::GenerateSolarSystemLayout(CdoGeneratorDefaults(), LayoutSeed);
		if (!TestEqual(TEXT("count"), Planets.Num(), static_cast<int32>(UE_ARRAY_COUNT(Source))))
		{
			return;
		}

		for (int32 Index = 0; Index < Planets.Num(); ++Index)
		{
			const FVector Expected = FVector(Source[Index].X, Source[Index].Z, Source[Index].Y) * 100.0;
			const FVector& Actual = Planets[Index].Position;
			ExpectNear(*FString::Printf(TEXT("planet-%d X"), Index), Actual.X, Expected.X, GoldenAxisTolerance);
			ExpectNear(*FString::Printf(TEXT("planet-%d Y"), Index), Actual.Y, Expected.Y, GoldenAxisTolerance);
			ExpectNear(*FString::Printf(TEXT("planet-%d Z"), Index), Actual.Z, Expected.Z, GoldenAxisTolerance);
		}
	});

	It("reads back the angle of a point on the orbit", [this]()
	{
		const FVector Point = SolarSystemLayout::OrbitPointAtAngle(
			FVector::ZeroVector, 5000.0, FVector::UpVector, 90.0);
		const float Angle = SolarSystemLayout::OrbitAngleAtPoint(
			FVector::ZeroVector, FVector::UpVector, Point);
		ExpectNear(TEXT("angle at point"), Angle, 90.0, AngleTolerance);
	});

	It("pins the orbit basis at the +Z plane", [this]()
	{
		// The basis picks Y as the zero-angle axis and X at 90 degrees; the ten orbit angles stored in
		// the level are only valid while this convention holds.
		const FVector AtZero = SolarSystemLayout::OrbitPointAtAngle(
			FVector::ZeroVector, 1000.0, FVector::UpVector, 0.0);
		const FVector AtNinety = SolarSystemLayout::OrbitPointAtAngle(
			FVector::ZeroVector, 1000.0, FVector::UpVector, 90.0);

		ExpectNear(TEXT("zero angle X"), AtZero.X, 0.0, PositionTolerance);
		ExpectNear(TEXT("zero angle Y"), AtZero.Y, -1000.0, PositionTolerance);
		ExpectNear(TEXT("zero angle Z"), AtZero.Z, 0.0, PositionTolerance);
		ExpectNear(TEXT("ninety angle X"), AtNinety.X, 1000.0, PositionTolerance);
		ExpectNear(TEXT("ninety angle Y"), AtNinety.Y, 0.0, PositionTolerance);
		ExpectNear(TEXT("ninety angle Z"), AtNinety.Z, 0.0, PositionTolerance);
	});

	It("falls back to the +Z plane for a zero normal", [this]()
	{
		const FVector Point = SolarSystemLayout::OrbitPointAtAngle(
			FVector::ZeroVector, 1000.0, FVector::ZeroVector, 0.0);

		ExpectNear(TEXT("fallback X"), Point.X, 0.0, PositionTolerance);
		ExpectNear(TEXT("fallback Y"), Point.Y, -1000.0, PositionTolerance);
		ExpectNear(TEXT("fallback Z"), Point.Z, 0.0, PositionTolerance);
	});
}

#endif
