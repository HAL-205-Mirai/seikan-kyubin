#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "World/WorldBoundaryMath.h"

BEGIN_DEFINE_SPEC(FWorldBoundaryMathSpec, "SeikanKyubin.World.WorldBoundaryMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	WorldBoundaryMath::FBoundary Spheroid;
	static constexpr double Radius = 30.0;
END_DEFINE_SPEC(FWorldBoundaryMathSpec)

void FWorldBoundaryMathSpec::Define()
{
	BeforeEach([this]()
	{
		Spheroid.Shape = EWorldBoundaryShape::Spheroid;
		Spheroid.Centre = FVector(100.0, 200.0, 300.0);
		Spheroid.Rotation = FQuat::Identity;
		Spheroid.Extent = 3000.0;
		Spheroid.Height = 1000.0;
	});

	It("leaves a body inside the spheroid where it is", [this]()
	{
		FVector Centre = Spheroid.Centre + FVector(2000.0, 0.0, 500.0);
		const FVector Start = Centre;
		FVector Velocity(100.0, 0.0, 100.0);
		TestTrue(TEXT("valid"), WorldBoundaryMath::Constrain(Spheroid, Radius, Centre, Velocity));
		TestEqual(TEXT("centre"), Centre, Start);
		TestEqual(TEXT("velocity"), Velocity, FVector(100.0, 0.0, 100.0));
	});

	It("pushes a body above the spheroid back under its flattened top and stops it climbing", [this]()
	{
		FVector Centre = Spheroid.Centre + FVector(0.0, 0.0, 1500.0);
		FVector Velocity(50.0, 0.0, 500.0);
		WorldBoundaryMath::Constrain(Spheroid, Radius, Centre, Velocity);
		TestEqual(TEXT("height"), Centre.Z - Spheroid.Centre.Z, (Spheroid.Extent - Radius) * Spheroid.Height / Spheroid.Extent, 1e-6);
		TestEqual(TEXT("no vertical speed"), Velocity.Z, 0.0, 1e-6);
		TestEqual(TEXT("keeps sliding"), Velocity.X, 50.0, 1e-6);
	});

	It("pushes a body past the equator back to the full extent", [this]()
	{
		FVector Centre = Spheroid.Centre + FVector(4000.0, 0.0, 0.0);
		FVector Velocity(500.0, 0.0, 200.0);
		WorldBoundaryMath::Constrain(Spheroid, Radius, Centre, Velocity);
		TestEqual(TEXT("equator"), Centre.X - Spheroid.Centre.X, Spheroid.Extent - Radius, 1e-6);
		TestEqual(TEXT("no outward speed"), Velocity.X, 0.0, 1e-6);
		TestEqual(TEXT("keeps sliding"), Velocity.Z, 200.0, 1e-6);
	});

	It("stops the outward part of a hit on the flattened shoulder and keeps the slide", [this]()
	{
		const double Squash = Spheroid.Extent / Spheroid.Height;
		const double SphereDistance = Spheroid.Extent - Radius + 100.0;
		const double Diagonal = UE_INV_SQRT_2;
		FVector Centre = Spheroid.Centre + FVector(Diagonal * SphereDistance, 0.0, Diagonal * SphereDistance / Squash);
		const FVector Outward = FVector(1.0, 0.0, Squash).GetSafeNormal();
		const FVector Along = FVector(-Squash, 0.0, 1.0).GetSafeNormal();
		const FVector Slide = Along * 200.0 + FVector(0.0, 80.0, 0.0);
		FVector Velocity = Outward * 500.0 + Slide;
		TestTrue(TEXT("valid"), WorldBoundaryMath::Constrain(Spheroid, Radius, Centre, Velocity));
		TestTrue(TEXT("velocity"), Velocity.Equals(Slide, 1e-6));
	});

	It("refuses a body taller than the spheroid", [this]()
	{
		FVector Centre = Spheroid.Centre;
		FVector Velocity = FVector::ZeroVector;
		TestFalse(TEXT("invalid"), WorldBoundaryMath::Constrain(Spheroid, Spheroid.Height, Centre, Velocity));
	});
}

#endif
