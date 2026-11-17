#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarIds.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/Tests/StellarScopedPlanetVisual.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

BEGIN_DEFINE_SPEC(FStellarSystemDefinitionSpec, "SKKB.Stellar.Definition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	TStrongObjectPtr<UStellarSystemDefinition> Definition;
END_DEFINE_SPEC(FStellarSystemDefinitionSpec)

void FStellarSystemDefinitionSpec::Define()
{
	BeforeEach([this]()
	{
		Definition.Reset(NewObject<UStellarSystemDefinition>());
	});

	AfterEach([this]()
	{
		Definition.Reset();
	});

	It("starts with the specified defaults", [this]()
	{
		TestEqual(TEXT("TimeScale"), Definition->TimeScale, 1.f);
		TestTrue(TEXT("empty stars"), Definition->Stars.IsEmpty());
		TestTrue(TEXT("empty orbits"), Definition->Orbits.IsEmpty());
		TestTrue(TEXT("empty planets"), Definition->Planets.IsEmpty());
		TestTrue(TEXT("empty options"), Definition->GetOrbitIdOptions().IsEmpty());
		const FPlanetDefinition Planet;
		TestTrue(TEXT("missing planet identity"), Planet.PlanetId.IsNone());
		TestTrue(TEXT("missing orbit reference"), Planet.OrbitId.IsNone());
		TestTrue(TEXT("unset planet class"), Planet.PlanetClass.IsNull());
		TestTrue(TEXT("visual from the planet class"), Planet.VisualId.IsNone());
		TestEqual(TEXT("phase"), Planet.InitialPhaseDeg, 0.f);
		TestEqual(TEXT("orbital speed"), Planet.OrbitalSpeedDegS, 30.f);
		TestEqual(TEXT("spin speed"), Planet.SpinSpeedDegS, 90.f);
		TestEqual(TEXT("scale"), Planet.Scale, 1.f);
		TestEqual(TEXT("collision scale"), Planet.CollisionScale, 1.f);
		TestEqual(TEXT("spin axis"), Planet.SpinAxis, FVector::UpVector);
		const FStarDefinition Star;
		TestTrue(TEXT("identity transform"), Star.InitialTransform.Equals(FTransform::Identity));
		TestEqual(TEXT("star scale"), Star.Scale, 1.f);
		const FOrbitDefinition Orbit;
		TestEqual(TEXT("circle"), Orbit.Shape, EStellarOrbitShape::Circle);
		TestEqual(TEXT("major axis"), Orbit.SemiMajorAxis, 5000.f);
		TestEqual(TEXT("minor axis"), Orbit.SemiMinorAxis, 5000.f);
	});

	It("lists the visuals of the planet classes once for the VisualId dropdown", [this]()
	{
		FStellarScopedPlanetVisual PlanetVisual(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		PlanetVisual.Visual->Visuals.AddDefaulted_GetRef().DisplayName = TEXT("Second");
		PlanetVisual.Visual->AssignMissingIds();
		TestTrue(TEXT("no planet class, no options"), Definition->GetVisualIdOptions().IsEmpty());
		Definition->Planets.SetNum(3);
		Definition->Planets[0].PlanetClass = APlanet::StaticClass();
		Definition->Planets[1].PlanetClass = APlanet::StaticClass();
		const TArray<FPropertyTextFName> Options = Definition->GetVisualIdOptions();
		if (!TestEqual(TEXT("one entry per visual of the shared definition"), Options.Num(), 2)) return;
		TestEqual(TEXT("first id"), Options[0].ValueString, FName(TEXT("visual-0")));
		TestEqual(TEXT("second label"), Options[1].DisplayName.ToString(), FString(TEXT("visual-1 (Second)")));
	});

	It("uses the smallest free suffix within each prefix", [this]()
	{
		const TSet<FName> Existing = {FName(TEXT("orbit-0")), FName(TEXT("orbit-2"))};
		TestEqual(TEXT("gap"), StellarIds::NextFreeId(TEXT("orbit"), Existing), FName(TEXT("orbit-1")));
		TestEqual(TEXT("empty"), StellarIds::NextFreeId(TEXT("orbit"), {}), FName(TEXT("orbit-0")));
		TestEqual(TEXT("separate prefix"), StellarIds::NextFreeId(TEXT("star"), Existing), FName(TEXT("star-0")));
	});

	It("repairs missing and duplicate ids without taking a later identity", [this]()
	{
		Definition->Orbits.SetNum(3);
		Definition->Orbits[1].OrbitId = FName(TEXT("orbit-0"));
		Definition->Orbits[2].OrbitId = FName(TEXT("orbit-0"));
		Definition->Stars.SetNum(3);
		Definition->Stars[1].StarId = FName(TEXT("star-0"));
		Definition->Stars[2].StarId = FName(TEXT("star-0"));
		Definition->Planets.SetNum(3);
		Definition->Planets[1].PlanetId = FName(TEXT("planet-0"));
		Definition->Planets[2].PlanetId = FName(TEXT("planet-0"));
		Definition->AssignMissingIds();
		TestEqual(TEXT("missing orbit"), Definition->Orbits[0].OrbitId, FName(TEXT("orbit-1")));
		TestEqual(TEXT("original orbit"), Definition->Orbits[1].OrbitId, FName(TEXT("orbit-0")));
		TestEqual(TEXT("duplicate orbit"), Definition->Orbits[2].OrbitId, FName(TEXT("orbit-2")));
		TestEqual(TEXT("missing star"), Definition->Stars[0].StarId, FName(TEXT("star-1")));
		TestEqual(TEXT("original star"), Definition->Stars[1].StarId, FName(TEXT("star-0")));
		TestEqual(TEXT("duplicate star"), Definition->Stars[2].StarId, FName(TEXT("star-2")));
		TestEqual(TEXT("missing planet"), Definition->Planets[0].PlanetId, FName(TEXT("planet-1")));
		TestEqual(TEXT("original planet"), Definition->Planets[1].PlanetId, FName(TEXT("planet-0")));
		TestEqual(TEXT("duplicate planet"), Definition->Planets[2].PlanetId, FName(TEXT("planet-2")));
		TestEqual(TEXT("first orbit selected"), Definition->Planets[0].OrbitId, FName(TEXT("orbit-1")));
	});

	It("preserves surviving identities and references after deleting an orbit", [this]()
	{
		Definition->Orbits.SetNum(2);
		Definition->Orbits[0].OrbitId = FName(TEXT("orbit-1"));
		Definition->Orbits[1].OrbitId = FName(TEXT("orbit-0"));
		Definition->Planets.SetNum(2);
		Definition->Planets[1].OrbitId = FName(TEXT("orbit-0"));
		Definition->AssignMissingIds();
		Definition->Orbits.RemoveAt(1);
		Definition->AssignMissingIds();
		TestEqual(TEXT("surviving orbit"), Definition->Orbits[0].OrbitId, FName(TEXT("orbit-1")));
		TestEqual(TEXT("surviving planet"), Definition->Planets[0].PlanetId, FName(TEXT("planet-0")));
		TestEqual(TEXT("surviving reference"), Definition->Planets[0].OrbitId, FName(TEXT("orbit-1")));
		TestEqual(TEXT("deleted reference left for validation"), Definition->Planets[1].OrbitId, FName(TEXT("orbit-0")));
	});

	It("leaves an unbound planet unbound when no orbit exists", [this]()
	{
		Definition->Planets.AddDefaulted();
		Definition->AssignMissingIds();
		TestTrue(TEXT("no orbit"), Definition->Planets[0].OrbitId.IsNone());
		TestEqual(TEXT("planet id"), Definition->Planets[0].PlanetId, FName(TEXT("planet-0")));
	});

	It("returns ordered orbit values with shape and size labels through reflection", [this]()
	{
		Definition->Orbits.SetNum(2);
		Definition->Orbits[0].OrbitId = FName(TEXT("orbit-1"));
		Definition->Orbits[0].SemiMajorAxis = 10000.f;
		FOrbitDefinition& Ellipse = Definition->Orbits[1];
		Ellipse.OrbitId = FName(TEXT("orbit-0"));
		Ellipse.Shape = EStellarOrbitShape::Ellipse;
		Ellipse.SemiMajorAxis = 18000.f;
		Ellipse.SemiMinorAxis = 14000.f;
		UFunction* Function = Definition->FindFunction(GET_FUNCTION_NAME_CHECKED(UStellarSystemDefinition, GetOrbitIdOptions));
		if (!TestNotNull(TEXT("reflected options provider"), Function))
		{
			return;
		}
		struct FOptionsParameters { TArray<FPropertyTextFName> ReturnValue; } Parameters;
		Definition->ProcessEvent(Function, &Parameters);
		if (!TestEqual(TEXT("option count"), Parameters.ReturnValue.Num(), 2))
		{
			return;
		}
		TestEqual(TEXT("first value"), Parameters.ReturnValue[0].ValueString, FName(TEXT("orbit-1")));
		TestEqual(TEXT("second value"), Parameters.ReturnValue[1].ValueString, FName(TEXT("orbit-0")));
		TestEqual(TEXT("circle label"), Parameters.ReturnValue[0].DisplayName.ToString(), FString(TEXT("orbit-1 (Circle 10000)")));
		TestEqual(TEXT("ellipse label"), Parameters.ReturnValue[1].DisplayName.ToString(), FString(TEXT("orbit-0 (Ellipse 18000 \u00d7 14000)")));
	});

#if WITH_EDITOR
	It("exposes readonly ids and an editable orbit dropdown", [this]()
	{
		const FProperty* StarId = FindFieldChecked<FProperty>(FStarDefinition::StaticStruct(), GET_MEMBER_NAME_CHECKED(FStarDefinition, StarId));
		const FProperty* OrbitId = FindFieldChecked<FProperty>(FOrbitDefinition::StaticStruct(), GET_MEMBER_NAME_CHECKED(FOrbitDefinition, OrbitId));
		const FProperty* PlanetId = FindFieldChecked<FProperty>(FPlanetDefinition::StaticStruct(), GET_MEMBER_NAME_CHECKED(FPlanetDefinition, PlanetId));
		for (const FProperty* Id : {StarId, OrbitId, PlanetId})
		{
			TestTrue(TEXT("visible"), Id->HasAnyPropertyFlags(CPF_Edit));
			TestTrue(TEXT("readonly"), Id->HasAnyPropertyFlags(CPF_EditConst));
		}
		const FProperty* PlanetOrbit = FindFieldChecked<FProperty>(FPlanetDefinition::StaticStruct(), GET_MEMBER_NAME_CHECKED(FPlanetDefinition, OrbitId));
		TestFalse(TEXT("orbit reference editable"), PlanetOrbit->HasAnyPropertyFlags(CPF_EditConst));
		TestEqual(TEXT("dropdown provider"), PlanetOrbit->GetMetaData(TEXT("GetOptions")), FString(TEXT("GetOrbitIdOptions")));
	});

	It("assigns ids on committed edits and repairs an array duplicate", [this]()
	{
		FProperty* OrbitsProperty = FindFieldChecked<FProperty>(UStellarSystemDefinition::StaticClass(), GET_MEMBER_NAME_CHECKED(UStellarSystemDefinition, Orbits));
		FEditPropertyChain Chain;
		Chain.AddHead(OrbitsProperty);
		auto SendEdit = [&](EPropertyChangeType::Type ChangeType)
		{
			FPropertyChangedEvent PropertyEvent(OrbitsProperty, ChangeType);
			FPropertyChangedChainEvent Event(Chain, PropertyEvent);
			Definition->PostEditChangeChainProperty(Event);
		};
		Definition->Orbits.AddDefaulted();
		SendEdit(EPropertyChangeType::Interactive);
		TestTrue(TEXT("interactive edit deferred"), Definition->Orbits[0].OrbitId.IsNone());
		SendEdit(EPropertyChangeType::ArrayAdd);
		TestEqual(TEXT("added orbit"), Definition->Orbits[0].OrbitId, FName(TEXT("orbit-0")));
		const FOrbitDefinition Copy = Definition->Orbits[0];
		Definition->Orbits.Add(Copy);
		SendEdit(EPropertyChangeType::Duplicate);
		TestEqual(TEXT("original unchanged"), Definition->Orbits[0].OrbitId, FName(TEXT("orbit-0")));
		TestEqual(TEXT("copy reassigned"), Definition->Orbits[1].OrbitId, FName(TEXT("orbit-1")));
	});
#endif
}

#endif
