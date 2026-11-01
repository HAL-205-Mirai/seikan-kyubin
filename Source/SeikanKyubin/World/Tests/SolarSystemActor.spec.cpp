#include "Misc/AutomationTest.h"

#include "Algo/Reverse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/Package.h"
#include "World/OrbitActor.h"
#include "World/PlanetActor.h"
#include "World/SolarSystemActor.h"
#include "World/SolarSystemLayout.h"
#include "World/SolarSystemPreset.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSolarSystemActorSpec, "FCS.World.SolarSystemActor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr double PositionTolerance = 1.0;
	static constexpr int32 PlanetCount = 10;
	static constexpr int32 OrbitSegmentCount = 256;
	static constexpr float BodyVisualRadius = 400.f;
	static constexpr float BodyCollisionRadius = 400.f;
	static constexpr uint32 LayoutSeed = 12345;

	/** The radii of the scene, written on each orbit directly instead of being generated. */
	static constexpr float RingRadii[PlanetCount] = {
		2400.f, 4000.f, 5800.f, 7800.f, 10000.f, 12400.f, 15000.f, 17800.f, 20800.f, 24000.f};

	UWorld* TestWorld = nullptr;

	static FName OrbitId(int32 Index)
	{
		return FName(*FString::Printf(TEXT("orbit-%d"), Index));
	}

	static FName PlanetId(int32 Index)
	{
		return FName(*FString::Printf(TEXT("planet-%d"), Index));
	}

	static FName StarId()
	{
		return FName(TEXT("star"));
	}

	/** A distinct tilt per ring, so the assembly is not accidentally all in one plane. */
	static FVector OrbitNormalAt(int32 Index)
	{
		return FVector(0.15f * Index, 0.25f * (Index % 3), 1.0f).GetSafeNormal();
	}

	static float AngleDegreesAt(int32 Index)
	{
		return 12.f + 33.f * static_cast<float>(Index);
	}

	static FLinearColor PlanetColorAt(int32 Index)
	{
		return FLinearColor(0.1f * (Index + 1), 0.5f, 0.95f - 0.05f * Index);
	}

	/**
	 * An authored ring colour. Its RGB and its opacity both differ from the shared default tone, so a
	 * test that leaves the default in place cannot pass by matching this fixture.
	 */
	static FLinearColor RingColor()
	{
		return FLinearColor(0.2f, 0.4f, 0.6f, 1.0f);
	}

	/** The golden layout the scene was built from: the expected positions live here, not in the actor. */
	static TArray<FPlanetLayout> GeneratedLayout()
	{
		return SolarSystemLayout::GenerateSolarSystemLayout(
			GetDefault<USolarSystemPreset>()->GeneratorDefaults, LayoutSeed);
	}

	static void WriteOrbit(AOrbitActor& Orbit, int32 Index)
	{
		Orbit.SetOrbit(RingRadii[Index], OrbitNormalAt(Index));
		Orbit.LineColor = RingColor();
		Orbit.LineSegments = OrbitSegmentCount;
		Orbit.bDrawLines = true;
		Orbit.SourceOrbitId = OrbitId(Index);
	}

	static void WritePlanet(APlanetActor& Planet, int32 Index, AOrbitActor* Orbit)
	{
		Planet.Orbit = Orbit;
		Planet.SourceOrbitId = OrbitId(Index);
		Planet.SourcePlanetId = PlanetId(Index);
		Planet.OrbitAngleDegrees = AngleDegreesAt(Index);
		Planet.VisualRadius = BodyVisualRadius;
		Planet.CollisionRadius = BodyCollisionRadius;
		Planet.Color = PlanetColorAt(Index);
	}

	static void WriteGeneratedOrbit(AOrbitActor& Orbit, const FPlanetLayout& Record)
	{
		Orbit.SetOrbit(Record.OrbitRadius, Record.OrbitNormal);
		Orbit.LineColor = RingColor();
		Orbit.LineSegments = OrbitSegmentCount;
		Orbit.bDrawLines = true;
		Orbit.SourceOrbitId = FName(*Record.Id);
	}

	static void WriteGeneratedPlanet(APlanetActor& Planet, const FPlanetLayout& Record, AOrbitActor* Orbit)
	{
		Planet.Orbit = Orbit;
		Planet.SourceOrbitId = FName(*Record.Id);
		Planet.SourcePlanetId = FName(*Record.Id);
		Planet.OrbitAngleDegrees = Record.OrbitAngleDegrees;
		Planet.VisualRadius = Record.VisualRadius;
		Planet.CollisionRadius = Record.CollisionRadius;
		Planet.Color = Record.Color;
	}

	/** The mesh scale ApplyGlow() derives for a shell, from the shell's own mesh bounds. */
	static float ExpectedGlowScale(const UStaticMeshComponent* Shell, float BodyRadius, float Extent)
	{
		const UStaticMesh* Mesh = Shell ? Shell->GetStaticMesh() : nullptr;
		const float MeshRadius = Mesh ? static_cast<float>(Mesh->GetBounds().SphereRadius) : 0.0f;
		return MeshRadius > 0.0f ? BodyRadius * Extent / MeshRadius : 0.0f;
	}

	ASolarSystemActor* BeginTestWorld()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		WorldContext.SetCurrentWorld(TestWorld);
		// Construction waits until the assembly is written: an incomplete layout reports a warning.
		return TestWorld->SpawnActorDeferred<ASolarSystemActor>(ASolarSystemActor::StaticClass(), FTransform::Identity);
	}

	/**
	 * The actor assembly the level has: one system actor at the origin, ten orbits, ten planets and
	 * the star attached to it. Every relation is authored here, so nothing depends on array order.
	 */
	ASolarSystemActor* BuildLevelAssembly()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (!System)
		{
			return nullptr;
		}

		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			AOrbitActor* Orbit = TestWorld->SpawnActor<AOrbitActor>();
			Orbit->AttachToActor(System, FAttachmentTransformRules::KeepRelativeTransform);
			WriteOrbit(*Orbit, Index);
			System->Orbits.Add(Orbit);

			APlanetActor* Planet = TestWorld->SpawnActor<APlanetActor>();
			Planet->AttachToActor(System, FAttachmentTransformRules::KeepRelativeTransform);
			WritePlanet(*Planet, Index, Orbit);
			System->Planets.Add(Planet);
		}

		APlanetActor* Star = TestWorld->SpawnActor<APlanetActor>();
		Star->AttachToActor(System, FAttachmentTransformRules::KeepRelativeTransform);
		Star->SourcePlanetId = StarId();
		System->Star = Star;

		System->FinishSpawning(FTransform::Identity);
		System->Rebuild();
		return System;
	}

	/**
	 * The same assembly with the generator's own values written onto the actors, so the expected
	 * positions come from the golden layout instead of from the orbit math the actors also use.
	 */
	ASolarSystemActor* BuildGeneratedAssembly()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (!System)
		{
			return nullptr;
		}

		for (const FPlanetLayout& Record : GeneratedLayout())
		{
			AOrbitActor* Orbit = TestWorld->SpawnActor<AOrbitActor>();
			Orbit->AttachToActor(System, FAttachmentTransformRules::KeepRelativeTransform);
			WriteGeneratedOrbit(*Orbit, Record);
			System->Orbits.Add(Orbit);

			APlanetActor* Planet = TestWorld->SpawnActor<APlanetActor>();
			Planet->AttachToActor(System, FAttachmentTransformRules::KeepRelativeTransform);
			WriteGeneratedPlanet(*Planet, Record, Orbit);
			System->Planets.Add(Planet);
		}

		APlanetActor* Star = TestWorld->SpawnActor<APlanetActor>();
		Star->AttachToActor(System, FAttachmentTransformRules::KeepRelativeTransform);
		Star->SourcePlanetId = StarId();
		System->Star = Star;

		System->FinishSpawning(FTransform::Identity);
		System->Rebuild();
		return System;
	}

	/** A preset that matches the assembly above by id, so ResetToPreset() can restore it. */
	USolarSystemPreset* BuildPreset()
	{
		USolarSystemPreset* Preset = NewObject<USolarSystemPreset>(GetTransientPackage());

		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			FOrbitPreset& OrbitPreset = Preset->Orbits.AddDefaulted_GetRef();
			OrbitPreset.OrbitId = OrbitId(Index);
			OrbitPreset.Radius = RingRadii[Index];
			OrbitPreset.Normal = OrbitNormalAt(Index);
			OrbitPreset.LineColor = RingColor();
			OrbitPreset.LineSegments = OrbitSegmentCount;
			OrbitPreset.bDrawLines = true;

			FPlanetPreset& PlanetPreset = Preset->Planets.AddDefaulted_GetRef();
			PlanetPreset.Body.BodyId = PlanetId(Index);
			PlanetPreset.Body.VisualRadius = BodyVisualRadius;
			PlanetPreset.Body.CollisionRadius = BodyCollisionRadius;
			PlanetPreset.Body.Color = PlanetColorAt(Index);
			PlanetPreset.Body.bIsStar = false;
			PlanetPreset.OrbitId = OrbitId(Index);
			PlanetPreset.InitialAngleDegrees = AngleDegreesAt(Index);
			PlanetPreset.OrbitalSpeedDegreesPerSecond = 0.f;
		}

		Preset->CentralBody.BodyId = StarId();
		Preset->CentralBody.VisualRadius = BodyVisualRadius;
		Preset->CentralBody.CollisionRadius = BodyCollisionRadius;
		Preset->CentralBody.Color = FLinearColor::White;
		Preset->CentralBody.bIsStar = true;
		Preset->bDisableShipGravity = true;
		return Preset;
	}

	void DestroyLevelAssembly()
	{
		if (!TestWorld)
		{
			return;
		}
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
		TestWorld = nullptr;
	}

	int32 CountActorsInWorld() const
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(TestWorld); It; ++It)
		{
			++Count;
		}
		return Count;
	}

	TArray<FVector> PlanetLocations(const ASolarSystemActor* System) const
	{
		TArray<FVector> Locations;
		Locations.Reserve(PlanetCount);
		for (int32 Index = 0; Index < PlanetCount; ++Index)
		{
			Locations.Add(System->Planets[Index]->GetActorLocation());
		}
		return Locations;
	}

	const APlanetActor* FindPlanetBySourceId(const ASolarSystemActor* System, FName PlanetId) const
	{
		for (const TObjectPtr<APlanetActor>& Planet : System->Planets)
		{
			if (Planet && Planet->SourcePlanetId == PlanetId)
			{
				return Planet;
			}
		}
		return nullptr;
	}

	const AOrbitActor* FindOrbitBySourceId(const ASolarSystemActor* System, FName OrbitId) const
	{
		for (const TObjectPtr<AOrbitActor>& Orbit : System->Orbits)
		{
			if (Orbit && Orbit->SourceOrbitId == OrbitId)
			{
				return Orbit;
			}
		}
		return nullptr;
	}

END_DEFINE_SPEC(FSolarSystemActorSpec)

void FSolarSystemActorSpec::Define()
{
	It("places every planet at the point of its own orbit", [this]()
	{
		ASolarSystemActor* System = BuildGeneratedAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			const TArray<FPlanetLayout> Layout = GeneratedLayout();
			if (TestEqual(TEXT("layout count"), Layout.Num(), PlanetCount))
			{
				for (const FPlanetLayout& Record : Layout)
				{
					// The expectation is the generator's golden Position, so the assertion does not
					// repeat the orbit math the actors themselves run.
					const APlanetActor* Planet = FindPlanetBySourceId(System, FName(*Record.Id));
					if (!TestNotNull(*FString::Printf(TEXT("%s placed"), *Record.Id), Planet))
					{
						continue;
					}

					const FVector Location = Planet->GetActorLocation();
					TestTrue(*FString::Printf(TEXT("%s at %s, golden says %s"), *Record.Id, *Location.ToString(),
						*Record.Position.ToString()),
						Location.Equals(Record.Position, PositionTolerance));
					TestTrue(*FString::Printf(TEXT("%s at its orbit radius %.1f"), *Record.Id, Record.OrbitRadius),
						FMath::IsNearlyEqual(FVector::Dist(Location, Planet->Orbit->GetActorLocation()),
							Record.OrbitRadius, PositionTolerance));
				}
			}
		}
		DestroyLevelAssembly();
	});

	It("rebuilds derived state without spawning, keeps authored values and follows the system", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			const int32 ActorCountBefore = CountActorsInWorld();
			const FVector SystemOrigin = System->GetActorLocation();

			// Corrupt one derived transform, one authored radius and one orbit transform, so the
			// refresh cannot pass by doing nothing.
			System->Planets[4]->SetActorLocation(FVector(30000.0, 0.0, 0.0));
			System->Orbits[2]->OrbitRadius = 1.0f;
			System->Orbits[6]->SetActorRelativeLocation(FVector(1000.0, 0.0, 0.0));

			System->Rebuild();

			TestEqual(TEXT("actor count after the rebuild"), CountActorsInWorld(), ActorCountBefore);
			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				const APlanetActor* Planet = System->Planets[Index];
				TestTrue(*FString::Printf(TEXT("planet-%d back on its orbit"), Index),
					Planet->GetActorLocation().Equals(Planet->Orbit->GetPointAtAngle(Planet->OrbitAngleDegrees),
						PositionTolerance));
				TestEqual(*FString::Printf(TEXT("planet-%d angle unchanged by the rebuild"), Index),
					Planet->OrbitAngleDegrees, AngleDegreesAt(Index));
			}
			TestEqual(TEXT("the rebuild leaves the authored orbit radius alone"), System->Orbits[2]->OrbitRadius, 1.0f);

			// The preset is the only writer of authored values, so it restores what the rebuild keeps.
			System->Preset = BuildPreset();
			System->ResetToPreset();

			TestEqual(TEXT("orbit radius restored by the preset"), System->Orbits[2]->OrbitRadius, RingRadii[2]);
			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				TestEqual(*FString::Printf(TEXT("orbit-%d radius restored"), Index), System->Orbits[Index]->OrbitRadius,
					RingRadii[Index]);
				TestEqual(*FString::Printf(TEXT("planet-%d angle restored"), Index),
					System->Planets[Index]->OrbitAngleDegrees, AngleDegreesAt(Index));
			}

			const TArray<FVector> LocationsBeforeOffset = PlanetLocations(System);

			// The planets follow their orbit, not their previous position: an offset on the system
			// actor moves every planet by exactly that offset and must not change an angle.
			const FVector SystemOffset(5000.0, 0.0, 0.0);
			System->SetActorLocation(SystemOrigin + SystemOffset);
			System->Rebuild();

			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				const FVector Expected = LocationsBeforeOffset[Index] + SystemOffset;
				const FVector Location = System->Planets[Index]->GetActorLocation();
				TestTrue(
					*FString::Printf(TEXT("planet-%d at %s after the offset, expected %s"), Index,
						*Location.ToString(), *Expected.ToString()),
					Location.Equals(Expected, PositionTolerance));
				TestEqual(*FString::Printf(TEXT("planet-%d angle unchanged by the offset"), Index),
					System->Planets[Index]->OrbitAngleDegrees, AngleDegreesAt(Index));
			}
			TestTrue(TEXT("star moved with the system actor"),
				System->Star->GetActorLocation().Equals(System->GetActorLocation(), PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("reports a planet that reaches past the world boundary", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// One problem, so the report is exactly one boundary line and one summary line.
			AddExpectedMessagePlain(TEXT("beyond the world boundary"), EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("problems in"), EAutomationExpectedMessageFlags::Contains, 1);

			const float Boundary = GetDefault<USolarSystemPreset>()->GeneratorDefaults.WorldBoundary;
			System->Orbits[9]->OrbitRadius = Boundary;

			System->ValidateSystem();

			System->Orbits[9]->OrbitRadius = -Boundary;
			AddExpectedMessagePlain(TEXT("no problems found"), EAutomationExpectedMessageFlags::Contains, 1);
			System->ValidateSystem();
		}
		DestroyLevelAssembly();
	});

	It("keeps the star's authored radii when a preset is assigned and the system is rebuilt", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			System->Preset = BuildPreset();

			// A preset that differs from the authored star, so a refresh that wrote preset radii
			// again would be visible instead of matching by accident.
			const float StarVisualRadius = 777.f;
			const float StarCollisionRadius = 888.f;
			System->Star->VisualRadius = StarVisualRadius;
			System->Star->CollisionRadius = StarCollisionRadius;

			System->Rebuild();

			TestEqual(TEXT("star visual radius kept"), System->Star->VisualRadius, StarVisualRadius);
			TestEqual(TEXT("star collision radius kept"), System->Star->CollisionRadius, StarCollisionRadius);

			// The preset workflow is the only writer, so it is what restores the preset values.
			System->ResetToPreset();

			TestEqual(TEXT("star visual radius restored by the preset"), System->Star->VisualRadius,
				System->Preset->CentralBody.VisualRadius);
			TestEqual(TEXT("star collision radius restored by the preset"), System->Star->CollisionRadius,
				System->Preset->CentralBody.CollisionRadius);
		}
		DestroyLevelAssembly();
	});

	It("clears the star flag from the body that stopped being the star", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* OldStar = System->Star;
			TestTrue(TEXT("the first body is the star"), OldStar->bIsStar);

			System->Star = System->Planets[5];
			System->Rebuild();

			TestFalse(TEXT("the old star lost the flag"), OldStar->bIsStar);
			TestTrue(TEXT("the new star carries the flag"), System->Planets[5]->bIsStar);
			TestFalse(TEXT("no other planet is marked"), System->Planets[0]->bIsStar);

			const UMaterialInterface* OldStarMaterial = OldStar->Body->GetMaterial(0);
			TestTrue(TEXT("the old star is no longer drawn with the star material"),
				!OldStarMaterial || !OldStarMaterial->GetPathName().Contains(TEXT("MI_Star")));
		}
		DestroyLevelAssembly();
	});

	It("clears the star flag when the assembly loses its star", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* OldStar = System->Star;
			TestTrue(TEXT("the body starts as the star"), OldStar->bIsStar);

			AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
			System->Star = nullptr;
			System->Rebuild();

			TestFalse(TEXT("the flag is cleared without a complete layout"), OldStar->bIsStar);
		}
		DestroyLevelAssembly();
	});

	It("detaches the star from its orbit when the preset writes the central body", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// A planet repointed as the star keeps its orbit parent unless the preset write syncs it.
			APlanetActor* NewStar = System->Planets[4];
			AOrbitActor* StarOrbit = NewStar->Orbit;
			System->Star = NewStar;
			System->Preset = BuildPreset();

			// The system actor sits off the world origin, so the origin assertions below can tell the
			// system origin from the world origin.
			const FVector SystemLocation(5000.0, -3000.0, 250.0);
			System->SetActorLocation(SystemLocation);

			System->ApplyPreset();

			TestNull(TEXT("central body orbit"), System->Star->Orbit);
			TestFalse(TEXT("the star is no longer parented to an orbit"),
				System->Star->GetAttachParentActor() == StarOrbit);
			TestTrue(TEXT("the star sits at the system origin"),
				System->Star->GetActorLocation().Equals(System->GetActorLocation(), PositionTolerance));

			// The cleared reference returns the body to the system actor, so a moved system still
			// carries its star instead of leaving it behind at the world origin.
			System->SetActorLocation(SystemLocation + FVector(0.0, 4000.0, 1000.0));
			System->Rebuild();

			TestTrue(TEXT("the star still follows the system actor"),
				System->Star->GetActorLocation().Equals(System->GetActorLocation(), PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("draws one ring per orbit with the authored segment count and bounds it to the orbit radius", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				const AOrbitActor* Orbit = System->Orbits[Index];
				TestEqual(*FString::Printf(TEXT("orbit-%d authored segment count"), Index), Orbit->LineSegments,
					OrbitSegmentCount);
				TestEqual(*FString::Printf(TEXT("orbit-%d drawn segment count"), Index), Orbit->GetOrbitLineCount(),
					Orbit->LineSegments);

				const float BoundsRadius = Orbit->GetOrbitBoundsRadius();
				TestTrue(
					*FString::Printf(TEXT("orbit-%d bounds radius %.1f covers radius %.1f"), Index, BoundsRadius,
						Orbit->OrbitRadius),
					BoundsRadius >= Orbit->OrbitRadius - PositionTolerance);
			}

			// The tone the actor ships with: #FFFFFF73, white at the shared 115/255 opacity. The sRGB
			// table maps 0xFF to exactly 1, so the channels are asserted as plain white.
			const AOrbitActor* DefaultOrbit = TestWorld->SpawnActor<AOrbitActor>();
			if (TestNotNull(TEXT("orbit actor with the default ring colour"), DefaultOrbit))
			{
				TestEqual(TEXT("default ring red"), DefaultOrbit->LineColor.R, 1.0f, 1.0e-4f);
				TestEqual(TEXT("default ring green"), DefaultOrbit->LineColor.G, 1.0f, 1.0e-4f);
				TestEqual(TEXT("default ring blue"), DefaultOrbit->LineColor.B, 1.0f, 1.0e-4f);
				TestEqual(TEXT("default ring alpha"), DefaultOrbit->LineColor.A, 115.f / 255.f, 1.0e-4f);
			}

			// A second pass must flush the batch: BatchedLines accumulates otherwise.
			System->Rebuild();
			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				TestEqual(*FString::Printf(TEXT("orbit-%d segment count after a second rebuild"), Index),
					System->Orbits[Index]->GetOrbitLineCount(), System->Orbits[Index]->LineSegments);
			}
		}
		DestroyLevelAssembly();
	});

	It("touches nothing and logs one warning when a planet has no orbit", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			const TArray<FVector> LocationsBefore = PlanetLocations(System);
			const FVector StarBefore = System->Star->GetActorLocation();

			System->Planets[3]->Orbit = nullptr;
			AddExpectedMessagePlain(TEXT("Nothing was updated"), EAutomationExpectedMessageFlags::Contains, 1);
			System->Rebuild();

			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				TestTrue(
					*FString::Printf(TEXT("planet-%d untouched"), Index),
					System->Planets[Index]->GetActorLocation().Equals(LocationsBefore[Index], 0.0));
			}
			TestTrue(TEXT("star untouched"), System->Star->GetActorLocation().Equals(StarBefore, 0.0));
		}
		DestroyLevelAssembly();
	});

	It("places the star at the system origin with the star material", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			const APlanetActor* Star = System->Star;
			TestNull(TEXT("star orbit"), Star->Orbit);
			TestTrue(TEXT("star flag"), Star->bIsStar);
			TestTrue(TEXT("star at the system origin"), Star->GetActorLocation().IsNearlyZero(0.0));

			const UMaterialInterface* StarMaterial = Star->Body->GetMaterial(0);
			if (TestNotNull(TEXT("star material"), StarMaterial))
			{
				TestTrue(
					*FString::Printf(TEXT("star material asset %s"), *StarMaterial->GetPathName()),
					StarMaterial->GetPathName().Contains(TEXT("MI_Star")));
			}

			// The planet path is the colour instance, so the two material choices stay distinguishable.
			const UMaterialInterface* PlanetMaterial = System->Planets[0]->Body->GetMaterial(0);
			TestTrue(TEXT("planet material is the colour instance, not the star material"),
				PlanetMaterial && PlanetMaterial != StarMaterial);
		}
		DestroyLevelAssembly();
	});

	It("keeps every planet in place when the planet array is reordered", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			const TArray<FVector> LocationsBefore = PlanetLocations(System);

			// The capture has to follow the actors through the reordering, not the array indices.
			TArray<FVector> ReorderedLocations = LocationsBefore;
			Algo::Reverse(System->Planets);
			Algo::Reverse(ReorderedLocations);

			System->Rebuild();

			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				const FVector Location = System->Planets[Index]->GetActorLocation();
				TestTrue(
					*FString::Printf(TEXT("planet at index %d stayed at %s, got %s"), Index,
						*ReorderedLocations[Index].ToString(), *Location.ToString()),
					Location.Equals(ReorderedLocations[Index], PositionTolerance));
			}
		}
		DestroyLevelAssembly();
	});

	It("keeps each planet's own angle when two planets share an orbit", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			AOrbitActor* SharedOrbit = System->Orbits[0];
			const float FirstAngle = System->Planets[0]->OrbitAngleDegrees;
			const float SecondAngle = 200.f;

			APlanetActor* Second = TestWorld->SpawnActor<APlanetActor>();
			Second->Orbit = SharedOrbit;
			Second->SourceOrbitId = SharedOrbit->SourceOrbitId;
			Second->SourcePlanetId = FName(TEXT("planet-shared"));
			Second->OrbitAngleDegrees = SecondAngle;
			System->Planets.Add(Second);

			System->Rebuild();

			TestEqual(TEXT("first angle kept"), System->Planets[0]->OrbitAngleDegrees, FirstAngle);
			TestEqual(TEXT("second angle kept"), Second->OrbitAngleDegrees, SecondAngle);

			const FVector FirstLocation = System->Planets[0]->GetActorLocation();
			const FVector SecondLocation = Second->GetActorLocation();
			TestTrue(TEXT("first body on the shared ring"),
				FirstLocation.Equals(SharedOrbit->GetPointAtAngle(FirstAngle), PositionTolerance));
			TestTrue(TEXT("second body on the shared ring"),
				SecondLocation.Equals(SharedOrbit->GetPointAtAngle(SecondAngle), PositionTolerance));
			TestFalse(TEXT("the two bodies do not stack"), FirstLocation.Equals(SecondLocation, PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("keeps the authored transform of a planet that is not constrained to its orbit", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[5];
			const float AngleBefore = Planet->OrbitAngleDegrees;
			const FVector FreeLocation = Planet->Orbit->GetActorLocation() + FVector(0.0, 500.0, 3000.0);

			Planet->bConstrainToOrbit = false;
			Planet->SetActorLocation(FreeLocation);
			System->Rebuild();

			TestTrue(TEXT("free body stays where the author put it"),
				Planet->GetActorLocation().Equals(FreeLocation, PositionTolerance));
			TestEqual(TEXT("free body keeps its angle"), Planet->OrbitAngleDegrees, AngleBefore);
		}
		DestroyLevelAssembly();
	});

	It("clamps a negative orbit radius so the body stays at the centre", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			AOrbitActor* Orbit = System->Orbits[2];
			Orbit->OrbitRadius = -RingRadii[2];
			System->Rebuild();

			const APlanetActor* Planet = System->Planets[2];
			TestTrue(TEXT("a negative radius collapses the ring to its centre"),
				Planet->GetActorLocation().Equals(Orbit->GetActorLocation(), PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("moves its planets when an orbit is edited on its own", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			AOrbitActor* Orbit = System->Orbits[2];
			APlanetActor* Planet = System->Planets[2];

			// The level attaches a body to its ring through construction. This fixture writes the
			// orbit reference after the spawn, so the attachment is synced here.
			Planet->SyncParentToOrbit();

			// A Details edit of the ring reaches the orbit actor alone, with no system-level refresh.
			Orbit->OrbitRadius = RingRadii[2] * 2.f;
			Orbit->RefreshDerived();

			TestTrue(TEXT("the planet followed the edited ring"),
				Planet->GetActorLocation().Equals(Orbit->GetPointAtAngle(Planet->OrbitAngleDegrees),
					PositionTolerance));
			TestTrue(TEXT("the planet sits on the new radius"),
				FMath::IsNearlyEqual(FVector::Dist(Planet->GetActorLocation(), Orbit->GetActorLocation()),
					Orbit->OrbitRadius, PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("keeps a free body in place across repeated refreshes and without an orbit", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[5];
			const float AngleBefore = Planet->OrbitAngleDegrees;
			const FVector FreeLocation(1500.0, -2400.0, 700.0);

			Planet->bConstrainToOrbit = false;
			Planet->SetActorLocation(FreeLocation);

			System->Rebuild();
			TestTrue(TEXT("free body placed by the author"),
				Planet->GetActorLocation().Equals(FreeLocation, PositionTolerance));

			// A second pass reads the persisted marker, so it must not pull the body back either.
			Planet->RefreshDerived();
			TestTrue(TEXT("free body after a second refresh"),
				Planet->GetActorLocation().Equals(FreeLocation, PositionTolerance));

			System->Rebuild();
			TestTrue(TEXT("free body after a second rebuild"),
				Planet->GetActorLocation().Equals(FreeLocation, PositionTolerance));
			TestEqual(TEXT("free body keeps its angle"), Planet->OrbitAngleDegrees, AngleBefore);

			// The same rule holds for a free body whose orbit reference was cleared.
			APlanetActor* Lone = System->Planets[6];
			const FVector LoneLocation(900.0, 900.0, -400.0);
			Lone->bConstrainToOrbit = false;
			Lone->Orbit = nullptr;
			Lone->SetActorLocation(LoneLocation);
			Lone->RefreshDerived();

			TestTrue(TEXT("free body without an orbit keeps its transform"),
				Lone->GetActorLocation().Equals(LoneLocation, PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("advances a constrained body by its orbital speed when ticked", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[0];
			Planet->OrbitalSpeedDegreesPerSecond = 90.f;
			Planet->RefreshDerived();

			static_cast<AActor*>(Planet)->Tick(1.0);

			const float ExpectedAngle = Planet->OrbitAngleDegrees + 90.f;
			TestTrue(TEXT("the body moved by one second of its speed"),
				Planet->GetActorLocation().Equals(Planet->Orbit->GetPointAtAngle(ExpectedAngle), PositionTolerance));
			TestEqual(TEXT("the authored angle is not advanced"), Planet->OrbitAngleDegrees, AngleDegreesAt(0));
		}
		DestroyLevelAssembly();
	});

	It("leaves a released body where it is when ticked", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[0];
			const FVector ReleasedLocation(1250.0, -2400.0, 600.0);
			Planet->OrbitalSpeedDegreesPerSecond = 90.f;
			Planet->bConstrainToOrbit = false;
			Planet->SetActorLocation(ReleasedLocation);
			Planet->RefreshDerived();

			static_cast<AActor*>(Planet)->Tick(1.0);

			TestTrue(TEXT("a released body is not pulled back by the tick"),
				Planet->GetActorLocation().Equals(ReleasedLocation, PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("keeps a moving body at its revolution angle across a rebuild", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[1];
			Planet->OrbitalSpeedDegreesPerSecond = 45.f;
			Planet->RefreshDerived();

			static_cast<AActor*>(Planet)->Tick(2.0);
			System->Rebuild();

			const float ExpectedAngle = Planet->OrbitAngleDegrees + 90.f;
			TestTrue(TEXT("the rebuild keeps the revolution angle"),
				Planet->GetActorLocation().Equals(Planet->Orbit->GetPointAtAngle(ExpectedAngle), PositionTolerance));
		}
		DestroyLevelAssembly();
	});

	It("applies the preset twice without creating a second set of actors", [this]()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// The assembly stays incomplete until the preset fills it.
			AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
			System->FinishSpawning(FTransform::Identity);
			System->Preset = BuildPreset();

			System->ApplyPreset();

			TestEqual(TEXT("orbit count after the first apply"), System->Orbits.Num(), PlanetCount);
			TestEqual(TEXT("planet count after the first apply"), System->Planets.Num(), PlanetCount);
			TestNotNull(TEXT("star created by the first apply"), System->Star.Get());

			const int32 ActorCountAfterFirstApply = CountActorsInWorld();

			System->ApplyPreset();

			TestEqual(TEXT("actor count after the second apply"), CountActorsInWorld(), ActorCountAfterFirstApply);
			TestEqual(TEXT("orbit count after the second apply"), System->Orbits.Num(), PlanetCount);
			TestEqual(TEXT("planet count after the second apply"), System->Planets.Num(), PlanetCount);

			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				const APlanetActor* Planet = System->Planets[Index];
				TestTrue(*FString::Printf(TEXT("preset planet-%d on its orbit"), Index),
					Planet->GetActorLocation().Equals(Planet->Orbit->GetPointAtAngle(Planet->OrbitAngleDegrees),
						PositionTolerance));
				TestEqual(*FString::Printf(TEXT("preset planet-%d angle"), Index), Planet->OrbitAngleDegrees,
					AngleDegreesAt(Index));
			}
		}
		DestroyLevelAssembly();
	});

	It("repairs a planet list that lost an actor when the preset is applied", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// A deleted actor leaves a null slot. The surviving planets must still be refreshed, and
			// the preset write is what repairs the list.
			System->Planets[3]->Destroy();
			System->Planets[3] = nullptr;
			System->Planets[4]->SetActorLocation(FVector(30000.0, 0.0, 0.0));
			System->Rebuild();

			const APlanetActor* Survivor = System->Planets[4];
			TestTrue(TEXT("a null slot does not stop the refresh"),
				Survivor->GetActorLocation().Equals(
					Survivor->Orbit->GetPointAtAngle(Survivor->OrbitAngleDegrees), PositionTolerance));

			System->Preset = BuildPreset();
			System->ApplyPreset();

			if (TestEqual(TEXT("planet count after the repair"), System->Planets.Num(), PlanetCount))
			{
				for (int32 Index = 0; Index < PlanetCount; ++Index)
				{
					const APlanetActor* Planet = FindPlanetBySourceId(System, PlanetId(Index));
					if (!TestNotNull(*FString::Printf(TEXT("planet-%d rebuilt"), Index), Planet))
					{
						continue;
					}
					TestTrue(*FString::Printf(TEXT("planet-%d on its orbit"), Index),
						Planet->GetActorLocation().Equals(Planet->Orbit->GetPointAtAngle(Planet->OrbitAngleDegrees),
							PositionTolerance));
					TestEqual(*FString::Printf(TEXT("planet-%d angle"), Index), Planet->OrbitAngleDegrees,
						AngleDegreesAt(Index));
				}
			}
		}
		DestroyLevelAssembly();
	});

	It("reports a preset that lists one planet id twice", [this]()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// The empty assembly warns once, and the repeated id warns once on top of it.
			AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("preset lists planet id planet-3 twice"), EAutomationExpectedMessageFlags::Contains, 1);
			System->FinishSpawning(FTransform::Identity);

			System->Preset = BuildPreset();
			// Copied out first: Add() refuses an element that already lives in the same array.
			const FPlanetPreset RepeatedPlanet = System->Preset->Planets[3];
			System->Preset->Planets.Add(RepeatedPlanet);
			System->ApplyPreset();

			int32 MatchingActors = 0;
			for (const TObjectPtr<APlanetActor>& Planet : System->Planets)
			{
				if (Planet && Planet->SourcePlanetId == PlanetId(3))
				{
					++MatchingActors;
				}
			}
			TestEqual(TEXT("one actor carries the repeated id"), MatchingActors, 1);
			TestEqual(TEXT("planet count"), System->Planets.Num(), PlanetCount);
		}
		DestroyLevelAssembly();
	});

	It("reports a preset that lists one orbit id twice", [this]()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// The empty assembly warns once, and the repeated id warns once on top of it.
			AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("preset lists orbit id orbit-3 twice"), EAutomationExpectedMessageFlags::Contains, 1);
			System->FinishSpawning(FTransform::Identity);

			System->Preset = BuildPreset();
			// Copied out first: Add() refuses an element that already lives in the same array.
			const FOrbitPreset RepeatedOrbit = System->Preset->Orbits[3];
			System->Preset->Orbits.Add(RepeatedOrbit);
			System->ApplyPreset();

			int32 MatchingActors = 0;
			for (const TObjectPtr<AOrbitActor>& Orbit : System->Orbits)
			{
				if (Orbit && Orbit->SourceOrbitId == OrbitId(3))
				{
					++MatchingActors;
				}
			}
			TestEqual(TEXT("one actor carries the repeated id"), MatchingActors, 1);
			TestEqual(TEXT("orbit count"), System->Orbits.Num(), PlanetCount);
		}
		DestroyLevelAssembly();
	});

	It("spawns the preset actors at one system offset, not two", [this]()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// The assembly stays incomplete until the preset fills it.
			AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
			System->FinishSpawning(FTransform::Identity);
			const FVector SystemLocation(5000.0, -3000.0, 250.0);
			System->SetActorLocation(SystemLocation);
			System->Preset = BuildPreset();

			System->ApplyPreset();

			for (int32 Index = 0; Index < PlanetCount; ++Index)
			{
				// The spawn point is a world transform, so the attachment must not add the system
				// offset a second time.
				const AOrbitActor* Orbit = FindOrbitBySourceId(System, OrbitId(Index));
				if (!TestNotNull(*FString::Printf(TEXT("orbit-%d spawned"), Index), Orbit))
				{
					continue;
				}
				TestTrue(*FString::Printf(TEXT("orbit-%d at the system location %s, got %s"), Index,
					*SystemLocation.ToString(), *Orbit->GetActorLocation().ToString()),
					Orbit->GetActorLocation().Equals(SystemLocation, PositionTolerance));

				const APlanetActor* Planet = FindPlanetBySourceId(System, PlanetId(Index));
				if (!TestNotNull(*FString::Printf(TEXT("planet-%d spawned"), Index), Planet))
				{
					continue;
				}
				const FVector RingPoint = SolarSystemLayout::OrbitPointAtAngle(
					FVector::ZeroVector, RingRadii[Index], OrbitNormalAt(Index), AngleDegreesAt(Index));
				const FVector Expected = SystemLocation + RingPoint;
				TestTrue(*FString::Printf(TEXT("planet-%d at %s, expected %s"), Index,
					*Planet->GetActorLocation().ToString(), *Expected.ToString()),
					Planet->GetActorLocation().Equals(Expected, PositionTolerance));
			}

			if (TestNotNull(TEXT("star created by the apply"), System->Star.Get()))
			{
				TestTrue(TEXT("star at the system location, not at the world origin"),
					System->Star->GetActorLocation().Equals(SystemLocation, PositionTolerance));
			}
		}
		DestroyLevelAssembly();
	});

	It("regenerates the procedural layout into the matched actors only", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			System->Preset = BuildPreset();
			const int32 ActorCountBefore = CountActorsInWorld();

			System->RegenerateProcedural();

			TestEqual(TEXT("no actor created by the regeneration"), CountActorsInWorld(), ActorCountBefore);

			const TArray<FPlanetLayout> Layout = SolarSystemLayout::GenerateSolarSystemLayout(
				System->Preset->GeneratorDefaults, static_cast<uint32>(System->Preset->Seed));
			if (TestEqual(TEXT("layout count"), Layout.Num(), PlanetCount))
			{
				for (const FPlanetLayout& Record : Layout)
				{
					// The generated record is matched to its actor by the same id the preset uses.
					const APlanetActor* Planet = FindPlanetBySourceId(System, FName(*Record.Id));
					if (!TestNotNull(*FString::Printf(TEXT("%s generated"), *Record.Id), Planet))
					{
						continue;
					}

					TestEqual(*FString::Printf(TEXT("%s orbit radius"), *Record.Id), Planet->Orbit->OrbitRadius,
						Record.OrbitRadius);
					TestEqual(*FString::Printf(TEXT("%s angle"), *Record.Id), Planet->OrbitAngleDegrees,
						Record.OrbitAngleDegrees);
					TestTrue(*FString::Printf(TEXT("%s placed at its generated point"), *Record.Id),
						Planet->GetActorLocation().Equals(
							Planet->Orbit->GetPointAtAngle(Planet->OrbitAngleDegrees), PositionTolerance));
				}
			}
		}
		DestroyLevelAssembly();
	});

	It("builds both glow shells on the body mesh with reverse culling and no collision or shadow", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			const APlanetActor* Planet = System->Planets[0];
			const UStaticMeshComponent* Shells[] = {Planet->GlowShell.Get(), Planet->GlowHazeShell.Get()};
			const TCHAR* const ShellNames[] = {TEXT("glow shell"), TEXT("glow haze shell")};
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const UStaticMeshComponent* Shell = Shells[Index];
				if (!TestNotNull(ShellNames[Index], Shell))
				{
					continue;
				}

				TestTrue(*FString::Printf(TEXT("%s reverses culling"), ShellNames[Index]), Shell->IsReverseCulling());
				TestEqual(*FString::Printf(TEXT("%s collision"), ShellNames[Index]), Shell->GetCollisionEnabled(),
					ECollisionEnabled::NoCollision);
				TestFalse(*FString::Printf(TEXT("%s overlap events"), ShellNames[Index]),
					Shell->GetGenerateOverlapEvents());
				TestFalse(*FString::Printf(TEXT("%s casts a shadow"), ShellNames[Index]), Shell->CastShadow != 0);
				TestEqual(*FString::Printf(TEXT("%s bounds scale"), ShellNames[Index]), Shell->BoundsScale, 1.0f);
				TestTrue(*FString::Printf(TEXT("%s uses the body mesh"), ShellNames[Index]),
					Shell->GetStaticMesh() == Planet->Body->GetStaticMesh());
				TestTrue(*FString::Printf(TEXT("%s attached to the root"), ShellNames[Index]),
					Shell->GetAttachParent() == Planet->Root.Get());
			}
		}
		DestroyLevelAssembly();
	});

	It("scales a glow shell to the visual radius and hides it when the preset disables it", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[0];
			if (TestNotNull(TEXT("glow shell"), Planet->GlowShell.Get()))
			{
				const float ExpectedScale =
					ExpectedGlowScale(Planet->GlowShell, BodyVisualRadius, Planet->Glow.Extent);
				TestTrue(TEXT("core shell visible"), Planet->GlowShell->IsVisible());
				TestEqual(TEXT("core shell scale"), static_cast<float>(Planet->GlowShell->GetRelativeScale3D().X),
					ExpectedScale, ExpectedScale * 1.0e-4f);

				// A disabled shell hides through the data, and the body it belongs to is untouched.
				Planet->Glow.bEnabled = false;
				Planet->RefreshDerived();
				TestFalse(TEXT("core shell hidden by bEnabled"), Planet->GlowShell->IsVisible());
				TestTrue(TEXT("body still visible"), Planet->Body->IsVisible());

				Planet->Glow.bEnabled = true;
				Planet->RefreshDerived();
				TestTrue(TEXT("core shell shown again"), Planet->GlowShell->IsVisible());
			}
		}
		DestroyLevelAssembly();
	});

	It("reuses one dynamic instance per glow shell across refreshes", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[0];
			// Both shells bind an instance, so the two identities are compared as well as reused.
			Planet->GlowHaze.bEnabled = true;
			Planet->RefreshDerived();

			UMaterialInterface* CoreMaterial = Planet->GlowShell->GetMaterial(0);
			UMaterialInterface* HazeMaterial = Planet->GlowHazeShell->GetMaterial(0);
			if (TestNotNull(TEXT("core shell instance"), CoreMaterial)
				&& TestNotNull(TEXT("haze shell instance"), HazeMaterial))
			{
				TestTrue(TEXT("core shell holds a dynamic instance"),
					Cast<UMaterialInstanceDynamic>(CoreMaterial) != nullptr);
				TestTrue(TEXT("the two shells hold different instances"), CoreMaterial != HazeMaterial);

				Planet->RefreshDerived();

				TestEqual(TEXT("core shell instance reused"), Planet->GlowShell->GetMaterial(0), CoreMaterial);
				TestEqual(TEXT("haze shell instance reused"), Planet->GlowHazeShell->GetMaterial(0), HazeMaterial);
			}
		}
		DestroyLevelAssembly();
	});

	It("rebinds the glow instance after the material slot is cleared", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[2];
			Planet->RefreshDerived();

			UMaterialInterface* Instance = Planet->GlowShell->GetMaterial(0);
			if (TestNotNull(TEXT("core shell instance"), Instance))
			{
				// A Details edit can clear the slot: the instance stays valid but nothing renders it.
				Planet->GlowShell->SetMaterial(0, nullptr);
				Planet->RefreshDerived();

				TestEqual(TEXT("the same instance is bound again"), Planet->GlowShell->GetMaterial(0), Instance);
				TestTrue(TEXT("the shell is visible again"), Planet->GlowShell->IsVisible());
			}
		}
		DestroyLevelAssembly();
	});

	It("rebuilds the body material when the planet material changes", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[0];
			Planet->RefreshDerived();
			if (TestNotNull(TEXT("colour instance"), Planet->Body->GetMaterial(0)))
			{
				UMaterialInterface* NewParent = Planet->GlowMaterial;
				if (TestNotNull(TEXT("replacement material"), NewParent))
				{
					// The replacement has no BaseColor parameter, which the actor reports once.
					AddExpectedMessagePlain(TEXT("has no BaseColor vector parameter"),
						EAutomationExpectedMessageFlags::Contains, 1);
					Planet->PlanetMaterial = NewParent;
					Planet->RefreshDerived();

					const UMaterialInstanceDynamic* Instance =
						Cast<UMaterialInstanceDynamic>(Planet->Body->GetMaterial(0));
					if (TestNotNull(TEXT("colour instance after the change"), Instance))
					{
						TestEqual(TEXT("the instance follows the new planet material"), Instance->Parent.Get(), NewParent);
					}
				}
			}
		}
		DestroyLevelAssembly();
	});

	It("hides the body at a zero visual radius and shows it again at a valid one", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[2];
			Planet->RefreshDerived();
			TestTrue(TEXT("body visible at a valid radius"), Planet->Body->IsVisible());

			// Every non-positive radius is reported by UniformScaleForRadius(), which is what the
			// scale falls back to when a body cannot be scaled.
			AddExpectedMessagePlain(TEXT("cannot be scaled"), EAutomationExpectedMessageFlags::Contains, 2);
			Planet->VisualRadius = 0.f;
			Planet->RefreshDerived();
			TestFalse(TEXT("body hidden at radius 0"), Planet->Body->IsVisible());

			Planet->VisualRadius = BodyVisualRadius;
			Planet->RefreshDerived();
			TestTrue(TEXT("glow shell shown again at a valid radius"), Planet->GlowShell->IsVisible());

			// The code hides the body for a negative radius as well, so zero alone would not cover
			// the branch a body that cannot be scaled takes.
			Planet->VisualRadius = -5.f;
			Planet->RefreshDerived();
			TestFalse(TEXT("body hidden at a negative radius"), Planet->Body->IsVisible());
			TestFalse(TEXT("glow shell hidden at a negative radius"), Planet->GlowShell->IsVisible());

			Planet->VisualRadius = BodyVisualRadius;
			Planet->RefreshDerived();
			TestTrue(TEXT("body visible again"), Planet->Body->IsVisible());
		}
		DestroyLevelAssembly();
	});

	It("hides both glow shells and reports once when the glow material is missing", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[0];
			Planet->RefreshDerived();
			UMaterialInterface* BodyMaterial = Planet->Body->GetMaterial(0);

			Planet->GlowMaterial = nullptr;

			AddExpectedMessagePlain(TEXT("the glow shells stay hidden"), EAutomationExpectedMessageFlags::Contains, 1);
			Planet->RefreshDerived();

			TestFalse(TEXT("core shell hidden"), Planet->GlowShell->IsVisible());
			TestFalse(TEXT("haze shell hidden"), Planet->GlowHazeShell->IsVisible());
			TestTrue(TEXT("the core shell never falls back to the body material"),
				Planet->GlowShell->GetMaterial(0) != BodyMaterial);

			// The report is once per actor, so this pass adds no second warning.
			Planet->RefreshDerived();
		}
		DestroyLevelAssembly();
	});

	It("hides both glow shells at an invalid radius and restores them at a valid one", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[1];
			Planet->RefreshDerived();

			const FVector CoreScale = Planet->GlowShell->GetRelativeScale3D();
			TestTrue(TEXT("core shell visible at a valid radius"), Planet->GlowShell->IsVisible());
			TestFalse(TEXT("haze shell hidden by the default"), Planet->GlowHazeShell->IsVisible());

			// The zero radius is reported once by UniformScaleForRadius(), which is what the scale
			// falls back to when a body cannot be scaled.
			AddExpectedMessagePlain(TEXT("cannot be scaled"), EAutomationExpectedMessageFlags::Contains, 1);
			Planet->VisualRadius = 0.f;
			Planet->RefreshDerived();
			TestFalse(TEXT("core shell hidden at radius 0"), Planet->GlowShell->IsVisible());
			TestFalse(TEXT("haze shell hidden at radius 0"), Planet->GlowHazeShell->IsVisible());

			Planet->VisualRadius = BodyVisualRadius;
			Planet->RefreshDerived();
			TestTrue(TEXT("core shell visible again"), Planet->GlowShell->IsVisible());
			TestEqual(TEXT("core shell back at its scale"), Planet->GlowShell->GetRelativeScale3D(), CoreScale, 1.0e-3f);
			TestFalse(TEXT("haze shell still hidden"), Planet->GlowHazeShell->IsVisible());

			Planet->GlowHaze.bEnabled = true;
			Planet->GlowHaze.Extent = 6.f;
			Planet->RefreshDerived();
			TestTrue(TEXT("haze shell visible once enabled"), Planet->GlowHazeShell->IsVisible());
			TestEqual(TEXT("haze shell at its own extent"),
				static_cast<float>(Planet->GlowHazeShell->GetRelativeScale3D().X),
				ExpectedGlowScale(Planet->GlowHazeShell, BodyVisualRadius, 6.f), 1.0e-3f);
		}
		DestroyLevelAssembly();
	});

	It("writes both glow presets onto the matched actors, with the star's own values", [this]()
	{
		ASolarSystemActor* System = BeginTestWorld();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			// The assembly stays incomplete until the preset fills it.
			AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
			System->FinishSpawning(FTransform::Identity);
			System->Preset = BuildPreset();

			System->ApplyPreset();

			for (const TObjectPtr<APlanetActor>& Planet : System->Planets)
			{
				if (!TestNotNull(TEXT("preset planet"), Planet.Get()))
				{
					continue;
				}

				const FString PlanetName = Planet->SourcePlanetId.ToString();
				TestEqual(*FString::Printf(TEXT("%s glow extent"), *PlanetName), Planet->Glow.Extent, 1.35f);
				TestEqual(*FString::Printf(TEXT("%s glow intensity"), *PlanetName), Planet->Glow.Intensity, 0.45f);
				TestTrue(*FString::Printf(TEXT("%s core tints from the body colour"), *PlanetName),
					Planet->Glow.bTintFromBodyColor);
				TestFalse(*FString::Printf(TEXT("%s haze stays off"), *PlanetName), Planet->GlowHaze.bEnabled);
			}

			const APlanetActor* Star = System->Star;
			if (TestNotNull(TEXT("preset star"), Star))
			{
				// The preset constructor owns the star values, so the apply must not leave the planet
				// default behind.
				TestTrue(TEXT("star core enabled"), Star->Glow.bEnabled);
				TestEqual(TEXT("star core extent"), Star->Glow.Extent, 3.f);
				TestEqual(TEXT("star core intensity"), Star->Glow.Intensity, 0.9f);
				TestEqual(TEXT("star core power"), Star->Glow.Power, 2.2f);
				TestEqual(TEXT("star core inner ratio"), Star->Glow.InnerRatio, 0.f);
				TestEqual(TEXT("star core fade"), Star->Glow.FadeStrength, 1.f);
				TestEqual(TEXT("star core colour"), Star->Glow.Color,
					FLinearColor::FromSRGBColor(FColor(0xFF, 0xB4, 0x5C)));
				TestFalse(TEXT("star core does not tint from the body colour"), Star->Glow.bTintFromBodyColor);

				TestTrue(TEXT("star haze enabled"), Star->GlowHaze.bEnabled);
				TestEqual(TEXT("star haze extent"), Star->GlowHaze.Extent, 6.f);
				TestEqual(TEXT("star haze intensity"), Star->GlowHaze.Intensity, 0.22f);
				TestEqual(TEXT("star haze power"), Star->GlowHaze.Power, 2.2f);
				TestEqual(TEXT("star haze fade"), Star->GlowHaze.FadeStrength, 1.f);
				TestEqual(TEXT("star haze colour"), Star->GlowHaze.Color,
					FLinearColor::FromSRGBColor(FColor(0xFF, 0x6A, 0x1F)));
				TestFalse(TEXT("star haze does not tint from the body colour"), Star->GlowHaze.bTintFromBodyColor);
			}
		}
		DestroyLevelAssembly();
	});

#if WITH_EDITOR
	It("derives the angle from a dragged body and puts it back on the orbit plane", [this]()
	{
		ASolarSystemActor* System = BuildLevelAssembly();
		if (TestNotNull(TEXT("solar system actor"), System))
		{
			APlanetActor* Planet = System->Planets[3];
			AOrbitActor* Orbit = Planet->Orbit;
			const float AngleBefore = Planet->OrbitAngleDegrees;
			const FVector OnRing = Orbit->GetPointAtAngle(AngleBefore + 30.f);

			// A gizmo drag leaves the body off the plane; the derived angle has to project it back.
			Planet->SetActorLocation(OnRing + FVector(0.0, 0.0, 250.0));

			Planet->CaptureAngleFromWorldLocation();
			Planet->RefreshDerived();

			const FVector Offset = Planet->GetActorLocation() - Orbit->GetActorLocation();
			TestTrue(TEXT("body back on the ring"),
				FMath::IsNearlyEqual(Offset.Size(), Orbit->OrbitRadius, PositionTolerance));
			TestTrue(TEXT("body back on the orbit plane"),
				FMath::IsNearlyZero(FVector::DotProduct(Offset, Orbit->GetWorldOrbitNormal()), 1.0));
			TestFalse(TEXT("the drag wrote a new angle"),
				FMath::IsNearlyEqual(Planet->OrbitAngleDegrees, AngleBefore, 1.0f));
		}
		DestroyLevelAssembly();
	});
#endif
}

#endif
