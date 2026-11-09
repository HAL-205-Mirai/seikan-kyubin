#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

BEGIN_DEFINE_SPEC(FStellarOrbitMathSpec, "SeikanKyubin.Stellar.OrbitMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
END_DEFINE_SPEC(FStellarOrbitMathSpec)

void FStellarOrbitMathSpec::Define()
{
	It("places circle cardinal phases on the positive X and Y axes", [this]()
	{
		TestTrue(TEXT("zero"), StellarOrbitMath::LocalPointAtPhase(1000, 1000, 0).Equals(FVector(1000, 0, 0), 0.01));
		TestTrue(TEXT("ninety"), StellarOrbitMath::LocalPointAtPhase(1000, 1000, 90).Equals(FVector(0, 1000, 0), 0.01));
		TestTrue(TEXT("full turn"), StellarOrbitMath::LocalPointAtPhase(1000, 1000, 360).Equals(FVector(1000, 0, 0), 0.01));
	});

	It("uses each ellipse axis and closes in both phase directions", [this]()
	{
		TestTrue(TEXT("zero"), StellarOrbitMath::LocalPointAtPhase(2000, 1000, 0).Equals(FVector(2000, 0, 0), 0.01));
		TestTrue(TEXT("ninety"), StellarOrbitMath::LocalPointAtPhase(2000, 1000, 90).Equals(FVector(0, 1000, 0), 0.01));
		TestTrue(TEXT("opposite"), StellarOrbitMath::LocalPointAtPhase(2000, 1000, 180).Equals(FVector(-2000, 0, 0), 0.01));
		TestTrue(TEXT("negative phase"), StellarOrbitMath::LocalPointAtPhase(2000, 1000, -90).Equals(FVector(0, -1000, 0), 0.01));
	});

	It("ignores the authored minor axis only for circles", [this]()
	{
		FOrbitDefinition Orbit;
		Orbit.SemiMajorAxis = 2000.f;
		Orbit.SemiMinorAxis = 1000.f;
		TestEqual(TEXT("circle"), StellarOrbitMath::SemiMinorAxisOf(Orbit), 2000.f);
		Orbit.Shape = EStellarOrbitShape::Ellipse;
		TestEqual(TEXT("ellipse"), StellarOrbitMath::SemiMinorAxisOf(Orbit), 1000.f);
	});

	It("rotates the local plane and translates its center", [this]()
	{
		FOrbitDefinition Orbit;
		Orbit.PlaneOrientation = FRotator(90, 0, 0);
		Orbit.CenterOffset = FVector(100, 0, 0);
		const FTransform Local = StellarOrbitMath::OrbitLocalTransform(Orbit);
		TestTrue(TEXT("pitched X becomes positive Z"),
			Local.TransformPosition(StellarOrbitMath::LocalPointAtPhase(1000, 1000, 0)).Equals(FVector(100, 0, 1000), 0.01));
		TestTrue(TEXT("center"), Local.TransformPosition(FVector::ZeroVector).Equals(FVector(100, 0, 0), 0.01));
		TestEqual(TEXT("unit scale"), Local.GetScale3D(), FVector::OneVector);
	});

	It("composes the plane and offset before the system rotation and translation", [this]()
	{
		FOrbitDefinition Orbit;
		Orbit.CenterOffset = FVector(100, 0, 0);
		const FTransform System(FRotator(0, 90, 0), FVector(500, 200, 300));
		const FTransform World = StellarOrbitMath::OrbitLocalTransform(Orbit) * System;
		TestTrue(TEXT("world point"), World.TransformPosition(StellarOrbitMath::LocalPointAtPhase(1000, 1000, 0))
			.Equals(FVector(500, 1300, 300), 0.01));
	});
}

#endif
