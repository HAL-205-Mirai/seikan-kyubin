#if WITH_DEV_AUTOMATION_TESTS
#include "World/PlanetContactMath.h"
#include "Misc/AutomationTest.h"
#include <limits>

BEGIN_DEFINE_SPEC(FPlanetContactMathSpec, "SKKB.World.PlanetContactMath",
				  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FPlanetContactMathSpec)

void FPlanetContactMathSpec::Define()
{
	using namespace PlanetContactMath;
	It("traces each resolve without changing the result", [this]()
	{
		FParams P{.55, .92, 200, 1000, 1};
		FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 0, 0), 150};
		FShipStep Plain = S;
		TMap<uint32, FBodyMemory> M, PlainM;
		TArray<FContact> C, PlainC;
		TArray<FResolveTrace> Trace;
		TestTrue(TEXT("traced solve"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C, &Trace));
		TestTrue(TEXT("plain solve"), SolveStep(P, MakeArrayView(&B, 1), Plain, 1.0 / 120, PlainM, PlainC));
		TestEqual(TEXT("trace count"), Trace.Num(), 1);
		if (Trace.Num() == 1)
		{
			TestTrue(TEXT("before"), Trace[0].SphereVelocityBefore.Equals(FVector(-10000, 0, 0)));
			TestTrue(TEXT("after"), Trace[0].SphereVelocityAfter.Equals(FVector(1000, 0, 0)));
			TestTrue(TEXT("normal"), Trace[0].Normal.Equals(FVector(1, 0, 0)));
			TestEqual(TEXT("gap"), Trace[0].GapAfter, SkinCm);
			TestTrue(TEXT("bounced"), Trace[0].bBounced);
		}
		TestTrue(TEXT("same end"), S.EndCentre == Plain.EndCentre);
		TestTrue(TEXT("same velocity"), S.VelocityCmS == Plain.VelocityCmS);
		TestEqual(TEXT("same contact count"), C.Num(), PlainC.Num());
		TestEqual(TEXT("same memory count"), M.Num(), PlainM.Num());
		if (M.Contains(7) && PlainM.Contains(7))
		{
			TestEqual(TEXT("same armed"), M[7].bArmed, PlainM[7].bArmed);
			TestEqual(TEXT("same cooldown"), M[7].SecondsSinceBounce, PlainM[7].SecondsSinceBounce);
			TestTrue(TEXT("same last normal"), M[7].LastNormal == PlainM[7].LastNormal);
		}
		if (C.Num() == 1 && PlainC.Num() == 1)
		{
			TestEqual(TEXT("same token"), C[0].Token, PlainC[0].Token);
			TestTrue(TEXT("same point"), C[0].Point == PlainC[0].Point);
			TestTrue(TEXT("same normal"), C[0].Normal == PlainC[0].Normal);
			TestEqual(TEXT("same approach"), C[0].ApproachSpeedCmS, PlainC[0].ApproachSpeedCmS);
			TestEqual(TEXT("same new impact"), C[0].bNewImpact, PlainC[0].bNewImpact);
			TestEqual(TEXT("same bounce"), C[0].bBounced, PlainC[0].bBounced);
			TestTrue(TEXT("same normal delta"), C[0].NormalDeltaVelocityCmS == PlainC[0].NormalDeltaVelocityCmS);
		}
		FBodyStep Bodies[] = {{1, FVector::ZeroVector, FVector::ZeroVector, 90},
			{3, FVector(150, 0, 0), FVector(150, 0, 0), 90},
			{2, FVector(-50, 0, 0), FVector(-50, 0, 0), 90}};
		S = {FVector(100, 0, 0), FVector(100, 0, 0), FVector::ZeroVector, 20};
		Plain = S; M.Reset(); PlainM.Reset();
		TestTrue(TEXT("multiple bodies"), SolveStep(P, MakeArrayView(Bodies, 3), S, .1, M, C, &Trace));
		TestTrue(TEXT("multiple bodies without trace"), SolveStep(P, MakeArrayView(Bodies, 3), Plain, .1, PlainM, PlainC));
		TestEqual(TEXT("three resolves"), Trace.Num(), 3);
		if (Trace.Num() == 3)
		{
			TestEqual(TEXT("first token"), Trace[0].Token, 1u);
			TestEqual(TEXT("second token"), Trace[1].Token, 3u);
			TestEqual(TEXT("third token"), Trace[2].Token, 2u);
		}
		TestTrue(TEXT("same multi end"), S.EndCentre == Plain.EndCentre);
		TestTrue(TEXT("same multi velocity"), S.VelocityCmS == Plain.VelocityCmS);
		TestEqual(TEXT("same multi memory count"), M.Num(), PlainM.Num());
		for (const auto& Pair : M)
		{
			const auto* Other = PlainM.Find(Pair.Key);
			TestNotNull(TEXT("same memory key"), Other);
			if (Other)
			{
				TestEqual(TEXT("same armed"), Pair.Value.bArmed, Other->bArmed);
				TestEqual(TEXT("same cooldown"), Pair.Value.SecondsSinceBounce, Other->SecondsSinceBounce);
				TestTrue(TEXT("same last normal"), Pair.Value.LastNormal == Other->LastNormal);
			}
		}
		TestEqual(TEXT("same multi contact count"), C.Num(), PlainC.Num());
		for (int32 Index = 0; Index < FMath::Min(C.Num(), PlainC.Num()); ++Index)
		{
			const auto& A = C[Index]; const auto& BContact = PlainC[Index];
			TestEqual(TEXT("same token"), A.Token, BContact.Token);
			TestTrue(TEXT("same point"), A.Point == BContact.Point);
			TestTrue(TEXT("same normal"), A.Normal == BContact.Normal);
			TestEqual(TEXT("same approach"), A.ApproachSpeedCmS, BContact.ApproachSpeedCmS);
			TestEqual(TEXT("same impact"), A.bNewImpact, BContact.bNewImpact);
			TestEqual(TEXT("same bounced"), A.bBounced, BContact.bBounced);
			TestTrue(TEXT("same delta"), A.NormalDeltaVelocityCmS == BContact.NormalDeltaVelocityCmS);
		}
		const int32 CountBeforeInvalid = Trace.Num();
		TestFalse(TEXT("invalid solve"), SolveStep(P, MakeArrayView(Bodies, 3), S, -1, M, C, &Trace));
		TestEqual(TEXT("invalid leaves trace"), Trace.Num(), CountBeforeInvalid);
	});
	struct FCase
	{
		const char* Name;
		FVector In;
		FVector Out;
		bool Bounce;
	};
	const FCase Cases[] = {
		{"bounces a 100 m/s head-on hit at the cap", {-10000, 0, 0}, {1000, 0, 0}, true},
		{"bounces a 45 degree 100 m/s hit at the cap and keeps 92% along the surface",
		 {-7071.07, 7071.07, 0},
		 {1000, 6505.38, 0},
		 true},
		{"bounces an 80 degree 100 m/s graze under the cap", {-1736.48, 9848.08, 0}, {955.06, 9060.23, 0}, true},
		{"bounces a 5 m/s head-on hit at 0.55", {-500, 0, 0}, {275, 0, 0}, true},
		{"bounces a 45 degree 5 m/s hit", {-353.55, 353.55, 0}, {194.45, 325.27, 0}, true},
		{"slides an 80 degree 5 m/s graze, below the bounce speed", {-86.82, 492.40, 0}, {0, 492.40, 0}, false}};
	for (const FCase& Row : Cases)
	{
		It(Row.Name,
		   [this, Row]()
		   {
			   FParams P{0.55, 0.92, 200, 1000, 1};
			   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
			   const double Dt = 1.0 / 120.0;
			   const FVector Hit(10150, 0, 0);
			   FShipStep S{Hit - Row.In * Dt / 2, Hit + Row.In * Dt / 2, Row.In, 150};
			   TMap<uint32, PlanetContactMath::FBodyMemory> M;
			   TArray<FContact> C;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, Dt, M, C));
			   TestTrue(TEXT("velocity"), S.VelocityCmS.Equals(Row.Out, 0.1));
			   TestEqual(TEXT("end radius"), S.EndCentre.Size(), 10151.0, 1e-6);
			   TestEqual(TEXT("contact count"), C.Num(), 1);
			   if (C.Num() == 1)
			   {
				   TestEqual(TEXT("token"), C[0].Token, 7u);
				   TestTrue(TEXT("normal"), C[0].Normal.Equals(FVector(1, 0, 0), 1e-6));
				   TestTrue(TEXT("point"), C[0].Point.Equals(FVector(10000, 0, 0), 1e-6));
				   TestTrue(TEXT("new"), C[0].bNewImpact);
				   TestEqual(TEXT("bounced"), C[0].bBounced, Row.Bounce);
				   if (Row.In.Equals(FVector(-10000, 0, 0), 0))
				   {
					   TestEqual(TEXT("approach"), C[0].ApproachSpeedCmS, 10000.0);
					   TestTrue(TEXT("normal delta"), C[0].NormalDeltaVelocityCmS.Equals(FVector(11000, 0, 0), 1e-6));
				   }
			   }
		   });
	}
	const auto Hit = [this](FParams& P, FBodyStep& B, FShipStep& S, TMap<uint32, FBodyMemory>& M, TArray<FContact>& C)
	{ TestTrue(TEXT("initial hit valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C)); };
	It("does not bounce again while still touching",
	   [this, Hit]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 0, 0), 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   Hit(P, B, S, M, C);
		   S.StartCentre = S.EndCentre;
		   S.EndCentre = FVector(10149, 0, 0);
		   S.VelocityCmS = FVector(-10000, 0, 0);
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestTrue(TEXT("second slide"), S.VelocityCmS.IsNearlyZero());
		   TestEqual(TEXT("contact count"), C.Num(), 1);
		   if (C.Num() == 1)
			   TestFalse(TEXT("not new"), C[0].bNewImpact);
	   });
	It("re-arms only past the 2 cm gap",
	   [this, Hit]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 0, 0), 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   Hit(P, B, S, M, C);
		   for (double Gap : {1.5, 2.0, 2.5})
		   {
			   S.StartCentre = S.EndCentre = FVector(10150 + Gap, 0, 0);
			   S.VelocityCmS = FVector::ZeroVector;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
			   const auto* Memory = M.Find(7);
			   TestNotNull(TEXT("memory"), Memory);
			   if (Memory)
				   TestEqual(TEXT("armed"), Memory->bArmed, Gap > 2);
		   }
	   });
	It("reports a continuing touch inside the re-arm gap",
	   [this, Hit]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 0, 0), 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   Hit(P, B, S, M, C);
		   S.StartCentre = FVector(10151.2, 0, 0);
		   S.EndCentre = S.StartCentre + FVector(0, 10.0 / 120, 0);
		   S.VelocityCmS = FVector(0, 10, 0);
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestTrue(TEXT("velocity unchanged"), S.VelocityCmS.Equals(FVector(0, 10, 0), 0));
		   TestEqual(TEXT("contact count"), C.Num(), 1);
		   if (C.Num() == 1)
		   {
			   const FVector N = S.EndCentre.GetSafeNormal();
			   TestFalse(TEXT("not new"), C[0].bNewImpact);
			   TestFalse(TEXT("not bounced"), C[0].bBounced);
			   TestEqual(TEXT("approach"), C[0].ApproachSpeedCmS, 0.0);
			   TestTrue(TEXT("normal"), C[0].Normal.Equals(N, 1e-9));
			   TestTrue(TEXT("point"), C[0].Point.Equals(N * 10000, 1e-6));
			   TestTrue(TEXT("zero delta"), C[0].NormalDeltaVelocityCmS.IsZero());
		   }
	   });
	It("carries the ship off a planet that runs into it",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector(-25, 0, 0), 10000};
		   FShipStep S{FVector(-10155, 0, 0), FVector(-10155, 0, 0), FVector::ZeroVector, 150};
		   TMap<uint32, PlanetContactMath::FBodyMemory> M;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestEqual(TEXT("contact"), C.Num(), 1);
		   if (C.Num())
		   {
			   TestTrue(TEXT("normal"), C[0].Normal.Equals(FVector(-1, 0, 0), 1e-6));
			   TestTrue(TEXT("point"), C[0].Point.Equals(FVector(-10005, 0, 0), 1e-6));
		   }
		   TestTrue(TEXT("velocity"), S.VelocityCmS.Equals(FVector(-4000, 0, 0), 1e-6));
	   });
	It("keeps the ship at the carry velocity of a body that sweeps faster than it moves",
	   [this]()
	   {
		   // A clamped frame: the body sweeps 25 cm in the 1/120 s step (3000 cm/s) but really moves at 500 cm/s.
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector(-25, 0, 0), 10000, FVector(-500, 0, 0)};
		   FShipStep S{FVector(-10155, 0, 0), FVector(-10155, 0, 0), FVector::ZeroVector, 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   TArray<FResolveTrace> Trace;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C, &Trace));
		   TestTrue(TEXT("pushed out of the swept body"), S.EndCentre.Equals(FVector(-10176, 0, 0), 1e-6));
		   TestEqual(TEXT("contact"), C.Num(), 1);
		   if (C.Num() == 1)
		   {
			   // The approach and the bounce decision use the sweep: 3000 cm/s in, min(0.55 x 3000, 1000) = 1000 out.
			   TestEqual(TEXT("approach is read against the sweep velocity"), C[0].ApproachSpeedCmS, 3000.0, 1e-6);
			   TestTrue(TEXT("bounced"), C[0].bBounced);
		   }
		   // What the ship keeps is the bounce plus the body's real speed: 1000 + 500 along the normal, not 1000 + 3000.
		   TestTrue(TEXT("the ship's normal speed is the bounce plus the carry speed"), S.VelocityCmS.Equals(FVector(-1500, 0, 0), 1e-6));
		   TestEqual(TEXT("one trace"), Trace.Num(), 1);
		   if (Trace.Num() == 1)
		   {
			   TestTrue(TEXT("the trace keeps the sweep velocity"), Trace[0].BodyVelocity.Equals(FVector(-3000, 0, 0), 1e-6));
			   TestTrue(TEXT("and the carry velocity"), Trace[0].BodyCarryVelocity.Equals(FVector(-500, 0, 0), 1e-6));
		   }

		   // A slide gets the carry velocity too: a 720 cm/s sweep, below the 1000 cm/s bounce speed, 120 cm/s carried.
		   FParams Slow{.55, .92, 1000, 1000, 1};
		   FBodyStep Moving{7, FVector::ZeroVector, FVector(-6, 0, 0), 10000, FVector(-120, 0, 0)};
		   FShipStep Resting{FVector(-10155, 0, 0), FVector(-10155, 0, 0), FVector::ZeroVector, 150};
		   TMap<uint32, FBodyMemory> M2;
		   TArray<FContact> C2;
		   TestTrue(TEXT("valid slide"), SolveStep(Slow, MakeArrayView(&Moving, 1), Resting, 1.0 / 120, M2, C2));
		   TestEqual(TEXT("slide contact"), C2.Num(), 1);
		   if (C2.Num() == 1)
		   {
			   TestFalse(TEXT("a slide"), C2[0].bBounced);
		   }
		   TestTrue(TEXT("the slide leaves the ship at the carry velocity"), Resting.VelocityCmS.Equals(FVector(-120, 0, 0), 1e-6));
	   });
	It("defaults the carry velocity to the sweep velocity",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep Unset{7, FVector::ZeroVector, FVector(-25, 0, 0), 10000};
		   FBodyStep Same{7, FVector::ZeroVector, FVector(-25, 0, 0), 10000, FVector(-3000, 0, 0)};
		   FVector Velocities[2];
		   TArray<FResolveTrace> Traces[2];
		   FBodyStep* Bodies[2] = {&Unset, &Same};
		   for (int32 I = 0; I < 2; ++I)
		   {
			   FShipStep S{FVector(-10155, 0, 0), FVector(-10155, 0, 0), FVector::ZeroVector, 150};
			   TMap<uint32, FBodyMemory> M;
			   TArray<FContact> C;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(Bodies[I], 1), S, 1.0 / 120, M, C, &Traces[I]));
			   Velocities[I] = S.VelocityCmS;
		   }
		   TestTrue(TEXT("the unset carry velocity gives the same result as the sweep velocity set explicitly"), Velocities[0] == Velocities[1]);
		   TestTrue(TEXT("and it is the old result"), Velocities[0].Equals(FVector(-4000, 0, 0), 1e-6));
		   if (Traces[0].Num() == 1)
		   {
			   TestTrue(TEXT("the trace reports the sweep velocity as the carry velocity"),
					   Traces[0][0].BodyCarryVelocity == Traces[0][0].BodyVelocity);
		   }
	   });
	It("carries the ship only along the contact normal when the body sweeps faster than it moves",
	   [this]()
	   {
		   // The body moves along +X: it sweeps 25 cm in the 1/120 s step (3000 cm/s) but really moves at 500 cm/s. The ship
		   // waits on its 45 degree shoulder, so the contact normal is not along the body's motion and the carry velocity has
		   // a surface-parallel part. That part must not reach the ship: only the normal velocity is the carry's.
		   const double Dt = 1.0 / 120;
		   const FVector Shoulder = FVector(1, 1, 0).GetSafeNormal();
		   const FVector Start = Shoulder * 10155, Velocity(-200, 300, 0), Carry(500, 0, 0);
		   struct FRow
		   {
			   const char* Name;
			   double MinBounceSpeedCmS;
			   bool bBounce;
		   };
		   for (const FRow& Row : {FRow{"slide", 3000, false}, FRow{"bounce", 200, true}})
		   {
			   FParams P{.55, .92, Row.MinBounceSpeedCmS, 1000, 1};
			   FBodyStep B{7, FVector::ZeroVector, FVector(25, 0, 0), 10000, Carry};
			   FShipStep S{Start, Start + Velocity * Dt, Velocity, 150};
			   TMap<uint32, FBodyMemory> M;
			   TArray<FContact> C;
			   TestTrue(*FString::Printf(TEXT("%s: valid"), ANSI_TO_TCHAR(Row.Name)), SolveStep(P, MakeArrayView(&B, 1), S, Dt, M, C));
			   if (!TestEqual(*FString::Printf(TEXT("%s: contact"), ANSI_TO_TCHAR(Row.Name)), C.Num(), 1))
				   continue;
			   const FVector N = C[0].Normal;
			   TestTrue(*FString::Printf(TEXT("%s: the contact is oblique to the body's motion (normal %s)"), ANSI_TO_TCHAR(Row.Name), *N.ToString()),
						FMath::IsNearlyEqual(N.X, 0.7071, 0.01) && FMath::IsNearlyEqual(N.Y, 0.7071, 0.01));
			   TestEqual(*FString::Printf(TEXT("%s: bounced"), ANSI_TO_TCHAR(Row.Name)), C[0].bBounced, Row.bBounce);
			   const auto Tangent = [&N](const FVector& X) { return X - FVector::DotProduct(X, N) * N; };
			   const FVector Before = Velocity - Carry, Relative = S.VelocityCmS - Carry;
			   // Relative to the body's real motion: a bounce sends Out = min(Bounce x approach, Max) back along the normal
			   // and keeps SlideKeep of the surface-parallel velocity; a slide drops only the inward part (here all of it).
			   const double ExpectedNormal = Row.bBounce ? FMath::Min(P.Bounce * C[0].ApproachSpeedCmS, P.MaxBounceSpeedCmS) : 0.0;
			   TestEqual(*FString::Printf(TEXT("%s: the velocity along the normal, relative to the carry"), ANSI_TO_TCHAR(Row.Name)),
						 FVector::DotProduct(Relative, N), ExpectedNormal, 1e-6);
			   TestTrue(*FString::Printf(TEXT("%s: the surface-parallel velocity, relative to the carry, is kept (SlideKeep on a bounce)"), ANSI_TO_TCHAR(Row.Name)),
						Tangent(Relative).Equals(Tangent(Before) * (Row.bBounce ? P.SlideKeep : 1.0), 1e-6));
			   if (!Row.bBounce)
			   {
				   TestTrue(TEXT("a slide leaves the ship's surface-parallel velocity unchanged"), Tangent(S.VelocityCmS).Equals(Tangent(Velocity), 1e-6));
				   TestEqual(TEXT("and its velocity along the normal is the carry's"), FVector::DotProduct(S.VelocityCmS, N), FVector::DotProduct(Carry, N), 1e-6);
			   }
		   }
	   });
	It("a 400 m/s step in and out of a small body is caught",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 100};
		   FVector V(40000, 0, 0), Start(-160, 200, 0);
		   FShipStep S{Start, Start + V / 120, V, 150};
		   TMap<uint32, PlanetContactMath::FBodyMemory> M;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestEqual(TEXT("contact"), C.Num(), 1);
		   if (C.Num())
			   TestTrue(TEXT("normal"), C[0].Normal.Equals(FVector(-.6, .8, 0), 1e-6));
		   TestTrue(TEXT("end"), S.EndCentre.Equals(FVector(-150.6, 200.8, 0), 1e-6));
		   TestTrue(TEXT("velocity"), S.VelocityCmS.Equals(FVector(22952, 18464, 0), .1));
	   });
	It("an overlapping start is pushed out on its own side",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(10149, 0, 0), FVector(-50, 0, 0), FVector::ZeroVector, 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestTrue(TEXT("end"), S.EndCentre.Equals(FVector(10151, 0, 0), 1e-6));
		   TestEqual(TEXT("count"), C.Num(), 1);
		   if (C.Num() == 1)
			   TestTrue(TEXT("normal"), C[0].Normal.Equals(FVector(1, 0, 0), 1e-6));
	   });
	It("concentric spheres use a finite fallback",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   M.FindOrAdd(7).LastNormal = FVector(0, 1, 0);
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestTrue(TEXT("fallback"), S.EndCentre.Equals(FVector(0, 10151, 0), 1e-6));
		   TestTrue(TEXT("finite velocity"), !S.VelocityCmS.ContainsNaN());
		   TestEqual(TEXT("count"), C.Num(), 1);
		   if (C.Num() == 1)
		   {
			   TestTrue(TEXT("finite point"), !C[0].Point.ContainsNaN());
			   TestTrue(TEXT("finite normal"), !C[0].Normal.ContainsNaN());
		   }
		   M.Reset();
		   S.StartCentre = S.EndCentre = FVector::ZeroVector;
		   TestTrue(TEXT("valid default"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestTrue(TEXT("default fallback"), S.EndCentre.Equals(FVector(0, 0, 10151), 1e-6));
		   TestTrue(TEXT("finite velocity"), !S.VelocityCmS.ContainsNaN());
		   TestEqual(TEXT("count"), C.Num(), 1);
		   if (C.Num() == 1)
		   {
			   TestTrue(TEXT("finite point"), !C[0].Point.ContainsNaN());
			   TestTrue(TEXT("finite normal"), !C[0].Normal.ContainsNaN());
		   }
	   });
	It("a near-concentric start uses the fallback and always a unit normal",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   // An offset whose squared length is under 1e-8 cm^2 (1e-4 cm) has no direction worth trusting: the remembered
		   // normal, then +Z. Above it the offset gives the direction itself. Either way the normal has length 1.
		   struct FRow
		   {
			   double OffsetCm;
			   bool bFallback;
		   };
		   for (const FRow& Row : {FRow{1e-5, true}, FRow{1e-7, true}, FRow{1e-3, false}})
		   {
			   for (const bool bRemembered : {true, false})
			   {
				   FShipStep S{FVector(Row.OffsetCm, 0, 0), FVector(Row.OffsetCm, 0, 0), FVector::ZeroVector, 150};
				   TMap<uint32, FBodyMemory> M;
				   if (bRemembered)
					   M.FindOrAdd(7).LastNormal = FVector(0, 1, 0);
				   TArray<FContact> C;
				   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
				   const FVector Expected = !Row.bFallback ? FVector(1, 0, 0) : bRemembered ? FVector(0, 1, 0) : FVector(0, 0, 1);
				   TestTrue(*FString::Printf(TEXT("offset %g cm: pushed out to Rs + skin on the expected side"), Row.OffsetCm),
							S.EndCentre.Equals(Expected * 10151, 1e-6));
				   TestTrue(TEXT("finite velocity"), !S.VelocityCmS.ContainsNaN());
				   TestEqual(TEXT("count"), C.Num(), 1);
				   if (C.Num() == 1)
				   {
					   TestEqual(*FString::Printf(TEXT("offset %g cm: the normal has length 1"), Row.OffsetCm), C[0].Normal.Size(), 1.0, 1e-12);
					   TestTrue(TEXT("the normal is the expected one"), C[0].Normal.Equals(Expected, 1e-9));
					   TestTrue(TEXT("finite point"), !C[0].Point.ContainsNaN());
				   }
			   }
		   }
	   });
	It("sphere and body velocity round-trip with a lever",
	   [this]()
	   {
		   const FVector W(0, 0, 1), O(50, 0, 0), V(-10000, 0, 0);
		   const FVector SV = SphereVelocity(V, W, FQuat::Identity, O, FVector::ZeroVector);
		   TestTrue(TEXT("sphere velocity"), SV.Equals(FVector(-10000, 50, 0)));
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   const FVector Hit(10150, 0, 0);
		   FShipStep S{Hit - SV / 240, Hit + SV / 240, SV, 150};
		   TMap<uint32, PlanetContactMath::FBodyMemory> M;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestTrue(TEXT("body velocity"), BodyLinearVelocity(S.VelocityCmS, W, FQuat::Identity, O, FVector::ZeroVector)
											   .Equals(FVector(1000, -4, 0), .1));
		   TestTrue(TEXT("sphere centre"), SphereCentre(FVector::ZeroVector, FQuat::Identity, O).Equals(O));
	   });
	It("slides a new impact inside the cooldown",
	   [this]()
	   {
		   for (double Elapsed : {0.5, 1.0, 1.2})
		   {
			   FParams P{.55, .92, 200, 1000, 1};
			   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
			   TMap<uint32, PlanetContactMath::FBodyMemory> M;
			   TArray<FContact> C;
			   FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 0, 0), 150};
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
			   C.Reset();
			   S.StartCentre = S.EndCentre = FVector(10153, 0, 0);
			   S.VelocityCmS = FVector::ZeroVector;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, Elapsed - 1.0 / 120, M, C));
			   C.Reset();
			   S.StartCentre = FVector(10153, 0, 0);
			   S.EndCentre = FVector(10149, 0, 0);
			   S.VelocityCmS = FVector(-10000, 0, 0);
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
			   TestEqual(TEXT("contact count"), C.Num(), 1);
			   if (C.Num())
			   {
				   TestTrue(TEXT("new"), C[0].bNewImpact);
				   TestEqual(TEXT("bounce"), C[0].bBounced, Elapsed >= 1);
			   }
			   TestTrue(TEXT("velocity"), S.VelocityCmS.Equals(FVector(Elapsed >= 1 ? 1000 : 0, 0, 0), 1e-6));
		   }
	   });
	It("a 400 m/s synthetic step crossing the rim hits at the entry point",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 2000};
		   FVector V(40000, 0, 0), Start(-2400, 1900, 0);
		   FShipStep S{Start, Start + V * .1, V, 150};
		   TMap<uint32, PlanetContactMath::FBodyMemory> M;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, .1, M, C));
		   const FVector N(-.468014, .883721, 0);
		   TestEqual(TEXT("contact"), C.Num(), 1);
		   if (C.Num())
			   TestTrue(TEXT("normal"), C[0].Normal.Equals(N, 1e-5));
		   TestTrue(TEXT("end"), S.EndCentre.Equals(N * 2151, .003));
	   });
	It("a start on the surface moving out is not a touch",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(10150, 0, 0), FVector(10155, 0, 0), FVector(500, 0, 0), 150};
		   TMap<uint32, PlanetContactMath::FBodyMemory> M;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, .01, M, C));
		   TestEqual(TEXT("no contact"), C.Num(), 0);
		   TestTrue(TEXT("velocity"), S.VelocityCmS.Equals(FVector(500, 0, 0)));
	   });
	const auto SameContacts = [](const TArray<FContact>& A, const TArray<FContact>& B)
	{
		if (A.Num() != B.Num())
			return false;
		for (int32 I = 0; I < A.Num(); ++I)
			if (A[I].Token != B[I].Token || !A[I].Point.Equals(B[I].Point, 0) || !A[I].Normal.Equals(B[I].Normal, 0) ||
				A[I].ApproachSpeedCmS != B[I].ApproachSpeedCmS || A[I].bNewImpact != B[I].bNewImpact ||
				A[I].bBounced != B[I].bBounced || !A[I].NormalDeltaVelocityCmS.Equals(B[I].NormalDeltaVelocityCmS, 0))
				return false;
		return true;
	};
	It("resolves the earlier body first whatever the order",
	   [this, SameContacts]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B[] = {{1, FVector(-500, 0, 0), FVector(-500, 0, 0), 50},
							{2, FVector(500, 0, 0), FVector(500, 0, 0), 50}};
		   FVector Ends[2], Velocities[2];
		   TArray<FContact> Contacts[2];
		   for (int I = 0; I < 2; ++I)
		   {
			   FShipStep S{FVector(-2000, 0, 0), FVector(2000, 0, 0), FVector(40000, 0, 0), 150};
			   TMap<uint32, PlanetContactMath::FBodyMemory> M;
			   TArray<FContact> C;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(B, 2), S, .1, M, C));
			   TestTrue(TEXT("earlier first"), C.Num() > 0 && C[0].Token == 1);
			   Ends[I] = S.EndCentre;
			   Contacts[I] = C;
			   Velocities[I] = S.VelocityCmS;
			   Swap(B[0], B[1]);
		   }
		   TestTrue(TEXT("same end"), Ends[0].Equals(Ends[1]));
		   TestTrue(TEXT("same contacts"), SameContacts(Contacts[0], Contacts[1]));
		   TestTrue(TEXT("same velocity"), Velocities[0].Equals(Velocities[1]));
	   });
	It("each body is resolved once per step",
	   [this, SameContacts]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B[] = {{1, FVector::ZeroVector, FVector::ZeroVector, 90},
							{2, FVector(190, 0, 0), FVector(190, 0, 0), 90}};
		   FVector Ends[2], Velocities[2];
		   TArray<FContact> Contacts[2];
		   for (int I = 0; I < 2; ++I)
		   {
			   FShipStep S{FVector(100, 0, 0), FVector(100, 0, 0), FVector::ZeroVector, 20};
			   TMap<uint32, PlanetContactMath::FBodyMemory> M;
			   TArray<FContact> C;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(B, 2), S, .1, M, C));
			   TestTrue(TEXT("finite"), !S.EndCentre.ContainsNaN());
			   TestTrue(TEXT("at most two"), C.Num() <= 2);
			   if (C.Num() == 2)
				   TestNotEqual(TEXT("distinct tokens"), C[0].Token, C[1].Token);
			   Ends[I] = S.EndCentre;
			   Contacts[I] = C;
			   Velocities[I] = S.VelocityCmS;
			   Swap(B[0], B[1]);
		   }
		   TestTrue(TEXT("same end"), Ends[0].Equals(Ends[1]));
		   TestTrue(TEXT("same contacts"), SameContacts(Contacts[0], Contacts[1]));
		   TestTrue(TEXT("same velocity"), Velocities[0].Equals(Velocities[1]));
	   });
	It("resolves leftover overlaps deepest first and breaks ties by token",
	   [this]()
	   {
		   for (bool Tie : {false, true})
		   {
			   FParams P{.55, .92, 200, 1000, 1};
			   FBodyStep B[] = {{1, FVector::ZeroVector, FVector::ZeroVector, 90},
								{3, FVector(150, 0, 0), FVector(150, 0, 0), 90},
								{2, FVector(Tie ? 150 : 160, 0, 0), FVector(Tie ? 150 : 160, 0, 0), 90}};
			   FShipStep S{FVector(100, 0, 0), FVector(100, 0, 0), FVector::ZeroVector, 20};
			   TMap<uint32, PlanetContactMath::FBodyMemory> M;
			   TArray<FContact> C;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(B, 3), S, .1, M, C));
			   TestEqual(TEXT("two resolutions"), C.Num(), 2);
			   if (C.Num() == 2)
			   {
				   TestEqual(TEXT("first"), C[0].Token, 1u);
				   TestEqual(TEXT("deepest or tie"), C[1].Token, Tie ? 2u : 3u);
			   }
		   }
	   });
	It("replaces old contacts on a valid step",
	   [this]()
	   {
		   FParams P{.55, .92, 200, 1000, 1};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(11000, 0, 0), FVector(11000, 0, 0), FVector::ZeroVector, 150};
		   TMap<uint32, FBodyMemory> M;
		   TArray<FContact> C;
		   C.AddDefaulted();
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestEqual(TEXT("old contact removed"), C.Num(), 0);
	   });
	It("zero inbound speed never bounces",
	   [this]()
	   {
		   FParams P{.55, .92, 0, 1000, 0};
		   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
		   FShipStep S{FVector(10149, 0, 0), FVector(10149, 0, 0), FVector(0, 100, 0), 150};
		   TMap<uint32, PlanetContactMath::FBodyMemory> M;
		   M.FindOrAdd(7).SecondsSinceBounce = .25;
		   TArray<FContact> C;
		   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
		   TestEqual(TEXT("contact count"), C.Num(), 1);
		   if (C.Num() == 1)
			   TestFalse(TEXT("no bounce"), C[0].bBounced);
		   const auto* Memory = M.Find(7);
		   TestNotNull(TEXT("memory"), Memory);
		   if (Memory)
			   TestEqual(TEXT("timer"), Memory->SecondsSinceBounce, .258333333333, 1e-6);
	   });
	It("a zero bounce share is no bounce",
	   [this]()
	   {
		   for (int I = 0; I < 2; ++I)
		   {
			   FParams P{I == 0 ? 0.0 : .55, .92, 200, I == 1 ? 0.0 : 1000, 0};
			   FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
			   FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 100, 0), 150};
			   TMap<uint32, PlanetContactMath::FBodyMemory> M;
			   M.FindOrAdd(7).SecondsSinceBounce = .25;
			   TArray<FContact> C;
			   TestTrue(TEXT("valid"), SolveStep(P, MakeArrayView(&B, 1), S, 1.0 / 120, M, C));
			   TestEqual(TEXT("contact count"), C.Num(), 1);
			   if (C.Num() == 1)
				   TestFalse(TEXT("no bounce"), C[0].bBounced);
			   const auto* Memory = M.Find(7);
			   TestNotNull(TEXT("memory"), Memory);
			   if (Memory)
				   TestEqual(TEXT("timer"), Memory->SecondsSinceBounce, .258333333333, 1e-6);
			   TestTrue(TEXT("slide preserved"), S.VelocityCmS.Equals(FVector(0, 100, 0), 1e-6));
		   }
	   });
	Describe("ignores bad input field by field",
			 [this]()
			 {
				 const char* BadNames[] = {"rejects NaN start",		   "rejects NaN velocity",
										   "rejects zero body radius", "rejects negative ship radius",
										   "rejects zero dt",		   "rejects negative dt",
										   "rejects NaN params",	   "rejects excessive bounce",
										   "rejects NaN body centre",  "rejects Inf body centre",
										   "rejects Inf ship vector",  "rejects excessive slide",
										   "rejects negative minimum", "rejects negative maximum",
										   "rejects negative cooldown", "rejects NaN carry velocity"};
				 for (int I = 0; I < 16; ++I)
					 It(BadNames[I],
						[this, I]()
						{
							FParams P{.55, .92, 200, 1000, 1};
							FBodyStep B{7, FVector::ZeroVector, FVector::ZeroVector, 10000};
							FShipStep S{FVector(10160, 0, 0), FVector(10140, 0, 0), FVector(-10000, 0, 0), 150};
							double Dt = 1.0 / 120;
							const double Nan = std::numeric_limits<double>::quiet_NaN();
							const double Inf = std::numeric_limits<double>::infinity();
							switch (I)
							{
							case 0:
								S.StartCentre.X = Nan;
								break;
							case 1:
								S.VelocityCmS.X = Nan;
								break;
							case 2:
								B.RadiusCm = 0;
								break;
							case 3:
								S.RadiusCm = -1;
								break;
							case 4:
								Dt = 0;
								break;
							case 5:
								Dt = -1;
								break;
							case 6:
								P.Bounce = Nan;
								break;
							case 7:
								P.Bounce = 1.5;
								break;
							case 8:
								B.StartCentre.X = Nan;
								break;
							case 9:
								B.EndCentre.X = Inf;
								break;
							case 10:
								S.EndCentre.X = Inf;
								break;
							case 11:
								P.SlideKeep = 1.5;
								break;
							case 12:
								P.MinBounceSpeedCmS = -1;
								break;
							case 13:
								P.MaxBounceSpeedCmS = -1;
								break;
							case 14:
								P.BounceCooldownS = -1;
								break;
							case 15:
								B.CarryVelocityCmS = FVector(Nan, 0, 0);
								break;
							}
							const FShipStep Original = S;
							TMap<uint32, PlanetContactMath::FBodyMemory> M;
							auto& Present = M.FindOrAdd(7);
							Present.bArmed = false;
							Present.SecondsSinceBounce = .25;
							Present.LastNormal = FVector(0, 1, 0);
							M.FindOrAdd(42).SecondsSinceBounce = .5;
							const auto OriginalMemories = M;
							TArray<FContact> C;
							auto& Seed = C.AddDefaulted_GetRef();
							Seed.Token = 99;
							Seed.Point = FVector(1, 2, 3);
							Seed.Normal = FVector(0, 1, 0);
							Seed.ApproachSpeedCmS = 42;
							Seed.bNewImpact = true;
							Seed.bBounced = true;
							Seed.NormalDeltaVelocityCmS = FVector(4, 5, 6);
							const auto OriginalContacts = C;
							TestFalse(TEXT("invalid"), SolveStep(P, MakeArrayView(&B, 1), S, Dt, M, C));
							TestTrue(TEXT("start unchanged"),
									 ::FMemory::Memcmp(&S.StartCentre, &Original.StartCentre, sizeof(FVector)) == 0);
							TestTrue(TEXT("end unchanged"),
									 ::FMemory::Memcmp(&S.EndCentre, &Original.EndCentre, sizeof(FVector)) == 0);
							TestTrue(TEXT("velocity unchanged"),
									 ::FMemory::Memcmp(&S.VelocityCmS, &Original.VelocityCmS, sizeof(FVector)) == 0);
							TestTrue(TEXT("radius unchanged"), S.RadiusCm == Original.RadiusCm);
							TestEqual(TEXT("memory count unchanged"), M.Num(), OriginalMemories.Num());
							for (const auto& Pair : OriginalMemories)
							{
								const auto* Actual = M.Find(Pair.Key);
								TestNotNull(TEXT("memory exists"), Actual);
								if (Actual)
								{
									TestEqual(TEXT("armed unchanged"), Actual->bArmed, Pair.Value.bArmed);
									TestTrue(TEXT("timer unchanged"),
											 Actual->SecondsSinceBounce == Pair.Value.SecondsSinceBounce);
									TestTrue(TEXT("normal unchanged"),
											 Actual->LastNormal.Equals(Pair.Value.LastNormal, 0));
								}
							}
							TestEqual(TEXT("contacts count unchanged"), C.Num(), OriginalContacts.Num());
							if (C.Num() == 1 && OriginalContacts.Num() == 1)
							{
								const auto& A = C[0];
								const auto& E = OriginalContacts[0];
								TestEqual(TEXT("token unchanged"), A.Token, E.Token);
								TestTrue(TEXT("point unchanged"), A.Point.Equals(E.Point, 0));
								TestTrue(TEXT("normal unchanged"), A.Normal.Equals(E.Normal, 0));
								TestTrue(TEXT("approach unchanged"), A.ApproachSpeedCmS == E.ApproachSpeedCmS);
								TestEqual(TEXT("new unchanged"), A.bNewImpact, E.bNewImpact);
								TestEqual(TEXT("bounce unchanged"), A.bBounced, E.bBounced);
								TestTrue(TEXT("delta unchanged"),
										 A.NormalDeltaVelocityCmS.Equals(E.NormalDeltaVelocityCmS, 0));
							}
						});
			 });
}
#endif
