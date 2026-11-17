#include "Misc/AutomationTest.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoField.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoFieldSpec, "SKKB.Cargo.Field",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	const FVector FieldLocation = FVector(1000.0, -500.0, 200.0);

	ACargoField* SpawnField()
	{
		return World->SpawnActor<ACargoField>(FieldLocation, FRotator::ZeroRotator);
	}

	ATargetPoint* SpawnCentre(const FVector& Location)
	{
		return World->SpawnActor<ATargetPoint>(Location, FRotator::ZeroRotator);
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

	static TArray<FCargoOrbit> OrbitsOf(const ACargoField* Field, const TArray<FSphere>& Obstacles,
		const TArray<TInterval<double>>& SweptRadii = TArray<TInterval<double>>())
	{
		TArray<FCargoOrbit> Orbits;
		for (const FFieldCargo& One : Field->GenerateCargo(Obstacles, SweptRadii))
		{
			Orbits.Add(One.Orbit);
		}
		return Orbits;
	}

	bool IsSameStart(const FCargoOrbit& A, const FCargoOrbit& B) const
	{
		return A.StartAxis.Equals(B.StartAxis) && A.TangentAxis.Equals(B.TangentAxis) && A.RadiusCm == B.RadiusCm
			&& A.AngularSpeedRadS == B.AngularSpeedRadS;
	}

#if WITH_EDITOR
	void EditField(ACargoField* Field, const FName PropertyName)
	{
		FPropertyChangedEvent Event(FindFProperty<FProperty>(ACargoField::StaticClass(), PropertyName));
		Field->PostEditChangeProperty(Event);
	}
#endif

END_DEFINE_SPEC(FCargoFieldSpec)

void FCargoFieldSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	Describe("orbits", [this]()
	{
		It("makes Count orbits when nothing is in the way", [this]()
		{
			const ACargoField* Field = SpawnField();
			TestEqual(TEXT("count"), OrbitsOf(Field,{}).Num(), Field->Count);
		});

		It("starts every cargo in the shell, with unit perpendicular axes and a speed in range", [this]()
		{
			const ACargoField* Field = SpawnField();
			for (const FCargoOrbit& Orbit : OrbitsOf(Field,{}))
			{
				const double Distance = FVector::Dist(Orbit.GetPoint(), FieldLocation);
				TestTrue(TEXT("in the shell"), Distance >= Field->MinRadiusCm - 0.01 && Distance <= Field->MaxRadiusCm + 0.01);
				TestEqual(TEXT("start unit"), Orbit.StartAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("tangent unit"), Orbit.TangentAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("perpendicular"), FVector::DotProduct(Orbit.StartAxis, Orbit.TangentAxis), 0.0, 1e-6);
				const double SpeedCmS = FMath::Abs(Orbit.AngularSpeedRadS) * Orbit.RadiusCm;
				TestTrue(TEXT("speed in range"), SpeedCmS >= Field->MinSpeedCmS - 0.01 && SpeedCmS <= Field->MaxSpeedCmS + 0.01);
			}
		});

		It("keeps the earlier cargo when Count grows", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->Count = 10;
			const TArray<FCargoOrbit> Fewer = OrbitsOf(Field,{});
			Field->Count = 20;
			const TArray<FCargoOrbit> More = OrbitsOf(Field,{});
			for (int32 Index = 0; Index < Fewer.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("cargo %d unchanged"), Index), IsSameStart(Fewer[Index], More[Index]));
			}
			Field->Seed += 1;
			TestFalse(TEXT("another seed moves cargo 0"), IsSameStart(Fewer[0], OrbitsOf(Field,{})[0]));
		});

		It("moves a start point off an obstacle", [this]()
		{
			const ACargoField* Field = SpawnField();
			const FVector Blocked = OrbitsOf(Field,{})[0].GetPoint();
			const FSphere Obstacle(Blocked, 2000.0);
			const FVector Moved = OrbitsOf(Field,{ Obstacle })[0].GetPoint();
			TestTrue(TEXT("outside the obstacle and clearance"), FVector::Dist(Moved, Blocked) >= Obstacle.W + Field->ClearanceCm);
		});

		It("keeps every orbit's radius out of a swept interval", [this]()
		{
			const ACargoField* Field = SpawnField();
			const TInterval<double> Swept(10000.0, 20000.0);
			const TArray<FCargoOrbit> Orbits = OrbitsOf(Field, {}, { Swept });
			TestEqual(TEXT("count"), Orbits.Num(), Field->Count);
			for (const FCargoOrbit& Orbit : Orbits)
			{
				TestFalse(TEXT("outside the swept interval"), Swept.Contains(Orbit.RadiusCm));
			}
		});

		It("centres the shell on OrbitCentre", [this]()
		{
			ACargoField* Field = SpawnField();
			const FVector CentreLocation(-40000.0, 20000.0, 0.0);
			Field->OrbitCentre = SpawnCentre(CentreLocation);
			const FCargoOrbit Orbit = OrbitsOf(Field,{})[0];
			const double Distance = FVector::Dist(Orbit.GetPoint(), CentreLocation);
			TestTrue(TEXT("in the shell round the centre"), Distance >= Field->MinRadiusCm - 0.01 && Distance <= Field->MaxRadiusCm + 0.01);
		});
	});

	Describe("look", [this]()
	{
		It("rolls each cargo's size and speeds inside the ranges, with unit axes", [this]()
		{
			const ACargoField* Field = SpawnField();
			for (const FFieldCargo& One : Field->GenerateCargo({}))
			{
				TestTrue(TEXT("scale in range"), One.Scale >= Field->ScaleRange.Min && One.Scale <= Field->ScaleRange.Max);
				const float Spin = FMath::Abs(One.Spin.SpinDegS);
				TestTrue(TEXT("spin in range"), Spin >= Field->SpinDegSRange.Min && Spin <= Field->SpinDegSRange.Max);
				const float Wobble = FMath::Abs(One.Spin.WobbleDegS);
				TestTrue(TEXT("wobble in range"), Wobble >= Field->WobbleDegSRange.Min && Wobble <= Field->WobbleDegSRange.Max);
				TestEqual(TEXT("spin axis unit"), One.Spin.SpinAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("wobble axis unit"), One.Spin.WobbleAxis.Size(), 1.0, 1e-6);
			}
		});

		It("gives different cargo different spin axes", [this]()
		{
			const TArray<FFieldCargo> Generated = SpawnField()->GenerateCargo({});
			TestFalse(TEXT("cargo 0 and 1 differ"), Generated[0].Spin.SpinAxis.Equals(Generated[1].Spin.SpinAxis));
		});

		It("never moves an orbit when only the look ranges change", [this]()
		{
			ACargoField* Field = SpawnField();
			const TArray<FCargoOrbit> Before = OrbitsOf(Field, {});
			Field->ScaleRange = FFloatInterval(3.f, 4.f);
			Field->SpinDegSRange = FFloatInterval(500.f, 600.f);
			Field->WobbleDegSRange = FFloatInterval(100.f, 200.f);
			const TArray<FCargoOrbit> After = OrbitsOf(Field, {});
			for (int32 Index = 0; Index < Before.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("orbit %d unchanged"), Index), IsSameStart(Before[Index], After[Index]));
			}
		});
	});

	Describe("preview", [this]()
	{
		It("draws one instance per orbit", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->Count = 7;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances"), Field->GetPreview()->GetInstanceCount(), 7);
			TestTrue(TEXT("hidden in game"), Field->GetPreview()->bHiddenInGame);
		});

		It("draws nothing when bDrawPreview is off, and draws again when it is back on", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->Count = 7;
			Field->bDrawPreview = false;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances off"), Field->GetPreview()->GetInstanceCount(), 0);
			TestFalse(TEXT("invisible off"), Field->GetPreview()->GetVisibleFlag());

			Field->bDrawPreview = true;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("instances on"), Field->GetPreview()->GetInstanceCount(), 7);
			TestTrue(TEXT("visible on"), Field->GetPreview()->GetVisibleFlag());
		});

		It("draws the range spheres only while bDrawRange is on", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->bDrawOrbits = false;
			Field->bDrawRange = true;
			Field->OnConstruction(Field->GetActorTransform());
			TestTrue(TEXT("lines with the range"), Field->GetEditorLines()->BatchedLines.Num() > 0);

			Field->bDrawRange = false;
			Field->OnConstruction(Field->GetActorTransform());
			TestEqual(TEXT("lines without the range"), Field->GetEditorLines()->BatchedLines.Num(), 0);
		});

		It("draws one orbit per cargo only while bDrawOrbits is on", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->bDrawRange = false;
			Field->bDrawOrbits = true;
			Field->Count = 3;
			Field->OnConstruction(Field->GetActorTransform());
			const int32 ThreeOrbits = Field->GetEditorLines()->BatchedLines.Num();
			Field->Count = 6;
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
			Field->Count = 2;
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
			ACargoField* Field = SpawnField();
			Field->MinRadiusCm = Field->MaxRadiusCm + 500.f;
			EditField(Field, GET_MEMBER_NAME_CHECKED(ACargoField, MinRadiusCm));
			TestEqual(TEXT("min radius clamped"), Field->MinRadiusCm, Field->MaxRadiusCm);

			Field->MaxSpeedCmS = Field->MinSpeedCmS - 100.f;
			EditField(Field, GET_MEMBER_NAME_CHECKED(ACargoField, MaxSpeedCmS));
			TestEqual(TEXT("max speed clamped"), Field->MaxSpeedCmS, Field->MinSpeedCmS);
		});
	});
#endif

	Describe("floating", [this]()
	{
		It("spawns every cargo floating and keeps it on its orbit as it ticks", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->DispatchBeginPlay();
			TestEqual(TEXT("spawned"), Field->GetCargo().Num(), Field->Count);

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
			TestEqual(TEXT("spawned"), Field->GetCargo().Num(), Field->Count);
			for (const ACargoActor* Cargo : Field->GetCargo())
			{
				const double GapCm = FMath::Abs(Cargo->GetOrbit().RadiusCm - OrbitRadiusCm);
				TestTrue(TEXT("clear of the planet's path"), GapCm >= BodyRadiusCm + Field->ClearanceCm);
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
				TestTrue(TEXT("clear of the star's path"), GapCm >= BodyRadiusCm + Field->ClearanceCm);
			}
		});

		It("spawns no cargo on a radius that a still planet passes through round a moving centre", [this]()
		{
			const double CentrePathRadiusCm = 5000.0;
			const double PlanetFromAxisCm = 10000.0;
			const float BodyRadiusCm = 500.f;
			AStar* Centre = SpawnOrbitingStar(FieldLocation + FVector(CentrePathRadiusCm, 0.0, 0.0), 100.f, FieldLocation);
			SKKBScoreTest::SpawnScoreTestPlanet(World, FieldLocation - FVector(PlanetFromAxisCm, 0.0, 0.0), BodyRadiusCm);

			ACargoField* Field = SpawnField();
			Field->OrbitCentre = Centre;
			Field->DispatchBeginPlay();
			TestTrue(TEXT("spawned"), Field->GetCargo().Num() > 0);
			const double FarthestCm = PlanetFromAxisCm + CentrePathRadiusCm + BodyRadiusCm + Field->ClearanceCm;
			for (const ACargoActor* Cargo : Field->GetCargo())
			{
				TestTrue(TEXT("beyond every distance the planet takes from the centre"), Cargo->GetOrbit().RadiusCm > FarthestCm);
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
			TestEqual(TEXT("spawned"), Field->GetCargo().Num(), Field->Count);
		});

		It("tumbles the mesh by its spin and wobble, and sizes it by its rolled scale", [this]()
		{
			ACargoField* Field = SpawnField();
			Field->Count = 1;
			Field->ScaleRange = FFloatInterval(2.f, 2.f);
			Field->SpinDegSRange = FFloatInterval(90.f, 90.f);
			Field->WobbleDegSRange = FFloatInterval(10.f, 10.f);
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

		It("follows OrbitCentre when it moves", [this]()
		{
			ACargoField* Field = SpawnField();
			ATargetPoint* Centre = SpawnCentre(FVector::ZeroVector);
			Field->OrbitCentre = Centre;
			Field->Count = 1;
			Field->DispatchBeginPlay();

			ACargoActor* Cargo = Field->GetCargo()[0];
			const FVector Moved(5000.0, -3000.0, 800.0);
			Centre->SetActorLocation(Moved);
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
			TestTrue(TEXT("tangent along the velocity round the centre"), Orbit.TangentAxis.Equals(FVector(0.0, 1.0, 0.0), 1e-6));
			TestEqual(TEXT("starts at the residual speed"), Orbit.AngularSpeedRadS * Orbit.RadiusCm, 50.0, 0.01);
			const double AngleOffRad = Cargo->GetMesh()->GetRelativeRotation().Quaternion().AngularDistance(RotationBefore);
			TestTrue(TEXT("rotation kept"), AngleOffRad < 1e-3);

			for (int32 Step = 0; Step < 10; ++Step)
			{
				static_cast<AActor*>(Cargo)->Tick(1.f);
			}
			const double SpeedCmS = Cargo->GetOrbit().AngularSpeedRadS * Cargo->GetOrbit().RadiusCm;
			TestTrue(TEXT("ramped to a speed in range, same direction"), SpeedCmS >= Field->MinSpeedCmS - 0.01 && SpeedCmS <= Field->MaxSpeedCmS + 0.01);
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

		It("finds the field whose shell is nearest", [this]()
		{
			SpawnField();
			ACargoField* Far = SpawnField();
			const FVector FarCentre(100000.0, 0.0, 0.0);
			Far->OrbitCentre = SpawnCentre(FarCentre);
			TestTrue(TEXT("inside the far shell"), ACargoField::FindNearest(World, FarCentre + FVector(10000.0, 0.0, 0.0)) == Far);
		});
	});
}

#endif
