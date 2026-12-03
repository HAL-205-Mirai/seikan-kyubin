#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoField.h"
#include "Cargo/CargoSourceList.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoFieldSpec, "SKKB.Cargo.Field",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	const FVector FieldLocation = FVector(1000.0, -500.0, 200.0);
	const int32 FieldSeed = 12345;

	TStrongObjectPtr<UStellarSystemDefinition> HomeSystem;
	TStrongObjectPtr<UCargoSourceList> List;
	UScatterCargoSource* Scatter = nullptr;
	AStellarSystemActor* Home = nullptr;

	UScatterCargoSource* AddScatter(UCargoSourceList& To, UStellarSystemDefinition* System, const int32 Count)
	{
		UScatterCargoSource* Source = NewObject<UScatterCargoSource>(&To);
		Source->System = System;
		Source->Count = Count;
		To.Sources.Add(Source);
		return Source;
	}

	AStellarSystemActor* SpawnSystem(const FVector& Location, UStellarSystemDefinition* Definition)
	{
		AStellarSystemActor* System = World->SpawnActor<AStellarSystemActor>(Location, FRotator::ZeroRotator);
		System->Definition = Definition;
		return System;
	}

	ACargoField* SpawnField()
	{
		ACargoField* Field = World->SpawnActor<ACargoField>(FieldLocation, FRotator::ZeroRotator);
		Field->Sources = List.Get();
		return Field;
	}

	FCargoSourceContext ContextAt(const FVector& Centre) const
	{
		FCargoSourceContext Context;
		Context.CentreCm = Centre;
		Context.Seed = FieldSeed;
		return Context;
	}

	TArray<FCargoOrbit> OrbitsOf(const FCargoSourceContext& Context) const
	{
		TArray<FCargoOrbit> Orbits;
		for (const FFieldCargo& One : Scatter->Generate(Context))
		{
			Orbits.Add(One.Orbit);
		}
		return Orbits;
	}

	/** A star of RadiusCm that circles the Z axis through SystemCentre, as a system's star with orbital motion. */
	AStar* SpawnOrbitingStar(const FVector& Location, float RadiusCm, const FVector& SystemCentre)
	{
		UStaticMesh* Sphere = SKKBScoreTest::LoadEngineSphere();
		const FTransform Where(Location);
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Where);
		Star->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(Sphere);
		FStarSpawnParams Params;
		Params.Scale = RadiusCm / static_cast<float>(Sphere->GetBounds().SphereRadius);
		Params.Motion.OrbitalSpeedDegS = 10.f;
		Params.SystemTransform = FTransform(SystemCentre);
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(Where);
		return Star;
	}

	bool IsSameStart(const FCargoOrbit& A, const FCargoOrbit& B) const
	{
		return A.StartAxis.Equals(B.StartAxis) && A.TangentAxis.Equals(B.TangentAxis) && A.RadiusCm == B.RadiusCm
			&& A.AngularSpeedRadS == B.AngularSpeedRadS;
	}

	void TestGolden(const FFieldCargo& One, const double RadiusCm, const double AngularSpeedRadS, const FVector& StartAxis,
		const FVector& TangentAxis, const float Scale, const float SpinDegS, const float WobbleDegS)
	{
		TestEqual(TEXT("radius"), One.Orbit.RadiusCm, RadiusCm, 1e-9);
		TestEqual(TEXT("angular speed"), One.Orbit.AngularSpeedRadS, AngularSpeedRadS, 1e-12);
		TestTrue(TEXT("start axis"), One.Orbit.StartAxis.Equals(StartAxis, 1e-12));
		TestTrue(TEXT("tangent axis"), One.Orbit.TangentAxis.Equals(TangentAxis, 1e-12));
		TestEqual(TEXT("scale"), One.Scale, Scale, 1e-6f);
		TestEqual(TEXT("spin"), One.Spin.SpinDegS, SpinDegS, 1e-4f);
		TestEqual(TEXT("wobble"), One.Spin.WobbleDegS, WobbleDegS, 1e-4f);
	}

#if WITH_EDITOR
	void EditScatter(const FName PropertyName)
	{
		FPropertyChangedEvent Event(FindFProperty<FProperty>(UScatterCargoSource::StaticClass(), PropertyName));
		Scatter->PostEditChangeProperty(Event);
	}
#endif

END_DEFINE_SPEC(FCargoFieldSpec)

void FCargoFieldSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		HomeSystem.Reset(NewObject<UStellarSystemDefinition>());
		List.Reset(NewObject<UCargoSourceList>());
		Scatter = AddScatter(*List, HomeSystem.Get(), 60);
		Home = SpawnSystem(FieldLocation, HomeSystem.Get());
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Scatter = nullptr;
		Home = nullptr;
		List.Reset();
		HomeSystem.Reset();
	});

	Describe("orbits", [this]()
	{
		It("makes Count orbits when nothing is in the way", [this]()
		{
			TestEqual(TEXT("count"), OrbitsOf(ContextAt(FieldLocation)).Num(), Scatter->Count);
		});

		It("gives the same cargo as the field did before the sources, for the same seed", [this]()
		{
			const TArray<FFieldCargo> Generated = Scatter->Generate(ContextAt(FieldLocation));
			TestEqual(TEXT("count"), Generated.Num(), 60);
			TestGolden(Generated[0], 18576.104560447966, -0.016246563100368455,
				FVector(-0.52168406849640769, 0.79432781603533675, -0.31127006497504367),
				FVector(0.57120517997887188, 0.59621315718478285, 0.56414050870776689), 1.42342019f, -110.601135f, 10.7410421f);
			TestGolden(Generated[17], 22357.521255603791, 0.037349561765660101,
				FVector(-0.41672072517099057, 0.90158640171712112, 0.11612836626654928),
				FVector(-0.88199074098400421, -0.37008169281696413, -0.29177366820914186), 1.11913717f, 81.8324051f, -22.0968094f);
		});

		It("starts every cargo in the shell, with unit perpendicular axes and a speed in range", [this]()
		{
			for (const FCargoOrbit& Orbit : OrbitsOf(ContextAt(FieldLocation)))
			{
				const double Distance = FVector::Dist(Orbit.GetPoint(), FieldLocation);
				TestTrue(TEXT("in the shell"), Distance >= Scatter->MinRadiusCm - 0.01 && Distance <= Scatter->MaxRadiusCm + 0.01);
				TestEqual(TEXT("start unit"), Orbit.StartAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("tangent unit"), Orbit.TangentAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("perpendicular"), FVector::DotProduct(Orbit.StartAxis, Orbit.TangentAxis), 0.0, 1e-6);
				const double SpeedCmS = FMath::Abs(Orbit.AngularSpeedRadS) * Orbit.RadiusCm;
				TestTrue(TEXT("speed in range"), SpeedCmS >= Scatter->SpeedRangeCmS.Min - 0.01 && SpeedCmS <= Scatter->SpeedRangeCmS.Max + 0.01);
			}
		});

		It("keeps the earlier cargo when Count grows", [this]()
		{
			Scatter->Count = 10;
			const TArray<FCargoOrbit> Fewer = OrbitsOf(ContextAt(FieldLocation));
			Scatter->Count = 20;
			const TArray<FCargoOrbit> More = OrbitsOf(ContextAt(FieldLocation));
			for (int32 Index = 0; Index < Fewer.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("cargo %d unchanged"), Index), IsSameStart(Fewer[Index], More[Index]));
			}
			FCargoSourceContext OtherSeed = ContextAt(FieldLocation);
			OtherSeed.Seed += 1;
			TestFalse(TEXT("another seed moves cargo 0"), IsSameStart(Fewer[0], OrbitsOf(OtherSeed)[0]));
		});

		It("moves a start point off an obstacle", [this]()
		{
			const FVector Blocked = OrbitsOf(ContextAt(FieldLocation))[0].GetPoint();
			FCargoSourceContext Context = ContextAt(FieldLocation);
			const FSphere Obstacle(Blocked, 2000.0);
			Context.Obstacles.Add(Obstacle);
			const FVector Moved = OrbitsOf(Context)[0].GetPoint();
			TestTrue(TEXT("outside the obstacle and clearance"), FVector::Dist(Moved, Blocked) >= Obstacle.W + Scatter->ClearanceCm);
		});

		It("keeps every orbit's radius out of a swept interval, grown by the clearance", [this]()
		{
			const TInterval<double> Swept(10000.0, 20000.0);
			FCargoSourceContext Context = ContextAt(FieldLocation);
			Context.SweptRadii.Add(Swept);
			const TArray<FCargoOrbit> Orbits = OrbitsOf(Context);
			TestEqual(TEXT("count"), Orbits.Num(), Scatter->Count);
			for (const FCargoOrbit& Orbit : Orbits)
			{
				TestTrue(TEXT("outside the swept interval and its clearance"),
					Orbit.RadiusCm < Swept.Min - Scatter->ClearanceCm || Orbit.RadiusCm > Swept.Max + Scatter->ClearanceCm);
			}
		});

		It("centres the shell on the context's centre", [this]()
		{
			const FVector CentreLocation(-40000.0, 20000.0, 0.0);
			const FCargoOrbit Orbit = OrbitsOf(ContextAt(CentreLocation))[0];
			const double Distance = FVector::Dist(Orbit.GetPoint(), CentreLocation);
			TestTrue(TEXT("in the shell round the centre"), Distance >= Scatter->MinRadiusCm - 0.01 && Distance <= Scatter->MaxRadiusCm + 0.01);
		});
	});

	Describe("look", [this]()
	{
		It("rolls each cargo's size and speeds inside the ranges, with unit axes", [this]()
		{
			for (const FFieldCargo& One : Scatter->Generate(ContextAt(FieldLocation)))
			{
				TestTrue(TEXT("scale in range"), One.Scale >= Scatter->ScaleRange.Min && One.Scale <= Scatter->ScaleRange.Max);
				const float Spin = FMath::Abs(One.Spin.SpinDegS);
				TestTrue(TEXT("spin in range"), Spin >= Scatter->SpinDegSRange.Min && Spin <= Scatter->SpinDegSRange.Max);
				const float Wobble = FMath::Abs(One.Spin.WobbleDegS);
				TestTrue(TEXT("wobble in range"), Wobble >= Scatter->WobbleDegSRange.Min && Wobble <= Scatter->WobbleDegSRange.Max);
				TestEqual(TEXT("spin axis unit"), One.Spin.SpinAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("wobble axis unit"), One.Spin.WobbleAxis.Size(), 1.0, 1e-6);
			}
		});

		It("gives different cargo different spin axes", [this]()
		{
			const TArray<FFieldCargo> Generated = Scatter->Generate(ContextAt(FieldLocation));
			TestFalse(TEXT("cargo 0 and 1 differ"), Generated[0].Spin.SpinAxis.Equals(Generated[1].Spin.SpinAxis));
		});

		It("never moves an orbit when only the look ranges change", [this]()
		{
			const TArray<FCargoOrbit> Before = OrbitsOf(ContextAt(FieldLocation));
			Scatter->ScaleRange = FFloatInterval(3.f, 4.f);
			Scatter->SpinDegSRange = FFloatInterval(500.f, 600.f);
			Scatter->WobbleDegSRange = FFloatInterval(100.f, 200.f);
			const TArray<FCargoOrbit> After = OrbitsOf(ContextAt(FieldLocation));
			for (int32 Index = 0; Index < Before.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("orbit %d unchanged"), Index), IsSameStart(Before[Index], After[Index]));
			}
		});
	});

	Describe("sources", [this]()
	{
		It("makes each item's own Count round its own system, with its own seed", [this]()
		{
			const FVector OtherLocation(80000.0, 0.0, 0.0);
			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(OtherLocation, OtherSystem);
			Scatter->Count = 5;
			UScatterCargoSource* Second = AddScatter(*List, OtherSystem, 7);

			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			TestEqual(TEXT("both items spawn"), Field->GetCargo().Num(), 12);
			for (int32 Index = 0; Index < 12; ++Index)
			{
				const FCargoOrbit& Orbit = Field->GetCargo()[Index]->GetOrbit();
				TestTrue(FString::Printf(TEXT("cargo %d round its item's centre"), Index),
					Orbit.CentreCm.Equals(Index < 5 ? FieldLocation : OtherLocation));
			}
			FCargoSourceContext SecondContext = ContextAt(OtherLocation);
			SecondContext.Seed = FieldSeed + 1;
			TestEqual(TEXT("item 1 draws from the seed plus its index"), Field->GetCargo()[5]->GetOrbit().RadiusCm,
				Second->Generate(SecondContext)[0].Orbit.RadiusCm);
		});

		It("spawns item 0 as the field did before the sources", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			const TArray<FCargoOrbit> Expected = OrbitsOf(ContextAt(FieldLocation));
			TestEqual(TEXT("count"), Field->GetCargo().Num(), Expected.Num());
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("orbit %d"), Index), IsSameStart(Field->GetCargo()[Index]->GetOrbit(), Expected[Index]));
			}
		});

		It("leaves out an item whose system has no actor in the level, and an empty item", [this]()
		{
			AddScatter(*List, NewObject<UStellarSystemDefinition>(List.Get()), 9);
			AddScatter(*List, nullptr, 9);
			List->Sources.Add(nullptr);

			ACargoField* Field = SpawnField();
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			Field->DispatchBeginPlay();
			TestEqual(TEXT("only the item with a system actor"), Field->GetCargo().Num(), Scatter->Count);
		});

		It("spawns nothing, and does not crash, without a list or without a resolvable item", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->Sources = nullptr;
			Field->OnConstruction(Field->GetActorTransform());
			Field->DispatchBeginPlay();
			TestEqual(TEXT("no list"), Field->GetCargo().Num(), 0);

			ACargoField* WithoutActor = SpawnField();
			Scatter->System = NewObject<UStellarSystemDefinition>(List.Get());
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			WithoutActor->DispatchBeginPlay();
			TestEqual(TEXT("no actor"), WithoutActor->GetCargo().Num(), 0);
			TestTrue(TEXT("still the nearest field"), ACargoField::FindNearest(World, FVector::ZeroVector) != nullptr);
		});
	});

	Describe("preview", [this]()
	{
		It("draws one instance per orbit", [this]()
		{
			ACargoField* Field = SpawnField();
			Scatter->Count = 7;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances"), Field->GetPreview()->GetInstanceCount(), 7);
			TestTrue(TEXT("hidden in game"), Field->GetPreview()->bHiddenInGame);
		});

		It("draws nothing when bDrawPreview is off, and draws again when it is back on", [this]()
		{
			ACargoField* Field = SpawnField();
			Scatter->Count = 7;
			Field->bDrawPreview = false;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances off"), Field->GetPreview()->GetInstanceCount(), 0);
			TestFalse(TEXT("invisible off"), Field->GetPreview()->GetVisibleFlag());

			Field->bDrawPreview = true;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances on"), Field->GetPreview()->GetInstanceCount(), 7);
			TestTrue(TEXT("visible on"), Field->GetPreview()->GetVisibleFlag());
		});

		It("draws every item's start points", [this]()
		{
			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(FVector(80000.0, 0.0, 0.0), OtherSystem);
			Scatter->Count = 3;
			AddScatter(*List, OtherSystem, 4);
			ACargoField* Field = SpawnField();
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances"), Field->GetPreview()->GetInstanceCount(), 7);
		});

		It("draws the range spheres of every item only while bDrawRange is on", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->bDrawOrbits = false;
			Field->bDrawRange = true;
			Field->OnConstruction(Field->GetActorTransform());
			const int32 OneItem = Field->GetEditorLines()->BatchedLines.Num();
			TestTrue(TEXT("lines with the range"), OneItem > 0);

			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(FVector(80000.0, 0.0, 0.0), OtherSystem);
			AddScatter(*List, OtherSystem, 1);
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("two items draw twice the lines"), Field->GetEditorLines()->BatchedLines.Num(), OneItem * 2);

			Field->bDrawRange = false;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("lines without the range"), Field->GetEditorLines()->BatchedLines.Num(), 0);
		});

		It("draws one orbit per cargo only while bDrawOrbits is on", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->bDrawRange = false;
			Field->bDrawOrbits = true;
			Scatter->Count = 3;
			Field->OnConstruction(Field->GetActorTransform());
			const int32 ThreeOrbits = Field->GetEditorLines()->BatchedLines.Num();
			Scatter->Count = 6;
			Field->OnConstruction(Field->GetActorTransform());
			TestTrue(TEXT("lines for three orbits"), ThreeOrbits > 0);
			TestEqual(TEXT("six orbits draw twice the lines"), Field->GetEditorLines()->BatchedLines.Num(), ThreeOrbits * 2);

			Field->bDrawOrbits = false;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("lines without orbits"), Field->GetEditorLines()->BatchedLines.Num(), 0);
		});

		It("culls the preview and the spawned cargo at MaxDrawDistanceCm", [this]()
		{
			ACargoField* Field = SpawnField();
			Scatter->Count = 2;
			Field->MaxDrawDistanceCm = 5000.f;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("preview cull"), Field->GetPreview()->InstanceEndCullDistance, 5000);
			Field->DispatchBeginPlay();
			TestEqual(TEXT("cargo cull"), Field->GetCargo()[0]->GetMesh()->CachedMaxDrawDistance, 5000.f);
			TestEqual(TEXT("glow cull"), Field->GetCargo()[0]->GetGlowShell()->CachedMaxDrawDistance, 5000.f);
		});
	});

#if WITH_EDITOR
	Describe("editing", [this]()
	{
		It("keeps each minimum at or below its maximum", [this]()
		{
			Scatter->MinRadiusCm = Scatter->MaxRadiusCm + 500.f;
			EditScatter(GET_MEMBER_NAME_CHECKED(UScatterCargoSource, MinRadiusCm));
			TestEqual(TEXT("min radius clamped"), Scatter->MinRadiusCm, Scatter->MaxRadiusCm);

			Scatter->SpeedRangeCmS.Max = Scatter->SpeedRangeCmS.Min - 100.f;
			EditScatter(GET_MEMBER_NAME_CHECKED(UScatterCargoSource, SpeedRangeCmS));
			TestEqual(TEXT("max speed clamped"), Scatter->SpeedRangeCmS.Max, Scatter->SpeedRangeCmS.Min);
		});

		It("rejects an empty item and an item without a system when the list is validated", [this]()
		{
			FDataValidationContext Valid;
			TestTrue(TEXT("a complete list"), List->IsDataValid(Valid) != EDataValidationResult::Invalid);

			List->Sources.Add(nullptr);
			FDataValidationContext EmptyItem;
			TestTrue(TEXT("empty item"), List->IsDataValid(EmptyItem) == EDataValidationResult::Invalid);

			List->Sources.Pop();
			Scatter->System = nullptr;
			FDataValidationContext NoSystem;
			TestTrue(TEXT("no system"), List->IsDataValid(NoSystem) == EDataValidationResult::Invalid);
		});
	});
#endif

	Describe("floating", [this]()
	{
		It("spawns every cargo floating and keeps it on its orbit as it ticks", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			TestEqual(TEXT("spawned"), Field->GetCargo().Num(), Scatter->Count);

			ACargoActor* Cargo = Field->GetCargo()[0];
			TestTrue(TEXT("floating"), Cargo->GetState() == ECargoState::Floating);
			const FVector Before = Cargo->GetActorLocation();
			static_cast<AActor*>(Cargo)->Tick(5.f);
			TestFalse(TEXT("moved"), Cargo->GetActorLocation().Equals(Before));
			TestEqual(TEXT("radius kept"), FVector::Dist(Cargo->GetActorLocation(), FieldLocation), Cargo->GetOrbit().RadiusCm, 0.01);
			TestTrue(TEXT("glow shown"), Cargo->GetGlowShell()->IsVisible());
			TestEqual(TEXT("full glow from the start"), Cargo->GetGlowShell()->GetCustomPrimitiveData().Data[0], 1.f);
		});

		It("spawns no cargo on a radius that a moving planet passes through", [this]()
		{
			const float OrbitRadiusCm = 15000.f;
			const float BodyRadiusCm = 500.f;
			AStellarOrbitActor* PlanetOrbit = World->SpawnActor<AStellarOrbitActor>(FieldLocation, FRotator::ZeroRotator);
			PlanetOrbit->SemiMajorAxis = OrbitRadiusCm;
			PlanetOrbit->SemiMinorAxis = OrbitRadiusCm;
			APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, PlanetOrbit->GetOrbitPosition(0.f), BodyRadiusCm);
			Planet->Orbit = PlanetOrbit;
			Planet->OrbitalSpeedDegS = 10.f;

			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			TestEqual(TEXT("spawned"), Field->GetCargo().Num(), Scatter->Count);
			for (const ACargoActor* Cargo : Field->GetCargo())
			{
				const double GapCm = FMath::Abs(Cargo->GetOrbit().RadiusCm - OrbitRadiusCm);
				TestTrue(TEXT("clear of the planet's path"), GapCm >= BodyRadiusCm + Scatter->ClearanceCm);
			}
		});

		It("spawns no cargo on a radius that a moving star passes through", [this]()
		{
			const double PathRadiusCm = 15000.0;
			const float BodyRadiusCm = 500.f;
			SpawnOrbitingStar(FieldLocation + FVector(PathRadiusCm, 0.0, 0.0), BodyRadiusCm, FieldLocation);

			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			TestTrue(TEXT("spawned"), Field->GetCargo().Num() > 0);
			for (const ACargoActor* Cargo : Field->GetCargo())
			{
				const double GapCm = FMath::Abs(Cargo->GetOrbit().RadiusCm - PathRadiusCm);
				TestTrue(TEXT("clear of the star's path"), GapCm >= BodyRadiusCm + Scatter->ClearanceCm);
			}
		});

		It("keeps clear of a body's radius only, not of its parts without collision", [this]()
		{
			const float BodyRadiusCm = 500.f;
			APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FieldLocation, BodyRadiusCm);
			UStaticMeshComponent* Halo = NewObject<UStaticMeshComponent>(Planet);
			Halo->SetStaticMesh(SKKBScoreTest::LoadEngineSphere());
			Halo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Halo->SetupAttachment(Planet->GetRootComponent());
			Halo->SetRelativeScale3D(FVector(1000.0));
			Halo->RegisterComponent();

			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			TestEqual(TEXT("spawned"), Field->GetCargo().Num(), Scatter->Count);
		});

		It("tumbles the mesh by its spin and wobble, and sizes it by its rolled scale", [this]()
		{
			Scatter->Count = 1;
			Scatter->ScaleRange = FFloatInterval(2.f, 2.f);
			Scatter->SpinDegSRange = FFloatInterval(90.f, 90.f);
			Scatter->WobbleDegSRange = FFloatInterval(10.f, 10.f);
			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();

			ACargoActor* Cargo = Field->GetCargo()[0];
			const UStaticMeshComponent* Mesh = Cargo->GetMesh();
			const double EdgeCm = Mesh->GetStaticMesh()->GetBoundingBox().GetSize().GetMax() * Mesh->GetRelativeScale3D().GetMax();
			const double DefaultEdgeCm = GetDefault<UCargoDefinition>()->DisplayEdgeCm;
			TestEqual(TEXT("edge is twice the definition's"), EdgeCm, DefaultEdgeCm * 2.0, 0.01);

			static_cast<AActor*>(Cargo)->Tick(0.5f);
			FCargoSpin Expected = Cargo->GetSpin();
			TestEqual(TEXT("spin advanced 45 degrees"), FMath::Abs(Expected.SpinDeg), 45.f, 0.01f);
			TestEqual(TEXT("wobble advanced 5 degrees"), FMath::Abs(Expected.WobbleDeg), 5.f, 0.01f);
			// The relative rotation is stored as an FRotator, so the read-back carries its rounding.
			const double AngleOffRad = Mesh->GetRelativeRotation().Quaternion().AngularDistance(Expected.GetRotation());
			TestTrue(*FString::Printf(TEXT("mesh turned by the spin (off by %f rad)"), AngleOffRad), AngleOffRad < 1e-3);
		});

		It("follows the system actor when it moves", [this]()
		{
			Scatter->Count = 1;
			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();

			ACargoActor* Cargo = Field->GetCargo()[0];
			const FVector Moved(5000.0, -3000.0, 800.0);
			Home->SetActorLocation(Moved);
			static_cast<AActor*>(Cargo)->Tick(1.f);
			TestEqual(TEXT("radius about the moved centre"), FVector::Dist(Cargo->GetActorLocation(), Moved), Cargo->GetOrbit().RadiusCm, 0.01);
		});
	});

	Describe("settling", [this]()
	{
		It("adopts a stopped cargo on an orbit through it, along its velocity round the centre", [this]()
		{
			ACargoField* Field = SpawnField();
			const FVector Stopped = FieldLocation + FVector(10000.0, 0.0, 0.0);
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>(Stopped, FRotator::ZeroRotator);
			const FQuat RotationBefore = Cargo->GetMesh()->GetRelativeRotation().Quaternion();

			Field->AdoptCargo(*Cargo, FVector(40.0, 50.0, 0.0));
			const FCargoOrbit& Orbit = Cargo->GetOrbit();
			TestTrue(TEXT("floating"), Cargo->GetState() == ECargoState::Floating);
			TestTrue(TEXT("in the field's cargo"), Field->GetCargo().Contains(Cargo));
			TestTrue(TEXT("orbit passes through the stop point"), Orbit.GetPoint().Equals(Stopped, 0.01));
			TestTrue(TEXT("round the system actor"), Orbit.CentreActor.Get() == Home);
			TestTrue(TEXT("tangent along the velocity round the centre"), Orbit.TangentAxis.Equals(FVector(0.0, 1.0, 0.0), 1e-6));
			TestEqual(TEXT("starts at the residual speed"), Orbit.AngularSpeedRadS * Orbit.RadiusCm, 50.0, 0.01);
			const double AngleOffRad = Cargo->GetMesh()->GetRelativeRotation().Quaternion().AngularDistance(RotationBefore);
			TestTrue(TEXT("rotation kept"), AngleOffRad < 1e-3);

			for (int32 Step = 0; Step < 10; ++Step)
			{
				static_cast<AActor*>(Cargo)->Tick(1.f);
			}
			const double SpeedCmS = Cargo->GetOrbit().AngularSpeedRadS * Cargo->GetOrbit().RadiusCm;
			TestTrue(TEXT("ramped to a speed in range, same direction"), SpeedCmS >= Field->AdoptSpeedRangeCmS.Min - 0.01 && SpeedCmS <= Field->AdoptSpeedRangeCmS.Max + 0.01);
		});

		It("adopts a cargo round the nearest item's centre", [this]()
		{
			const FVector OtherLocation(80000.0, 0.0, 0.0);
			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(OtherLocation, OtherSystem);
			AddScatter(*List, OtherSystem, 1);
			ACargoField* Field = SpawnField();

			const FVector Stopped = OtherLocation + FVector(0.0, 9000.0, 0.0);
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>(Stopped, FRotator::ZeroRotator);
			Field->AdoptCargo(*Cargo, FVector(50.0, 0.0, 0.0));
			TestTrue(TEXT("round the nearer system"), Cargo->GetOrbit().CentreCm.Equals(OtherLocation));
			TestEqual(TEXT("radius from that centre"), Cargo->GetOrbit().RadiusCm, 9000.0, 0.01);
		});

		It("adopts a cargo round the field's own location when no item resolves", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->Sources = nullptr;
			const FVector Stopped = FieldLocation + FVector(7000.0, 0.0, 0.0);
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>(Stopped, FRotator::ZeroRotator);
			Field->AdoptCargo(*Cargo, FVector(0.0, 50.0, 0.0));
			TestTrue(TEXT("floating"), Cargo->GetState() == ECargoState::Floating);
			TestTrue(TEXT("round the field"), Cargo->GetOrbit().CentreCm.Equals(FieldLocation));
		});

		It("fades the glow in over the settle ramp", [this]()
		{
			ACargoField* Field = SpawnField();
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>(FieldLocation + FVector(10000.0, 0.0, 0.0), FRotator::ZeroRotator);
			TestFalse(TEXT("no glow before it floats"), Cargo->GetGlowShell()->IsVisible());

			Field->AdoptCargo(*Cargo, FVector(0.0, 1.0, 0.0));
			const auto GlowFade = [Cargo] { return Cargo->GetGlowShell()->GetCustomPrimitiveData().Data[0]; };
			TestTrue(TEXT("glow shown"), Cargo->GetGlowShell()->IsVisible());
			TestTrue(*FString::Printf(TEXT("starts dark (%f)"), GlowFade()), GlowFade() < 0.1f);

			const float RampS = GetDefault<UCargoDefinition>()->SettleRampS;
			static_cast<AActor*>(Cargo)->Tick(RampS * 0.5f);
			TestTrue(*FString::Printf(TEXT("half way (%f)"), GlowFade()), GlowFade() > 0.3f && GlowFade() < 0.7f);
			static_cast<AActor*>(Cargo)->Tick(RampS);
			TestEqual(TEXT("full glow"), GlowFade(), 1.f);
		});

		It("picks a random plane for a velocity straight out from the centre", [this]()
		{
			ACargoField* Field = SpawnField();
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>(FieldLocation + FVector(10000.0, 0.0, 0.0), FRotator::ZeroRotator);
			Field->AdoptCargo(*Cargo, FVector(50.0, 0.0, 0.0));
			const FCargoOrbit& Orbit = Cargo->GetOrbit();
			TestEqual(TEXT("tangent unit"), Orbit.TangentAxis.Size(), 1.0, 1e-6);
			TestEqual(TEXT("perpendicular"), FVector::DotProduct(Orbit.StartAxis, Orbit.TangentAxis), 0.0, 1e-6);
		});

		It("finds the field with the nearest source centre", [this]()
		{
			SpawnField();
			const FVector FarCentre(100000.0, 0.0, 0.0);
			UStellarSystemDefinition* FarSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(FarCentre, FarSystem);
			TStrongObjectPtr<UCargoSourceList> FarList(NewObject<UCargoSourceList>());
			AddScatter(*FarList, FarSystem, 1);
			ACargoField* Far = SpawnField();
			Far->Sources = FarList.Get();
			TestTrue(TEXT("nearer to the far centre"), ACargoField::FindNearest(World, FarCentre + FVector(10000.0, 0.0, 0.0)) == Far);
		});
	});
}

#endif
