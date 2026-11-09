#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarValidation.h"

BEGIN_DEFINE_SPEC(FStellarValidationSpec, "SeikanKyubin.Stellar.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UStellarSystemDefinition* Definition = nullptr;
END_DEFINE_SPEC(FStellarValidationSpec)

void FStellarValidationSpec::Define()
{
	BeforeEach([this]()
	{
		Definition = NewObject<UStellarSystemDefinition>();
		Definition->Stars.AddDefaulted_GetRef().StarClass = AStar::StaticClass();
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();
	});

	It("accepts every structurally valid entry without modifying the definition", [this]()
	{
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("stars"), Plan.ValidStarIndices, TArray<int32>({0}));
		TestEqual(TEXT("orbits"), Plan.ValidOrbitIndices, TArray<int32>({0}));
		TestEqual(TEXT("planets"), Plan.ValidPlanetIndices, TArray<int32>({0}));
		TestEqual(TEXT("no issues"), Plan.Issues.Num(), 0);
	});

	It("skips only the later duplicate planet identity", [this]()
	{
		const FPlanetDefinition Duplicate = Definition->Planets[0];
		Definition->Planets.Add(Duplicate);
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("first entry survives"), Plan.ValidPlanetIndices, TArray<int32>({0}));
		if (!TestEqual(TEXT("one issue"), Plan.Issues.Num(), 1)) return;
		TestTrue(TEXT("error severity"), Plan.Issues[0].Severity == EStellarIssueSeverity::Error);
		TestTrue(TEXT("issue context"), Plan.Issues[0].Message.StartsWith(TEXT("[Planet planet-0]")));
		TestEqual(TEXT("input identity not repaired"), Definition->Planets[1].PlanetId, Definition->Planets[0].PlanetId);
	});

	It("keeps unrelated planets when an orbit reference is missing", [this]()
	{
		FPlanetDefinition Invalid = Definition->Planets[0];
		Invalid.PlanetId = TEXT("planet-1");
		Invalid.OrbitId = TEXT("missing");
		Definition->Planets.Add(Invalid);
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("valid planet retained"), Plan.ValidPlanetIndices, TArray<int32>({0}));
		TestEqual(TEXT("one issue"), Plan.Issues.Num(), 1);
	});

	It("rejects missing orbit identities and the planets depending on them", [this]()
	{
		Definition->Orbits[0].OrbitId = NAME_None;
		Definition->Planets[0].OrbitId = NAME_None;
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("no valid orbit"), Plan.ValidOrbitIndices.Num(), 0);
		TestEqual(TEXT("no dependent planet"), Plan.ValidPlanetIndices.Num(), 0);
		TestEqual(TEXT("orbit and planet issues"), Plan.Issues.Num(), 2);
	});

	It("reserves earlier identities even when their classes are missing", [this]()
	{
		const FStarDefinition DuplicateStar = Definition->Stars[0];
		Definition->Stars.Add(DuplicateStar);
		Definition->Stars[0].StarClass.Reset();
		const FPlanetDefinition DuplicatePlanet = Definition->Planets[0];
		Definition->Planets.Add(DuplicatePlanet);
		Definition->Planets[0].PlanetClass.Reset();
		const FOrbitDefinition DuplicateOrbit = Definition->Orbits[0];
		Definition->Orbits.Add(DuplicateOrbit);
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("stars skipped"), Plan.ValidStarIndices.Num(), 0);
		TestEqual(TEXT("planets skipped"), Plan.ValidPlanetIndices.Num(), 0);
		TestEqual(TEXT("first orbit retained"), Plan.ValidOrbitIndices, TArray<int32>({0}));
		TestEqual(TEXT("two class errors and three duplicates"), Plan.Issues.Num(), 5);
	});

	It("rejects missing star and planet identities independently of other entries", [this]()
	{
		Definition->Stars[0].StarId = NAME_None;
		Definition->Planets[0].PlanetId = NAME_None;
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("stars skipped"), Plan.ValidStarIndices.Num(), 0);
		TestEqual(TEXT("planets skipped"), Plan.ValidPlanetIndices.Num(), 0);
		TestEqual(TEXT("orbit retained"), Plan.ValidOrbitIndices.Num(), 1);
		TestEqual(TEXT("two errors"), Plan.Issues.Num(), 2);
	});
}

#endif
