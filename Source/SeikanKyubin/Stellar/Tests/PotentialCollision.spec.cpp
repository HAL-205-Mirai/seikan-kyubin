#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarValidation.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"

BEGIN_DEFINE_SPEC(FStellarPotentialCollisionSpec, "SeikanKyubin.Stellar.PotentialCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UStellarSystemDefinition* Definition = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;
	float BaseRadiusCm = 0.f;

	void AddCircle(FName OrbitId, float Radius)
	{
		FOrbitDefinition& Orbit = Definition->Orbits.AddDefaulted_GetRef();
		Orbit.OrbitId = OrbitId;
		Orbit.SemiMajorAxis = Radius;
	}

	void AddPlanet(FName PlanetId, FName OrbitId, float CollisionRadiusCm)
	{
		FPlanetDefinition& Planet = Definition->Planets.AddDefaulted_GetRef();
		Planet.PlanetId = PlanetId;
		Planet.OrbitId = OrbitId;
		Planet.PlanetClass = APlanet::StaticClass();
		Planet.Scale = CollisionRadiusCm / BaseRadiusCm;
	}

	TArray<FStellarPotentialCollision> Find() const
	{
		return StellarValidation::Validate(*Definition).PotentialCollisions;
	}
END_DEFINE_SPEC(FStellarPotentialCollisionSpec)

void FStellarPotentialCollisionSpec::Define()
{
	BeforeEach([this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
		BaseRadiusCm = static_cast<float>(Sphere->GetBounds().SphereRadius);
		Definition = NewObject<UStellarSystemDefinition>();
		Definition->SafetyMarginCm = 0.f;
		AddCircle(TEXT("inner"), 1000.f);
		AddCircle(TEXT("outer"), 1500.f);
	});

	AfterEach([this]()
	{
		PlanetVisual.Reset();
		Definition = nullptr;
	});

	It("reports planets whose orbits come within their collision radii and margin", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 300.f);
		AddPlanet(TEXT("planet-1"), TEXT("outer"), 300.f);
		const TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("one collision"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("planet a"), Collisions[0].PlanetA, FName(TEXT("planet-0")));
		TestEqual(TEXT("planet b"), Collisions[0].PlanetB, FName(TEXT("planet-1")));
		TestEqual(TEXT("orbit a"), Collisions[0].OrbitIdA, FName(TEXT("inner")));
		TestEqual(TEXT("orbit b"), Collisions[0].OrbitIdB, FName(TEXT("outer")));
		TestEqual(TEXT("distance"), Collisions[0].MinimumDistanceCm, 500.f, 0.5f);
		TestEqual(TEXT("threshold"), Collisions[0].CollisionThresholdCm, 600.f, 0.01f);
	});

	It("ignores planets whose orbits stay farther apart than the threshold", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 200.f);
		AddPlanet(TEXT("planet-1"), TEXT("outer"), 200.f);
		TestEqual(TEXT("no collision"), Find().Num(), 0);
		Definition->SafetyMarginCm = 150.f;
		TestEqual(TEXT("margin closes the gap"), Find().Num(), 1);
	});

	It("reports planets that share an orbit at different speeds, since they meet sooner or later", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 100.f);
		AddPlanet(TEXT("planet-1"), TEXT("inner"), 100.f);
		Definition->Planets[1].InitialPhaseDeg = 180.f;
		Definition->Planets[1].OrbitalSpeedDegS = 5.f;
		const TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("one collision"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("orbit a"), Collisions[0].OrbitIdA, FName(TEXT("inner")));
		TestEqual(TEXT("orbit b"), Collisions[0].OrbitIdB, FName(TEXT("inner")));
		TestEqual(TEXT("they meet"), Collisions[0].MinimumDistanceCm, 0.f);
		Definition->TimeScale = 0.f;
		TestEqual(TEXT("a paused system keeps them apart"), Find().Num(), 0);
	});

	It("measures planets that share an orbit at one speed by their constant phase gap", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 900.f);
		AddPlanet(TEXT("planet-1"), TEXT("inner"), 900.f);
		Definition->Planets[1].InitialPhaseDeg = 180.f;
		TestEqual(TEXT("opposite sides of a 1000 cm circle are 2000 cm apart"), Find().Num(), 0);
		Definition->SafetyMarginCm = 200.f;
		TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("the margin reaches them"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("circle gap"), Collisions[0].MinimumDistanceCm, 2000.f, 0.5f);
		Definition->Planets[1].InitialPhaseDeg = 60.f;
		Collisions = Find();
		if (!TestEqual(TEXT("closer gap"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("chord of 60 degrees"), Collisions[0].MinimumDistanceCm, 1000.f, 0.5f);
	});

	It("finds the closest a constant phase gap gets on an ellipse", [this]()
	{
		FOrbitDefinition& Orbit = Definition->Orbits.AddDefaulted_GetRef();
		Orbit.OrbitId = TEXT("ellipse");
		Orbit.Shape = EStellarOrbitShape::Ellipse;
		Orbit.SemiMajorAxis = 3000.f;
		Orbit.SemiMinorAxis = 1000.f;
		AddPlanet(TEXT("planet-0"), TEXT("ellipse"), 1100.f);
		AddPlanet(TEXT("planet-1"), TEXT("ellipse"), 1100.f);
		Definition->Planets[1].InitialPhaseDeg = 180.f;
		const TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("one collision"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("opposite points are closest across the minor axis"), Collisions[0].MinimumDistanceCm, 2000.f, 0.5f);
	});

	It("leaves planets without a verifiable radius to the validation errors", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 300.f);
		AddPlanet(TEXT("planet-1"), TEXT("outer"), 300.f);
		PlanetVisual.Reset();
		TestEqual(TEXT("not reported as a collision"), Find().Num(), 0);
		const TArray<FStellarValidationIssue> Issues = StellarValidation::Validate(*Definition).Issues;
		TestEqual(TEXT("both reported as errors"), Issues.FilterByPredicate([](const FStellarValidationIssue& Issue)
		{
			return Issue.Severity == EStellarIssueSeverity::Error;
		}).Num(), 2);
	});

	It("orders collisions by distance, then by the first planet, then by the second planet", [this]()
	{
		Definition->Orbits.Reset();
		AddCircle(TEXT("a"), 1000.f);
		AddCircle(TEXT("b"), 1100.f);
		AddCircle(TEXT("c"), 1400.f);
		AddPlanet(TEXT("planet-0"), TEXT("c"), 175.f);
		AddPlanet(TEXT("planet-9"), TEXT("a"), 175.f);
		AddPlanet(TEXT("planet-2"), TEXT("a"), 175.f);
		AddPlanet(TEXT("planet-3"), TEXT("b"), 175.f);
		AddPlanet(TEXT("planet-1"), TEXT("b"), 175.f);
		Definition->Planets[2].InitialPhaseDeg = 180.f;
		Definition->Planets[4].InitialPhaseDeg = 180.f;
		TArray<FString> Order;
		for (const FStellarPotentialCollision& Collision : Find())
		{
			Order.Add(Collision.PlanetA.ToString() + TEXT("/") + Collision.PlanetB.ToString());
		}
		TestEqual(TEXT("order"), FString::Join(Order, TEXT(" ")), FString(TEXT(
			"planet-2/planet-1 planet-2/planet-3 planet-9/planet-1 planet-9/planet-3 planet-0/planet-1 planet-0/planet-3")));
	});
}

#endif
