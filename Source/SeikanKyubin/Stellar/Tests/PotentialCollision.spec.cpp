#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarValidation.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"

// Gives AStar's class defaults the mesh, so AStar::StaticClass() has a verifiable radius.
struct FStellarScopedStarMesh
{
	explicit FStellarScopedStarMesh(UStaticMesh* Mesh)
		: Component(GetMutableDefault<AStar>()->FindComponentByClass<UStaticMeshComponent>())
		, Previous(Component->GetStaticMesh())
	{
		Component->SetStaticMesh(Mesh);
	}

	~FStellarScopedStarMesh()
	{
		Component->SetStaticMesh(Previous);
	}

	UStaticMeshComponent* Component;
	UStaticMesh* Previous;
};

BEGIN_DEFINE_SPEC(FStellarPotentialCollisionSpec, "SKKB.Stellar.PotentialCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UStellarSystemDefinition* Definition = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;
	TUniquePtr<FStellarScopedStarMesh> StarMesh;
	float BaseRadiusCm = 0.f;

	void AddStar(FName StarId, const FVector& Location, float CollisionRadiusCm, float OrbitalSpeedDegS = 0.f)
	{
		FStarDefinition& Star = Definition->Stars.AddDefaulted_GetRef();
		Star.StarId = StarId;
		Star.StarClass = AStar::StaticClass();
		Star.InitialTransform = FTransform(Location);
		Star.Scale = CollisionRadiusCm / BaseRadiusCm;
		Star.Motion.OrbitalSpeedDegS = OrbitalSpeedDegS;
	}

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
		StarMesh = MakeUnique<FStellarScopedStarMesh>(Sphere);
		BaseRadiusCm = static_cast<float>(Sphere->GetBounds().SphereRadius);
		Definition = NewObject<UStellarSystemDefinition>();
		Definition->SafetyMarginCm = 0.f;
		AddCircle(TEXT("inner"), 1000.f);
		AddCircle(TEXT("outer"), 1500.f);
	});

	AfterEach([this]()
	{
		PlanetVisual.Reset();
		StarMesh.Reset();
		Definition = nullptr;
	});

	It("reports planets whose orbits come within their collision radii and margin", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 300.f);
		AddPlanet(TEXT("planet-1"), TEXT("outer"), 300.f);
		const TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("one collision"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("body a"), Collisions[0].BodyA, FName(TEXT("planet-0")));
		TestEqual(TEXT("body b"), Collisions[0].BodyB, FName(TEXT("planet-1")));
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
			Order.Add(Collision.BodyA.ToString() + TEXT("/") + Collision.BodyB.ToString());
		}
		TestEqual(TEXT("order"), FString::Join(Order, TEXT(" ")), FString(TEXT(
			"planet-2/planet-1 planet-2/planet-3 planet-9/planet-1 planet-9/planet-3 planet-0/planet-1 planet-0/planet-3")));
	});

	It("reports a still star that a planet's orbit passes, star first, with no orbit of its own", [this]()
	{
		AddPlanet(TEXT("planet-0"), TEXT("inner"), 100.f);
		AddStar(TEXT("star-0"), FVector(1000.0, 0.0, 150.0), 100.f);
		const TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("one collision"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("body a"), Collisions[0].BodyA, FName(TEXT("star-0")));
		TestEqual(TEXT("body b"), Collisions[0].BodyB, FName(TEXT("planet-0")));
		TestTrue(TEXT("a star has no orbit id"), Collisions[0].OrbitIdA.IsNone());
		TestEqual(TEXT("orbit b"), Collisions[0].OrbitIdB, FName(TEXT("inner")));
		TestEqual(TEXT("height above the orbit"), Collisions[0].MinimumDistanceCm, 150.f, 0.5f);
	});

	It("measures a moving star by the circle it sweeps round the system's Z axis", [this]()
	{
		Definition->Orbits.Reset();
		FOrbitDefinition& Orbit = Definition->Orbits.AddDefaulted_GetRef();
		Orbit.OrbitId = TEXT("offset");
		Orbit.SemiMajorAxis = 500.f;
		Orbit.CenterOffset = FVector(3000.0, 0.0, 0.0);
		AddPlanet(TEXT("planet-0"), TEXT("offset"), 100.f);
		AddStar(TEXT("star-0"), FVector(-3000.0, 0.0, 0.0), 100.f);
		TestEqual(TEXT("a still star across the system stays clear"), Find().Num(), 0);
		Definition->Stars[0].Motion.OrbitalSpeedDegS = 10.f;
		const TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("its circle crosses the orbit"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("they meet"), Collisions[0].MinimumDistanceCm, 0.f, 0.5f);
		Definition->TimeScale = 0.f;
		TestEqual(TEXT("a paused system keeps the star still"), Find().Num(), 0);
	});

	It("keeps stars at one speed at their constant distance, and lets stars at two speeds meet", [this]()
	{
		AddStar(TEXT("star-0"), FVector(500.0, 0.0, 0.0), 100.f, 20.f);
		AddStar(TEXT("star-1"), FVector(-500.0, 0.0, 0.0), 100.f, 20.f);
		TestEqual(TEXT("twins 1000 cm apart stay clear"), Find().Num(), 0);
		Definition->SafetyMarginCm = 900.f;
		TArray<FStellarPotentialCollision> Collisions = Find();
		if (!TestEqual(TEXT("the margin reaches the twins"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("constant gap"), Collisions[0].MinimumDistanceCm, 1000.f, 0.5f);
		Definition->SafetyMarginCm = 0.f;
		Definition->Stars[1].Motion.OrbitalSpeedDegS = 5.f;
		Collisions = Find();
		if (!TestEqual(TEXT("one circle at two speeds"), Collisions.Num(), 1)) return;
		TestEqual(TEXT("they meet"), Collisions[0].MinimumDistanceCm, 0.f, 0.5f);
	});
}

#endif
