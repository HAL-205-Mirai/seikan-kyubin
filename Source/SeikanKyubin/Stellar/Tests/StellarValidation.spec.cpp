#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Misc/DataValidation.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarValidation.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"

BEGIN_DEFINE_SPEC(FStellarValidationSpec, "SKKB.Stellar.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UStellarSystemDefinition* Definition = nullptr;
	TUniquePtr<FStellarScopedPlanetVisual> PlanetVisual;

	void ExpectOnlyIssue(EStellarIssueSeverity Severity, const TCHAR* Context)
	{
		const TArray<FStellarValidationIssue> Issues = StellarValidation::Validate(*Definition).Issues;
		if (!TestEqual(TEXT("one issue"), Issues.Num(), 1)) return;
		TestTrue(TEXT("severity"), Issues[0].Severity == Severity);
		TestTrue(TEXT("context"), Issues[0].Message.StartsWith(Context));
	}

	void ExpectSkippedWithOneError(const TCHAR* Context, int32 Stars, int32 Orbits, int32 Planets)
	{
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("stars built"), Plan.ValidStarIndices.Num(), Stars);
		TestEqual(TEXT("orbits built"), Plan.ValidOrbitIndices.Num(), Orbits);
		TestEqual(TEXT("planets built"), Plan.ValidPlanetIndices.Num(), Planets);
		ExpectOnlyIssue(EStellarIssueSeverity::Error, Context);
	}

	void ExpectBuiltWithOnlyIssue(EStellarIssueSeverity Severity, const TCHAR* Context)
	{
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("planet still built"), Plan.ValidPlanetIndices.Num(), 1);
		ExpectOnlyIssue(Severity, Context);
	}
END_DEFINE_SPEC(FStellarValidationSpec)

void FStellarValidationSpec::Define()
{
	BeforeEach([this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		TestNotNull(TEXT("engine sphere fixture"), Sphere);
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(Sphere);
		Definition = NewObject<UStellarSystemDefinition>();
		Definition->Stars.AddDefaulted_GetRef().StarClass = AStar::StaticClass();
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();
	});

	AfterEach([this]()
	{
		PlanetVisual.Reset();
		Definition = nullptr;
	});

	It("reports nothing for a complete definition", [this]()
	{
		TestEqual(TEXT("no issues"), StellarValidation::Validate(*Definition).Issues.Num(), 0);
	});

	It("skips a star whose class is not a star", [this]()
	{
		Definition->Stars[0].StarClass = TSoftClassPtr<AStar>(FSoftObjectPath(APlanet::StaticClass()));
		ExpectSkippedWithOneError(TEXT("[Star star-0]"), 0, 1, 1);
	});

	It("skips a planet whose class is not a planet", [this]()
	{
		Definition->Planets[0].PlanetClass = TSoftClassPtr<APlanet>(FSoftObjectPath(AStar::StaticClass()));
		ExpectSkippedWithOneError(TEXT("[Planet planet-0]"), 1, 1, 0);
	});

	It("skips a star with a non-positive scale", [this]()
	{
		Definition->Stars[0].Scale = 0.f;
		ExpectSkippedWithOneError(TEXT("[Star star-0]"), 0, 1, 1);
	});

	It("skips a planet with a non-positive scale", [this]()
	{
		Definition->Planets[0].Scale = 0.f;
		ExpectSkippedWithOneError(TEXT("[Planet planet-0]"), 1, 1, 0);
	});

	It("skips a planet with a non-positive collision scale", [this]()
	{
		Definition->Planets[0].CollisionScale = -1.f;
		ExpectSkippedWithOneError(TEXT("[Planet planet-0]"), 1, 1, 0);
	});

	It("skips an orbit without a positive axis and the planets on it", [this]()
	{
		Definition->Orbits[0].SemiMajorAxis = 0.f;
		TArray<FStellarValidationIssue> Issues = StellarValidation::Validate(*Definition).Issues;
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("orbit skipped"), Plan.ValidOrbitIndices.Num(), 0);
		TestEqual(TEXT("planet skipped"), Plan.ValidPlanetIndices.Num(), 0);
		if (!TestEqual(TEXT("orbit and dependent planet errors"), Issues.Num(), 2)) return;
		TestTrue(TEXT("orbit error first"), Issues[0].Message.StartsWith(TEXT("[Orbit orbit-0]")));

		Definition->Orbits[0].SemiMajorAxis = 1000.f;
		Definition->Orbits[0].Shape = EStellarOrbitShape::Ellipse;
		Definition->Orbits[0].SemiMinorAxis = 0.f;
		TestEqual(TEXT("ellipse minor axis"), StellarValidation::BuildPlan(*Definition).ValidOrbitIndices.Num(), 0);
	});

	It("reports a negative time scale as an error without skipping bodies", [this]()
	{
		Definition->TimeScale = -1.f;
		ExpectBuiltWithOnlyIssue(EStellarIssueSeverity::Error, TEXT("[System"));
	});

	It("skips an ellipse whose minor axis is longer than its major axis, and the planets on it", [this]()
	{
		Definition->Orbits[0].Shape = EStellarOrbitShape::Ellipse;
		Definition->Orbits[0].SemiMajorAxis = 1000.f;
		Definition->Orbits[0].SemiMinorAxis = 2000.f;
		const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
		TestEqual(TEXT("orbit skipped"), Plan.ValidOrbitIndices.Num(), 0);
		TestEqual(TEXT("planet skipped"), Plan.ValidPlanetIndices.Num(), 0);
		const TArray<FStellarValidationIssue> Issues = StellarValidation::Validate(*Definition).Issues;
		if (!TestEqual(TEXT("orbit and dependent planet errors"), Issues.Num(), 2)) return;
		TestTrue(TEXT("orbit error"), Issues[0].Severity == EStellarIssueSeverity::Error
			&& Issues[0].Message.StartsWith(TEXT("[Orbit orbit-0] SemiMinorAxis must not exceed")));
		Definition->Orbits[0].SemiMinorAxis = 1000.f;
		TestEqual(TEXT("equal axes are built"), StellarValidation::BuildPlan(*Definition).ValidOrbitIndices.Num(), 1);
	});

	It("warns about a zero spin axis", [this]()
	{
		Definition->Planets[0].SpinAxis = FVector::ZeroVector;
		ExpectBuiltWithOnlyIssue(EStellarIssueSeverity::Warning, TEXT("[Planet planet-0]"));
	});

	It("reports a star sway without a positive period as an error but still builds the star", [this]()
	{
		Definition->Stars[0].Motion.SwayAmplitudeDeg = 20.f;
		Definition->Stars[0].Motion.SwayPeriodS = 0.f;
		TestEqual(TEXT("star still built"), StellarValidation::BuildPlan(*Definition).ValidStarIndices.Num(), 1);
		ExpectOnlyIssue(EStellarIssueSeverity::Error, TEXT("[Star star-0]"));
	});

	It("warns about a system without a star", [this]()
	{
		Definition->Stars.Reset();
		ExpectBuiltWithOnlyIssue(EStellarIssueSeverity::Warning, TEXT("[System"));
	});

	It("reports a planet class without a verifiable radius as an error but still builds it", [this]()
	{
		PlanetVisual.Reset();
		ExpectBuiltWithOnlyIssue(EStellarIssueSeverity::Error, TEXT("[Planet planet-0]"));
	});

	It("reports a planet class with a zero radius as an error but still builds it", [this]()
	{
		PlanetVisual.Reset();
		PlanetVisual = MakeUnique<FStellarScopedPlanetVisual>(NewObject<UStaticMesh>());
		ExpectBuiltWithOnlyIssue(EStellarIssueSeverity::Error, TEXT("[Planet planet-0]"));
	});

	It("takes the radius from the planet entry's VisualId instead of the class's", [this]()
	{
		PlanetVisual->Visual->Visuals.AddDefaulted_GetRef().Mesh = NewObject<UStaticMesh>();
		PlanetVisual->Visual->AssignMissingIds();
		Definition->Planets[0].VisualId = TEXT("visual-1");
		ExpectBuiltWithOnlyIssue(EStellarIssueSeverity::Error, TEXT("[Planet planet-0]"));
	});

	It("skips a planet whose VisualId is not in its class's visual definition", [this]()
	{
		Definition->Planets[0].VisualId = TEXT("visual-9");
		ExpectSkippedWithOneError(TEXT("[Planet planet-0]"), 1, 1, 0);
	});

#if WITH_EDITOR
	It("fails data validation only for errors", [this]()
	{
		FDataValidationContext WarningContext;
		Definition->Planets[0].SpinAxis = FVector::ZeroVector;
		TestTrue(TEXT("warnings stay valid"), Definition->IsDataValid(WarningContext) == EDataValidationResult::Valid);
		TestEqual(TEXT("one warning"), static_cast<int32>(WarningContext.GetNumWarnings()), 1);

		FDataValidationContext ErrorContext;
		Definition->TimeScale = -1.f;
		Definition->Planets[0].Scale = 0.f;
		TestTrue(TEXT("errors are invalid"), Definition->IsDataValid(ErrorContext) == EDataValidationResult::Invalid);
		TestEqual(TEXT("one context error per issue error"), static_cast<int32>(ErrorContext.GetNumErrors()), 2);
	});
#endif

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
