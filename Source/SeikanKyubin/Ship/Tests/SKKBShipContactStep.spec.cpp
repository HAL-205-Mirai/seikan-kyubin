#if WITH_DEV_AUTOMATION_TESTS
#include "Ship/SKKBShipContactCallback.h"
#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FSKKBShipContactStepSpec, "SKKB.Ship.ContactStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBShipContactStepSpec)

void FSKKBShipContactStepSpec::Define()
{
	using namespace SKKBShipContact;
	const PlanetContactMath::FParams Params{.55, .92, 200, 1000, 1};
	It("SolveStep runs the bodies then the boundary in one step", [this, Params]()
	{
		FSnapshot S; S.Bodies.Add({1, FVector(14850, 0, 0), FVector::ZeroVector, 5000});
		FParticle P{}; P.R = P.Q = FQuat::Identity;
		P.X = FVector(19970, 0, 0); P.P = FVector(19940, 0, 0); P.V = FVector(-3600, 0, 0);
		WorldBoundaryMath::FBoundary B; B.Extent = 20000;
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 100}, B, 0, 1.0 / 120, P, M, C);
		TestEqual(TEXT("body resolve"), Result.Resolves.Num(), 1);
		TestTrue(TEXT("boundary modified"), Result.bBoundaryModified);
		TestTrue(TEXT("finite inside"), !P.P.ContainsNaN() && P.P.Size() <= 19900.0 + 1e-6);
	});
	It("SolveStep extrapolates a reused snapshot", [this, Params]()
	{
		FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector(3000, 0, 0), 100});
		for (int32 Step = 0; Step < 2; ++Step)
		{
			FParticle P{}; P.R = P.Q = FQuat::Identity; P.X = P.P = FVector(105 + 25 * Step, 0, 0);
			TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
			const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 10}, {}, Step / 120.0, 1.0 / 120, P, M, C);
			TestEqual(TEXT("contact"), Result.Contacts.Num(), 1);
			TestEqual(TEXT("resolve"), Result.Resolves.Num(), 1);
			if (Result.Contacts.Num() == 1) TestTrue(TEXT("start advances"), Result.Contacts[0].Point.Equals(FVector(100 + 25 * Step, 0, 0), 1e-6));
			if (Result.Resolves.Num() == 1) TestTrue(TEXT("body velocity"), Result.Resolves[0].BodyVelocity.Equals(FVector(3000, 0, 0), 1e-6));
		}
	});
	It("SolveStep caps the extrapolation at 0.1 s", [this, Params]()
	{
		FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector(3000, 0, 0), 100});
		FParticle P{}; P.R = P.Q = FQuat::Identity; P.X = P.P = FVector(405, 0, 0);
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 10}, {}, .2, 1.0 / 120, P, M, C);
		TestEqual(TEXT("contact"), Result.Contacts.Num(), 1);
		TestEqual(TEXT("resolve"), Result.Resolves.Num(), 1);
		if (Result.Contacts.Num() == 1) TestTrue(TEXT("held at cap"), Result.Contacts[0].Point.Equals(FVector(400, 0, 0), 1e-6));
		if (Result.Resolves.Num() == 1) TestTrue(TEXT("held velocity"), Result.Resolves[0].BodyVelocity.IsNearlyZero());
	});
	It("SolveStep extrapolates negative ages and a step across the cap", [this, Params]()
	{
		FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector(3000, 0, 0), 100});
		struct FCase { double Start, ShipX, PointX, Velocity; };
		for (const FCase& Row : {FCase{-.05, -45, -50, 3000}, FCase{.095, 390, 385, 1500}})
		{
			FParticle P{}; P.R = P.Q = FQuat::Identity; P.X = P.P = FVector(Row.ShipX, 0, 0);
			TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
			const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 10}, {}, Row.Start, .01, P, M, C);
			TestEqual(TEXT("contact count"), Result.Contacts.Num(), 1);
			TestEqual(TEXT("resolve count"), Result.Resolves.Num(), 1);
			if (Result.Contacts.Num() == 1) TestTrue(TEXT("start position"), Result.Contacts[0].Point.Equals(FVector(Row.PointX, 0, 0), 1e-6));
			if (Result.Resolves.Num() == 1) TestTrue(TEXT("end position via body velocity"), Result.Resolves[0].BodyVelocity.Equals(FVector(Row.Velocity, 0, 0), 1e-6));
		}
	});
	It("SolveStep leaves the ship at the carry velocity of a body that sweeps six times faster", [this, Params]()
	{
		// A clamped frame: the body sweeps at 3000 cm/s (that is where each step puts it) but really moves at 500 cm/s.
		const auto Step = [this, &Params](const TOptional<FVector>& Carry, FVector& OutShipV, FVector& OutShipP, FBodyResolveTrace& OutTrace)
		{
			FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector(-3000, 0, 0), 100, Carry});
			FParticle P{}; P.R = P.Q = FQuat::Identity; P.X = P.P = FVector(-120, 0, 0);
			TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
			const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 10}, {}, 0, .01, P, M, C);
			TestEqual(TEXT("one resolve"), Result.Resolves.Num(), 1);
			if (Result.Resolves.Num() == 1) OutTrace = Result.Resolves[0];
			OutShipV = P.V; OutShipP = P.P;
		};
		FVector V, P;
		FBodyResolveTrace Trace;
		Step(FVector(-500, 0, 0), V, P, Trace);
		TestTrue(TEXT("the ship is pushed out of the swept body"), P.Equals(FVector(-141, 0, 0), 1e-6));
		// The bounce is read against the sweep (3000 in, 1000 out), the speed kept is 1000 + the carry 500.
		TestTrue(TEXT("the ship's normal speed is the bounce plus the carry speed"), V.Equals(FVector(-1500, 0, 0), 1e-6));
		TestTrue(TEXT("the trace's body velocity is the sweep"), Trace.BodyVelocity.Equals(FVector(-3000, 0, 0), 1e-6));
		TestTrue(TEXT("the trace's carry velocity is the carry"), Trace.BodyCarryVelocity.Equals(FVector(-500, 0, 0), 1e-6));

		// Control: with no carry velocity in the sample the sweep is the carry, as it was before.
		Step(TOptional<FVector>(), V, P, Trace);
		TestTrue(TEXT("without a carry velocity the ship keeps the sweep velocity"), V.Equals(FVector(-4000, 0, 0), 1e-6));
		TestTrue(TEXT("and the trace's carry velocity is the sweep"), Trace.BodyCarryVelocity.Equals(FVector(-3000, 0, 0), 1e-6));
	});
	It("SolveStep keeps the ship's surface-parallel velocity against a body that sweeps six times faster", [this, Params]()
	{
		// The body moves along +X (sweep 3000 cm/s, carry 500 cm/s) and the ship at rest waits on its 45 degree shoulder, so
		// the contact normal is oblique to the carry velocity: the carry may set the velocity along the normal only.
		const FVector Shoulder = FVector(1, 1, 0).GetSafeNormal();
		const FVector Carry(500, 0, 0);
		FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector(3000, 0, 0), 100, Carry});
		FParticle P{}; P.R = P.Q = FQuat::Identity; P.X = P.P = Shoulder * 115;
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 10}, {}, 0, .01, P, M, C);
		if (!TestEqual(TEXT("one contact"), Result.Contacts.Num(), 1)) return;
		const FVector N = Result.Contacts[0].Normal;
		// The small body turns the normal a couple of degrees by the time it touches: about 45 degrees, not exactly.
		TestTrue(TEXT("the contact is oblique to the body's motion"), FMath::IsNearlyEqual(N.X, 0.7071, 0.05) && FMath::IsNearlyEqual(N.Y, 0.7071, 0.05));
		TestTrue(TEXT("a bounce"), Result.Contacts[0].bBounced);
		const auto Tangent = [&N](const FVector& X) { return X - FVector::DotProduct(X, N) * N; };
		const FVector Relative = P.V - Carry;
		TestEqual(TEXT("the velocity along the normal, relative to the carry, is the bounce"), FVector::DotProduct(Relative, N),
			FMath::Min(Params.Bounce * Result.Contacts[0].ApproachSpeedCmS, Params.MaxBounceSpeedCmS), 1e-6);
		TestTrue(TEXT("SlideKeep of the surface-parallel velocity, relative to the carry, is kept"),
			Tangent(Relative).Equals(Tangent(-Carry) * Params.SlideKeep, 1e-6));
	});
	It("SolveStep uses the start pose for the start of the sweep", [this, Params]()
	{
		FParticle P{}; P.R = FQuat::Identity; P.Q = FQuat(FVector::UpVector, PI / 2);
		P.X = FVector(-80, 0, 0); P.P = FVector(200, -100, 0); P.V = FVector(-1000, 0, 0);
		FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector::ZeroVector, 30});
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Result = SolveStep(Params, S, {FVector(100, 0, 0), 20}, {}, 0, .01, P, M, C);
		TestEqual(TEXT("one contact"), Result.Contacts.Num(), 1);
		if (Result.Contacts.Num() == 1)
		{
			TestTrue(TEXT("start normal"), Result.Contacts[0].Normal.Equals(FVector(1, 0, 0), 1e-6));
			TestTrue(TEXT("start point"), Result.Contacts[0].Point.Equals(FVector(30, 0, 0), 1e-6));
		}
	});
	It("SolveStep without a boundary runs only the bodies", [this, Params]()
	{
		FParticle P{}; P.R = P.Q = FQuat::Identity; P.X = FVector(120, 0, 0); P.P = FVector(100, 0, 0); P.V = FVector(-1000, 0, 0);
		FSnapshot S; S.Bodies.Add({1, FVector::ZeroVector, FVector::ZeroVector, 100});
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Result = SolveStep(Params, S, {FVector::ZeroVector, 10}, {}, 0, .01, P, M, C);
		TestTrue(TEXT("body wrote"), Result.bWrote && Result.Resolves.Num() == 1);
		TestFalse(TEXT("no boundary modification"), Result.bBoundaryModified);
		TestFalse(TEXT("no boundary contact"), Result.bBoundaryContact);
		TestTrue(TEXT("body position"), P.P.Equals(FVector(111, 0, 0), 1e-6));
	});
	It("SolveStep matches the boundary math alone when there are no bodies", [this, Params]()
	{
		FParticle P{}; P.R = P.Q = FQuat(FVector::UpVector, .3); P.X = P.P = FVector(20010, 0, 0);
		P.V = FVector(1000, 400, 0); P.W = FVector(0, 0, 2); P.CentreOfMass = FVector(3, 0, 0);
		const FShipSphere Sphere{FVector(10, 0, 0), 100}; WorldBoundaryMath::FBoundary B; B.Extent = 20000;
		FVector ExpectedP = P.P, ExpectedV = P.V;
		TestTrue(TEXT("boundary valid"), WorldBoundaryMath::ConstrainBody(B, Sphere.RadiusCm, Sphere.Offset, P.CentreOfMass, P.Q, P.W, ExpectedP, ExpectedV));
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Result = SolveStep(Params, {}, Sphere, B, 0, .01, P, M, C);
		TestTrue(TEXT("boundary modified"), Result.bBoundaryModified);
		TestTrue(TEXT("position matches exactly"), P.P == ExpectedP);
		TestTrue(TEXT("velocity matches exactly"), P.V == ExpectedV);
	});
	It("SolveStep reports a rearmed boundary contact at the pre-projection point", [this, Params]()
	{
		WorldBoundaryMath::FBoundary B; B.Shape = EWorldBoundaryShape::Box; B.Extent = 20000;
		const FShipSphere Sphere{FVector::ZeroVector, 100};
		FParticle P{}; P.R = P.Q = FQuat::Identity;
		TMap<uint32, PlanetContactMath::FBodyMemory> M; WorldBoundaryMath::FContactState C;
		const auto Inside = SolveStep(Params, {}, Sphere, B, 0, .01, P, M, C);
		TestFalse(TEXT("inside is not contact"), Inside.bBoundaryContact);
		TestTrue(TEXT("inside arms boundary"), C.bArmed);
		P.X = P.P = FVector(21000, 20000, 0);
		WorldBoundaryMath::FContactState ExpectedState = C;
		FVector ExpectedPoint;
		TestTrue(TEXT("pre-projection sample contacts"), ExpectedState.Sample(B, Sphere.RadiusCm, P.P, ExpectedPoint));
		const auto Hit = SolveStep(Params, {}, Sphere, B, .01, .01, P, M, C);
		TestTrue(TEXT("boundary contact"), Hit.bBoundaryContact);
		TestTrue(TEXT("pre-projection point"), Hit.BoundaryPoint.Equals(ExpectedPoint, 1e-6));
		TestTrue(TEXT("corner point"), ExpectedPoint.Equals(FVector(20000, 20000, 0), 1e-6));
	});
	It("SolveStep never writes angular velocity", [this]()
	{
		SKKBShipContact::FParticle Particle{};
		Particle.X = FVector(10160, 0, 0);
		Particle.P = FVector(10140, 0, 0);
		Particle.V = FVector(-10000, 0, 0);
		Particle.W = FVector(0, 0, 1);
		Particle.R = FQuat::Identity; Particle.Q = FQuat(FVector::UpVector, PI / 2);
		Particle.P.Y = -10;
		const FQuat R = Particle.R, Q = Particle.Q;
		SKKBShipContact::FSnapshot Snapshot;
		Snapshot.Bodies.Add({7, FVector::ZeroVector, FVector::ZeroVector, 10000});
		SKKBShipContact::FShipSphere Sphere{FVector(10, 0, 0), 150};
		TMap<uint32, PlanetContactMath::FBodyMemory> Memories;
		WorldBoundaryMath::FContactState Contact;
		auto Result = SKKBShipContact::SolveStep({.55, .92, 200, 1000, 1}, Snapshot, Sphere, {}, 0, 1.0 / 120, Particle, Memories, Contact);
		TestEqual(TEXT("one contact"), Result.Contacts.Num(), 1);
		if (Result.Contacts.Num() == 1) TestTrue(TEXT("bounced"), Result.Contacts[0].bBounced);
		TestTrue(TEXT("angular velocity unchanged"), Particle.W == FVector(0, 0, 1));
		TestTrue(TEXT("rotations unchanged"), Particle.R == R && Particle.Q == Q);
	});
}
#endif
