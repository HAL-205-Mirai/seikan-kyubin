#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StarLight.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

namespace StarLightTest
{
	constexpr int32 SunDirectionIndex = 4;
	constexpr int32 SunIlluminanceIndex = 8;

	FVector CustomDataVector(const UPrimitiveComponent& Component, int32 Index)
	{
		const TArray<float>& Data = Component.GetCustomPrimitiveData().Data;
		return Data.Num() >= Index + 3 ? FVector(Data[Index], Data[Index + 1], Data[Index + 2]) : FVector::ZeroVector;
	}
}

BEGIN_DEFINE_SPEC(FStellarStarLightSpec, "SKKB.Stellar.StarLight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
END_DEFINE_SPEC(FStellarStarLightSpec)

void FStellarStarLightSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	});

	AfterEach([this]()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		World = nullptr;
	});

	It("points one star's sun from the planet to the star and keeps its illuminance", [this]()
	{
		const FStarLightSource Star{FVector(1000, 0, 0), FVector(3, 2, 1)};
		const FPlanetSunLight Sun = StarLightMath::CombinedSunLight(FVector(1000, -500, 0), {Star});
		TestTrue(TEXT("direction"), Sun.Direction.Equals(FVector::RightVector, 1e-4));
		TestTrue(TEXT("illuminance"), Sun.Illuminance.Equals(Star.Illuminance));
	});

	It("weights two stars' directions by luminance and adds their illuminances", [this]()
	{
		const FStarLightSource Bright{FVector(100, 0, 0), FVector(3.0)};
		const FStarLightSource Dim{FVector(0, 100, 0), FVector(1.0)};
		const FPlanetSunLight Sun = StarLightMath::CombinedSunLight(FVector::ZeroVector, {Bright, Dim});
		TestTrue(TEXT("direction"), Sun.Direction.Equals(FVector(3, 1, 0).GetSafeNormal(), 1e-4));
		TestTrue(TEXT("illuminance"), Sun.Illuminance.Equals(FVector(4.0)));
	});

	It("gives no sun without a star", [this]()
	{
		const FPlanetSunLight Sun = StarLightMath::CombinedSunLight(FVector::ZeroVector, {});
		TestEqual(TEXT("direction"), Sun.Direction, FVector::ZeroVector);
		TestEqual(TEXT("illuminance"), Sun.Illuminance, FVector::ZeroVector);
	});

	It("fades a star's light as pow(1 - (d/r)^2, exponent) and gives none at or past the radius", [this]()
	{
		const FStarLightSource Star{FVector(100, 0, 0), FVector(3, 2, 1)};
		TestTrue(TEXT("half the radius, exponent 1"),
			StarLightMath::AttenuatedIlluminance(Star, 1000.f, 1.f, FVector(600, 0, 0)).Equals(FVector(2.25, 1.5, 0.75), 1e-4));
		TestTrue(TEXT("half the radius, exponent 2"),
			StarLightMath::AttenuatedIlluminance(Star, 1000.f, 2.f, FVector(100, 500, 0)).Equals(FVector(3, 2, 1) * 0.5625, 1e-4));
		TestTrue(TEXT("at the star"), StarLightMath::AttenuatedIlluminance(Star, 1000.f, 1.f, Star.Location).Equals(Star.Illuminance, 1e-4));
		TestEqual(TEXT("at the radius"), StarLightMath::AttenuatedIlluminance(Star, 1000.f, 1.f, FVector(1100, 0, 0)), FVector::ZeroVector);
		TestEqual(TEXT("past the radius"), StarLightMath::AttenuatedIlluminance(Star, 1000.f, 1.f, FVector(5000, 0, 0)), FVector::ZeroVector);
	});

	It("gives the star's light at a location faded as its point light fades", [this]()
	{
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), FTransform(FVector(0, 0, 200)));
		FStarSpawnParams Params;
		Params.Light.Color = FLinearColor(1.f, 0.5f, 0.25f);
		Params.Light.Intensity = 2.f;
		Params.Light.AttenuationRadius = 1000.f;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(FTransform(FVector(0, 0, 200)));
		TestTrue(TEXT("half the radius away"), Star->GetIlluminanceAt(FVector(0, 500, 200)).Equals(FVector(1.5, 0.75, 0.375), 1e-4));
	});

	It("gives the star a point light with the system's values, which its own mesh does not block", [this]()
	{
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), FTransform::Identity);
		FStarSpawnParams Params;
		Params.Light.Color = FLinearColor(1.f, 0.5f, 0.25f);
		Params.Light.Intensity = 2.f;
		Params.Light.AttenuationRadius = 45000.f;
		Params.Light.bCastShadows = false;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(FTransform::Identity);
		const UPointLightComponent* Light = Star->FindComponentByClass<UPointLightComponent>();
		if (!TestNotNull(TEXT("light"), Light)) return;
		TestEqual(TEXT("intensity"), Light->Intensity, 2.f);
		TestTrue(TEXT("colour"), Light->GetLightColor().Equals(Params.Light.Color, 0.01f));
		TestEqual(TEXT("radius"), Light->AttenuationRadius, 45000.f);
		TestFalse(TEXT("shadows"), Light->CastShadows);
		TestFalse(TEXT("no inverse square falloff"), static_cast<bool>(Light->bUseInverseSquaredFalloff));
		TestEqual(TEXT("falloff exponent"), Light->LightFalloffExponent, 1.f);
		TestEqual(TEXT("mobility"), Light->Mobility.GetValue(), EComponentMobility::Movable);
		TestFalse(TEXT("mesh casts no shadow"), static_cast<bool>(Star->FindComponentByClass<UStaticMeshComponent>()->CastShadow));
	});

	It("writes the system's sun into each planet's custom primitive data", [this]()
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>();
		FStarDefinition& Star = Definition->Stars.AddDefaulted_GetRef();
		Star.StarClass = AStar::StaticClass();
		Star.InitialTransform = FTransform(FVector(0, 400, 0));
		Star.Light.Color = FLinearColor(1.f, 0.5f, 0.25f);
		Star.Light.Intensity = 2.f;
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();

		const FTransform SystemTransform(FVector(10000, 0, 0));
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), SystemTransform);
		System->Definition = Definition;
		System->FinishSpawning(SystemTransform);
		System->RebuildBodies();
		const APlanet* Planet = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("planet"), Planet)) return;
		const FVector ToStar = (FVector(10000, 400, 0) - Planet->GetActorLocation()).GetSafeNormal();
		const UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>();
		TestTrue(TEXT("direction"), StarLightTest::CustomDataVector(*Mesh, StarLightTest::SunDirectionIndex).Equals(ToStar, 1e-4));
		TestTrue(TEXT("illuminance"),
			StarLightTest::CustomDataVector(*Mesh, StarLightTest::SunIlluminanceIndex).Equals(FVector(2.0, 1.0, 0.5), 1e-4));
	});

	It("turns a still planet's sun towards an orbiting star", [this]()
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>();
		FStarDefinition& Star = Definition->Stars.AddDefaulted_GetRef();
		Star.StarClass = AStar::StaticClass();
		Star.InitialTransform = FTransform(FVector(0, 400, 0));
		Star.Motion.OrbitalSpeedDegS = 90.f;
		Definition->Orbits.AddDefaulted();
		FPlanetDefinition& PlanetEntry = Definition->Planets.AddDefaulted_GetRef();
		PlanetEntry.PlanetClass = APlanet::StaticClass();
		PlanetEntry.OrbitalSpeedDegS = 0.f;
		PlanetEntry.SpinSpeedDegS = 0.f;
		Definition->AssignMissingIds();

		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), FTransform::Identity);
		System->Definition = Definition;
		System->FinishSpawning(FTransform::Identity);
		System->RebuildBodies();
		AStar* StarActor = System->FindStar(TEXT("star-0"));
		APlanet* Planet = System->FindPlanet(TEXT("planet-0"));
		if (!TestNotNull(TEXT("star"), StarActor) || !TestNotNull(TEXT("planet"), Planet)) return;
		StarActor->DispatchBeginPlay();
		Planet->DispatchBeginPlay();
		TestTrue(TEXT("still planet ticks for the light"), Planet->IsActorTickEnabled());
		StarActor->Tick(1.f);
		Planet->Tick(1.f);
		const FVector ToStar = (FVector(-400, 0, 0) - Planet->GetActorLocation()).GetSafeNormal();
		const UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>();
		TestTrue(TEXT("direction"), StarLightTest::CustomDataVector(*Mesh, StarLightTest::SunDirectionIndex).Equals(ToStar, 1e-4));
	});
}

#endif
