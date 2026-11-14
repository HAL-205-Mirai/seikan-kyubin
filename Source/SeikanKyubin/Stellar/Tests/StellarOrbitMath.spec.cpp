#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"

BEGIN_DEFINE_SPEC(FStellarOrbitMathSpec, "SKKB.Stellar.OrbitMath",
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

	It("advances the orbital phase by speed and wraps it into one turn", [this]()
	{
		TestEqual(TEXT("advance"), StellarOrbitMath::PhaseAt(10, 30, 2), 70.0);
		TestEqual(TEXT("wrap forward"), StellarOrbitMath::PhaseAt(350, 30, 1), 20.0);
		TestEqual(TEXT("wrap backward"), StellarOrbitMath::PhaseAt(10, -30, 1), 340.0);
	});

	It("spins around the normalized axis, falling back to up for a zero axis", [this]()
	{
		TestTrue(TEXT("quarter turn"), StellarOrbitMath::SpinAt(FVector(0, 0, 5), 90, 1)
			.RotateVector(FVector::ForwardVector).Equals(FVector::RightVector, 0.0001));
		TestTrue(TEXT("zero axis"), StellarOrbitMath::SpinAt(FVector::ZeroVector, 90, 1)
			.RotateVector(FVector::ForwardVector).Equals(FVector::RightVector, 0.0001));
	});

	It("sways around the normalized axis on a sine of the period", [this]()
	{
		const FVector Axis(0, 0, 5);
		const auto Expected = [](double AngleDeg) { return FQuat(FVector::UpVector, FMath::DegreesToRadians(AngleDeg)); };
		TestTrue(TEXT("quarter period"), StellarOrbitMath::SwayAt(Axis, 20, 10, 2.5).Equals(Expected(20), 0.0001));
		TestTrue(TEXT("half period"), StellarOrbitMath::SwayAt(Axis, 20, 10, 5).Equals(FQuat::Identity, 0.0001));
		TestTrue(TEXT("three quarters"), StellarOrbitMath::SwayAt(Axis, 20, 10, 7.5).Equals(Expected(-20), 0.0001));
		TestTrue(TEXT("no period"), StellarOrbitMath::SwayAt(Axis, 20, 0, 2.5).Equals(FQuat::Identity, 0.0001));
	});

	It("revolves a point around the local up axis", [this]()
	{
		TestTrue(TEXT("quarter turn"), StellarOrbitMath::RevolveAroundUp(FVector(4000, 0, 300), 90, 1).Equals(FVector(0, 4000, 300), 0.01));
		TestTrue(TEXT("backwards"), StellarOrbitMath::RevolveAroundUp(FVector(4000, 0, 300), -90, 1).Equals(FVector(0, -4000, 300), 0.01));
	});
}

#endif
