#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "World/WorldBoundaryMath.h"
#include <limits>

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

	It("constrains along a rotated spheroid's own axes", [this]()
	{
		Spheroid.Rotation = FRotator(30.0, 40.0, 50.0).Quaternion();
		const FVector Pole = Spheroid.Rotation.RotateVector(FVector::UpVector);
		const FVector Side = Spheroid.Rotation.RotateVector(FVector::ForwardVector);
		FVector Centre = Spheroid.Centre + Pole * 1500.0;
		FVector Velocity = Pole * 500.0 + Side * 50.0;
		TestTrue(TEXT("valid"), WorldBoundaryMath::Constrain(Spheroid, Radius, Centre, Velocity));
		const double PoleLimit = (Spheroid.Extent - Radius) * Spheroid.Height / Spheroid.Extent;
		TestTrue(TEXT("under the rotated top"), Centre.Equals(Spheroid.Centre + Pole * PoleLimit, 1e-6));
		TestTrue(TEXT("keeps sliding"), Velocity.Equals(Side * 50.0, 1e-6));
	});

	It("emits a contact on a rotated spheroid's own surface", [this]()
	{
		Spheroid.Rotation = FRotator(30.0, 40.0, 50.0).Quaternion();
		const FVector Pole = Spheroid.Rotation.RotateVector(FVector::UpVector);
		WorldBoundaryMath::FContactState Contact;
		FVector Point;
		TestFalse(TEXT("inside arms contact"), Contact.Sample(Spheroid, Radius, Spheroid.Centre, Point));
		TestFalse(TEXT("inside the top"), Contact.Sample(Spheroid, Radius, Spheroid.Centre + Pole * 900.0, Point));
		TestTrue(TEXT("contact at the top"), Contact.Sample(Spheroid, Radius, Spheroid.Centre + Pole * 995.0, Point));
		TestTrue(TEXT("surface point"), Point.Equals(Spheroid.Centre + Pole * Spheroid.Height, 1e-6));
	});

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

		Boundary.Shape = EWorldBoundaryShape::Box;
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
		Boundary.Shape = EWorldBoundaryShape::Box;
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

		Boundary.Shape = EWorldBoundaryShape::Box;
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
}

#endif
