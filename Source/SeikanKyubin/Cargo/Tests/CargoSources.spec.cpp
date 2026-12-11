#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoSourceActor.h"
#include "Cargo/CargoSourceList.h"
#include "Cargo/CargoSourceSpawner.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoSourcesSpec, "SKKB.Cargo.Sources",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	const FVector FieldLocation = FVector(1000.0, -500.0, 200.0);
	const int32 FieldSeed = 12345;

	TStrongObjectPtr<UStellarSystemDefinition> HomeSystem;
	TStrongObjectPtr<UCargoSourceList> List;
	UScatterCargoSource* Scatter = nullptr;
	AStellarSystemActor* Home = nullptr;
	URingCargoSource* Ring = nullptr;
	UBeltCargoSource* Belt = nullptr;
	UThrustCargoSource* Thrust = nullptr;

	UScatterCargoSource* AddScatter(UCargoSourceList& To, UStellarSystemDefinition* System, const int32 Count)
	{
		UScatterCargoSource* Source = NewObject<UScatterCargoSource>(&To);
		Source->System = System;
		Source->Count = Count;
		To.Sources.Add(Source);
		return Source;
	}

	/** Gives HomeSystem one star and one planet and builds Home's bodies. */
	void AddStarAndPlanet()
	{
		FStarDefinition& Star = HomeSystem->Stars.AddDefaulted_GetRef();
		Star.StarClass = AStar::StaticClass();
		Star.InitialTransform = FTransform(FVector(3000.0, 0.0, 0.0));
		HomeSystem->Orbits.AddDefaulted();
		FPlanetDefinition& Planet = HomeSystem->Planets.AddDefaulted_GetRef();
		Planet.PlanetClass = APlanet::StaticClass();
		HomeSystem->AssignMissingIds();
		Home->RebuildBodies();
	}

	/** Adds a Ring item on the star at the end of the list. */
	void AddRingOnStar(const int32 Count)
	{
		AddStarAndPlanet();
		Ring = NewObject<URingCargoSource>(List.Get());
		Ring->System = HomeSystem.Get();
		Ring->BodyId = HomeSystem->Stars[0].StarId;
		Ring->Count = Count;
		List->Sources.Add(Ring);
	}

	TArray<FFieldCargo> RingCargo(const FVector& Centre = FVector::ZeroVector) const
	{
		return Ring->Generate(ContextAt(Centre));
	}

	/** Adds a Thrust item on the first planet of HomeSystem at the end of the list. */
	void AddThrustItem()
	{
		Thrust = NewObject<UThrustCargoSource>(List.Get());
		Thrust->System = HomeSystem.Get();
		Thrust->BodyId = HomeSystem->Planets[0].PlanetId;
		List->Sources.Add(Thrust);
	}

	/** Gives HomeSystem a star and a planet, and adds a Thrust item on the planet at the end of the list. */
	void AddThrustOnPlanet()
	{
		AddStarAndPlanet();
		AddThrustItem();
	}

	/** The thrust's context: centre at the planet, system actor Home. */
	FCargoSourceContext ThrustContext() const
	{
		const AActor* Planet = Home->FindPlanet(Thrust->BodyId);
		FCargoSourceContext Context = ContextAt(Planet->GetActorLocation());
		Context.CentreActor = const_cast<AActor*>(Planet);
		Context.SystemActor = Home;
		return Context;
	}

	/** Thrust specs: the item's thrust actor, with every step a quarter second so the times add up exactly. */
	static constexpr float ThrustStepS = 0.25f;

	AActor* ThrustBody() const { return Home->FindPlanet(Thrust->BodyId); }

	ACargoSourceActor* BeginThrust()
	{
		return BeginSourceActor(Thrust);
	}

	/** Every live cargo's place, measured from the body's centre now. */
	TArray<FVector> OffsetsOf(const ACargoSourceActor& Source) const
	{
		TArray<FVector> Offsets;
		for (int32 Index = 0; Index < Source.GetCargoCount(); ++Index)
		{
			Offsets.Add(Source.GetCargoTransform(Index).GetLocation() - ThrustBody()->GetActorLocation());
		}
		return Offsets;
	}

	/** The thrust's settings for the specs: a jet of one cargo of a known speed and lifetime with no ease, and no explosion. */
	void SetSteadyThrust()
	{
		Thrust->Explosion.MaxCount = 0;
		Thrust->Jet = FCargoThrustEmitter();
		Thrust->Jet.EmitIntervalS = 1.f;
		Thrust->Jet.MaxCount = 10;
		Thrust->Jet.BurstCount = 1;
		Thrust->Jet.SpeedRangeCmS = FFloatInterval(500.f, 500.f);
		Thrust->Jet.SpeedMultiplierStart = 1.f;
		Thrust->Jet.SpeedMultiplierEnd = 1.f;
		Thrust->Jet.SpeedEase = ECargoEase::Linear;
		Thrust->Jet.LifetimeSRange = FFloatInterval(20.f, 20.f);
	}

	AStellarSystemActor* SpawnSystem(const FVector& Location, UStellarSystemDefinition* Definition)
	{
		AStellarSystemActor* System = World->SpawnActor<AStellarSystemActor>(Location, FRotator::ZeroRotator);
		System->Definition = Definition;
		return System;
	}

	ACargoSourceSpawner* SpawnSpawner()
	{
		ACargoSourceSpawner* Spawner = World->SpawnActor<ACargoSourceSpawner>(FieldLocation, FRotator::ZeroRotator);
		Spawner->Sources = List.Get();
		return Spawner;
	}

	int32 CargoCountOf(const ACargoSourceSpawner& Spawner) const
	{
		int32 Count = 0;
		for (const ACargoSourceActor* SourceActor : Spawner.GetSourceActors())
		{
			Count += SourceActor->GetCargoCount();
		}
		return Count;
	}

	/** Every cargo's orbit, in the order of the items. */
	TArray<FCargoOrbit> LiveOrbitsOf(const ACargoSourceSpawner& Spawner) const
	{
		TArray<FCargoOrbit> Orbits;
		for (const ACargoSourceActor* SourceActor : Spawner.GetSourceActors())
		{
			for (int32 Index = 0; Index < SourceActor->GetCargoCount(); ++Index)
			{
				Orbits.Add(SourceActor->GetCargoOrbit(Index));
			}
		}
		return Orbits;
	}

	ACargoSourceActor* SourceActorOf(const ACargoSourceSpawner& Spawner, const UCargoSource* Item) const
	{
		for (ACargoSourceActor* SourceActor : Spawner.GetSourceActors())
		{
			if (SourceActor->GetItem() == Item)
			{
				return SourceActor;
			}
		}
		return nullptr;
	}

	/** Respawn specs: the item under test, and whether it is the Ring item or the Scatter item. */
	UCargoSource* RespawnItem = nullptr;
	const int32 RespawnCount = 6;
	bool bRespawnOnRing = false;

	void SetRespawnDelayS(const float DelayS)
	{
		if (bRespawnOnRing)
		{
			Ring->RespawnDelayS = DelayS;
		}
		else
		{
			Scatter->RespawnDelayS = DelayS;
		}
	}

	/** Begins play for the item's source actor and returns it. */
	ACargoSourceActor* BeginSourceActor(const UCargoSource* Item)
	{
		ACargoSourceSpawner* Spawner = SpawnSpawner();
		Spawner->DispatchBeginPlay();
		return SourceActorOf(*Spawner, Item);
	}

	/** A ring that holds the cargo a ship would pick up. */
	ACargoRing* SpawnHoldingRing()
	{
		ACargoRing* HoldingRing = World->SpawnActor<ACargoRing>(FVector(300.0, -200.0, 50.0), FRotator::ZeroRotator);
		HoldingRing->OrbitSpeedDegS = 0.f;
		HoldingRing->DispatchBeginPlay();
		return HoldingRing;
	}

	void TickSource(ACargoSourceActor& SourceActor, const int32 Steps, const float StepS)
	{
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			SourceActor.Tick(StepS);
		}
	}

	/** Takes the cargo at Index through TakeCargoInSphere; the pickup it handed over, unset when nothing was taken. */
	TOptional<FCargoPickup> TakeCargoAt(ACargoSourceActor& Source, const int32 Index)
	{
		TOptional<FCargoPickup> Taken;
		Source.TakeCargoInSphere(Source.GetCargoTransform(Index).GetLocation(), 0.0, [&Taken](const FCargoPickup& Pickup)
		{
			if (Taken)
			{
				return false;
			}
			Taken = Pickup;
			return true;
		});
		return Taken;
	}

	/** Takes the cargo at Index from Source and holds it on Holder; whether both worked. */
	bool HoldCargoAt(ACargoSourceActor& Source, const int32 Index, ACargoRing& Holder)
	{
		const TOptional<FCargoPickup> Taken = TakeCargoAt(Source, Index);
		return Taken && Holder.PickUp(*Taken);
	}

	int32 CountLinesOf(const ACargoSourceSpawner& Spawner) const
	{
		int32 Lines = 0;
		for (const ACargoSourceActor* SourceActor : Spawner.GetSourceActors())
		{
			Lines += SourceActor->GetEditorLines()->BatchedLines.Num();
		}
		return Lines;
	}

	int32 CountInstancesOf(const ACargoSourceSpawner& Spawner) const
	{
		int32 Instances = 0;
		for (const ACargoSourceActor* SourceActor : Spawner.GetSourceActors())
		{
			Instances += SourceActor->GetCargoMesh()->GetInstanceCount();
		}
		return Instances;
	}

	template <typename ActorType>
	int32 CountInWorld() const
	{
		int32 Count = 0;
		for (TActorIterator<ActorType> It(World); It; ++It)
		{
			++Count;
		}
		return Count;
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

	/** The angle of a start axis about +Z, in degrees from the axis the generators start from (GetAnyPerpendicular of +Z). */
	static double StartAngleDeg(const FCargoOrbit& Orbit)
	{
		const FVector Reference = UCargoSource::GetAnyPerpendicular(FVector::UpVector);
		const FVector Across = FVector::CrossProduct(FVector::UpVector, Reference);
		return FMath::RadiansToDegrees(FMath::Atan2(Orbit.StartAxis.Dot(Across), Orbit.StartAxis.Dot(Reference)));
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

END_DEFINE_SPEC(FCargoSourcesSpec)

void FCargoSourcesSpec::Define()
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
		Ring = nullptr;
		Belt = nullptr;
		Thrust = nullptr;
		RespawnItem = nullptr;
		Home = nullptr;
		List.Reset();
		HomeSystem.Reset();
	});

	Describe("source actors", [this]()
	{
		It("makes one actor per resolvable item, of the item's class, attached to the item's centre actor", [this]()
		{
			AddRingOnStar(10);
			AddThrustItem();
			AddScatter(*List, NewObject<UStellarSystemDefinition>(List.Get()), 9);

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			Spawner->RefreshPreview();

			if (!TestEqual(TEXT("an actor for each item with a centre, none for the skipped one"), Spawner->GetSourceActors().Num(), 3))
			{
				return;
			}
			const TArray<TObjectPtr<ACargoSourceActor>>& Actors = Spawner->GetSourceActors();
			TestTrue(TEXT("scatter actor"), Actors[0]->GetClass() == ACargoScatterActor::StaticClass());
			TestTrue(TEXT("ring actor"), Actors[1]->GetClass() == ACargoRingActor::StaticClass());
			TestTrue(TEXT("thrust actor"), Actors[2]->GetClass() == ACargoThrustActor::StaticClass());
			TestTrue(TEXT("scatter item"), Actors[0]->GetItem() == Scatter);
			TestTrue(TEXT("ring item"), Actors[1]->GetItem() == Ring);
			TestTrue(TEXT("thrust item"), Actors[2]->GetItem() == Thrust);
			TestTrue(TEXT("scatter on the system actor"), Actors[0]->GetAttachParentActor() == Home);
			TestTrue(TEXT("ring on the star"), Actors[1]->GetAttachParentActor() == Home->FindStar(Ring->BodyId));
			TestTrue(TEXT("thrust on the planet"), Actors[2]->GetAttachParentActor() == Home->FindPlanet(Thrust->BodyId));
			TestEqual(TEXT("no other source actor in the world"), CountInWorld<ACargoSourceActor>(), 3);
		});

		It("spawns each actor's own Count of cargo, exactly once", [this]()
		{
			Scatter->Count = 5;
			AddRingOnStar(4);

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->RefreshPreview();
			Spawner->DispatchBeginPlay();
			if (!TestEqual(TEXT("two actors"), Spawner->GetSourceActors().Num(), 2))
			{
				return;
			}
			TestEqual(TEXT("scatter cargo"), Spawner->GetSourceActors()[0]->GetCargoCount(), 5);
			TestEqual(TEXT("ring cargo"), Spawner->GetSourceActors()[1]->GetCargoCount(), 4);
			TestEqual(TEXT("no cargo twice in the world"), CountInstancesOf(*Spawner), 9);
			TestEqual(TEXT("no cargo actor"), CountInWorld<ACargoActor>(), 0);
		});

		It("previews each actor with its own item's cargo definition", [this]()
		{
			TStrongObjectPtr<UCargoDefinition> First(NewObject<UCargoDefinition>());
			First->Colour = FLinearColor(0.25f, 0.5f, 0.75f);
			TStrongObjectPtr<UCargoDefinition> Second(NewObject<UCargoDefinition>());
			Second->Colour = FLinearColor(0.9f, 0.1f, 0.2f);
			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(FVector(80000.0, 0.0, 0.0), OtherSystem);
			Scatter->Cargo = First.Get();
			UScatterCargoSource* Other = AddScatter(*List, OtherSystem, 3);
			Other->Cargo = Second.Get();

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->RefreshPreview();
			if (!TestEqual(TEXT("two actors"), Spawner->GetSourceActors().Num(), 2))
			{
				return;
			}
			const TArray<float>& FirstData = Spawner->GetSourceActors()[0]->GetCargoMesh()->GetCustomPrimitiveData().Data;
			const TArray<float>& SecondData = Spawner->GetSourceActors()[1]->GetCargoMesh()->GetCustomPrimitiveData().Data;
			if (!TestTrue(TEXT("both carry the colour"), FirstData.Num() >= 4 && SecondData.Num() >= 4))
			{
				return;
			}
			TestEqual(TEXT("first red"), FirstData[1], First->Colour.R);
			TestEqual(TEXT("second red"), SecondData[1], Second->Colour.R);
			TestEqual(TEXT("second blue"), SecondData[3], Second->Colour.B);
		});

		It("destroys the actors and makes them again on each refresh, and destroys them with the spawner", [this]()
		{
			AddRingOnStar(4);
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->RefreshPreview();
			TArray<TWeakObjectPtr<ACargoSourceActor>> First;
			for (ACargoSourceActor* SourceActor : Spawner->GetSourceActors())
			{
				First.Add(SourceActor);
			}
			TestEqual(TEXT("two actors"), First.Num(), 2);

			Spawner->RefreshPreview();
			TestEqual(TEXT("still two actors"), Spawner->GetSourceActors().Num(), 2);
			TestEqual(TEXT("no duplicates in the world"), CountInWorld<ACargoSourceActor>(), 2);
			for (const TWeakObjectPtr<ACargoSourceActor>& Old : First)
			{
				TestFalse(TEXT("the first actors are gone"), Old.IsValid());
			}

			Spawner->Destroy();
			TestEqual(TEXT("none left with the spawner"), CountInWorld<ACargoSourceActor>(), 0);
		});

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

		It("flattens the shell to MaxHeightCm along the centre actor's up axis", [this]()
		{
			Scatter->MaxHeightCm = Scatter->MaxRadiusCm * 0.25f;
			FCargoSourceContext Context = ContextAt(FieldLocation);
			Context.CentreActor = Home;
			const double HeightShare = 0.25;
			double Highest = 0.0;
			for (FCargoOrbit Orbit : OrbitsOf(Context))
			{
				for (int32 Step = 0; Step < 16; ++Step)
				{
					Orbit.AngleRad = UE_TWO_PI * Step / 16;
					const FVector Offset = Orbit.GetPoint() - Home->GetActorLocation();
					const FVector OnSphere(Offset.X, Offset.Y, Offset.Z / HeightShare);
					TestEqual(TEXT("on the ellipsoid of the orbit's radius"), OnSphere.Size(), Orbit.RadiusCm, 0.01);
					Highest = FMath::Max(Highest, FMath::Abs(Offset.Z));
				}
			}
			TestTrue(TEXT("no cargo above MaxHeightCm"), Highest <= Scatter->MaxHeightCm + 0.01);
			TestTrue(TEXT("the height is used"), Highest > Scatter->MaxHeightCm * 0.5);
		});

		It("centres the shell on the context's centre", [this]()
		{
			const FVector CentreLocation(-40000.0, 20000.0, 0.0);
			const FCargoOrbit Orbit = OrbitsOf(ContextAt(CentreLocation))[0];
			const double Distance = FVector::Dist(Orbit.GetPoint(), CentreLocation);
			TestTrue(TEXT("in the shell round the centre"), Distance >= Scatter->MinRadiusCm - 0.01 && Distance <= Scatter->MaxRadiusCm + 0.01);
		});
	});

	Describe("ring", [this]()
	{
		BeforeEach([this]()
		{
			Scatter->Count = 0;
			AddRingOnStar(40);
		});

		It("lists the star IDs, then the planet IDs, of its system, and none without a system", [this]()
		{
			const TArray<FName> Expected = {HomeSystem->Stars[0].StarId, HomeSystem->Planets[0].PlanetId};
			TestTrue(TEXT("star then planet"), Ring->GetBodyIdOptions() == Expected);
			Ring->System = nullptr;
			TestEqual(TEXT("no system"), Ring->GetBodyIdOptions().Num(), 0);
		});

		It("centres its cargo on the star with its ID, and each orbit follows that star", [this]()
		{
			const AStar* Star = Home->FindStar(Ring->BodyId);
			TestNotNull(TEXT("star built"), Star);
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			const ACargoSourceActor* RingActor = SourceActorOf(*Spawner, Ring);
			if (!TestNotNull(TEXT("ring actor"), RingActor))
			{
				return;
			}
			TestEqual(TEXT("ring cargo"), RingActor->GetCargoCount(), 40);
			for (int32 Index = 0; Index < RingActor->GetCargoCount(); ++Index)
			{
				TestTrue(TEXT("centre actor is the star"), RingActor->GetCargoOrbit(Index).CentreActor.Get() == Star);
				TestTrue(TEXT("centre is the star's location"), RingActor->GetCargoOrbit(Index).CentreCm.Equals(Star->GetActorLocation()));
			}
		});

		It("leaves out an item whose BodyId is not in the system, without a crash", [this]()
		{
			Ring->BodyId = TEXT("star-9");
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			Spawner->DispatchBeginPlay();
			TestEqual(TEXT("no actor"), Spawner->GetSourceActors().Num(), 1);
			TestEqual(TEXT("nothing spawned"), CargoCountOf(*Spawner), 0);
		});

		It("puts every radius between the inner and the outer radius, and turns every cargo the same way", [this]()
		{
			const FVector RingNormal = Ring->PlaneRotation.RotateVector(FVector::UpVector);
			const TArray<FFieldCargo> Generated = RingCargo();
			TestEqual(TEXT("count"), Generated.Num(), 40);
			for (const FFieldCargo& One : Generated)
			{
				const FCargoOrbit& Orbit = One.Orbit;
				TestTrue(TEXT("radius in the ring"), Orbit.RadiusCm >= Ring->InnerRadiusCm - 0.01 && Orbit.RadiusCm <= Ring->OuterRadiusCm + 0.01);
				TestEqual(TEXT("start unit"), Orbit.StartAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("tangent unit"), Orbit.TangentAxis.Size(), 1.0, 1e-6);
				TestEqual(TEXT("perpendicular"), FVector::DotProduct(Orbit.StartAxis, Orbit.TangentAxis), 0.0, 1e-6);
				const FVector OrbitNormal = FVector::CrossProduct(Orbit.StartAxis, Orbit.TangentAxis);
				TestTrue(TEXT("turns the same way as the ring"), OrbitNormal.Dot(RingNormal) > 0.0);
				TestTrue(TEXT("positive speed"), Orbit.AngularSpeedRadS > 0.0);
				const double SpeedCmS = Orbit.AngularSpeedRadS * Orbit.RadiusCm;
				TestTrue(TEXT("speed in range"), SpeedCmS >= Ring->SpeedRangeCmS.Min - 0.01 && SpeedCmS <= Ring->SpeedRangeCmS.Max + 0.01);
			}
		});

		It("makes every orbit flat, with the ring normal as its normal", [this]()
		{
			for (const FRotator& Rotation : {FRotator::ZeroRotator, FRotator(20.0, 40.0, 15.0)})
			{
				Ring->PlaneRotation = Rotation;
				const FVector RingNormal = Rotation.RotateVector(FVector::UpVector);
				for (const FFieldCargo& One : RingCargo())
				{
					TestTrue(TEXT("normal is the ring normal"),
						FVector::CrossProduct(One.Orbit.StartAxis, One.Orbit.TangentAxis).Equals(RingNormal, 1e-6));
				}
			}
		});

		It("gives every cargo a height offset in HeightRangeCm, and not the same for all", [this]()
		{
			Ring->HeightRangeCm = FFloatInterval(-300.f, 500.f);
			TSet<double> Distinct;
			for (const FFieldCargo& One : RingCargo())
			{
				TestTrue(TEXT("offset in range"),
					One.Orbit.HeightOffsetCm >= Ring->HeightRangeCm.Min - 0.01 && One.Orbit.HeightOffsetCm <= Ring->HeightRangeCm.Max + 0.01);
				Distinct.Add(One.Orbit.HeightOffsetCm);
			}
			TestTrue(TEXT("offsets differ"), Distinct.Num() > 1);

			Ring->HeightRangeCm = FFloatInterval(0.f, 0.f);
			for (const FFieldCargo& One : RingCargo())
			{
				TestEqual(TEXT("no offset"), One.Orbit.HeightOffsetCm, 0.0);
			}
		});

		It("keeps a cargo's distance from the ring plane equal to its offset as it ticks", [this]()
		{
			Ring->PlaneRotation = FRotator(20.0, 40.0, 15.0);
			const FVector RingNormal = Ring->PlaneRotation.RotateVector(FVector::UpVector);
			const AStar* Star = Home->FindStar(Ring->BodyId);
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			ACargoSourceActor* RingActor = SourceActorOf(*Spawner, Ring);
			if (!TestNotNull(TEXT("ring actor"), RingActor) || !TestTrue(TEXT("cargo"), RingActor->GetCargoCount() > 0))
			{
				return;
			}
			for (int32 TickIndex = 0; TickIndex < 3; ++TickIndex)
			{
				RingActor->Tick(2.f);
				for (int32 Index = 0; Index < RingActor->GetCargoCount(); ++Index)
				{
					const double Distance = FVector::DotProduct(RingActor->GetCargoTransform(Index).GetLocation() - Star->GetActorLocation(), RingNormal);
					TestEqual(TEXT("distance from the plane is the offset"), Distance, RingActor->GetCargoOrbit(Index).HeightOffsetCm, 0.05);
				}
			}
		});

		It("applies the centre actor's rotation, then PlaneRotation, to up to get the ring normal", [this]()
		{
			AStar* Star = Home->FindStar(Ring->BodyId);
			Star->SetActorRotation(FRotator(0.0, 90.0, 0.0));
			Ring->PlaneRotation = FRotator(0.0, 0.0, 90.0);
			FCargoSourceContext Context = ContextAt(Star->GetActorLocation());
			Context.CentreActor = Star;
			const FVector Expected = (Star->GetActorQuat() * Ring->PlaneRotation.Quaternion()).RotateVector(FVector::UpVector);
			TestFalse(TEXT("differs from PlaneRotation alone"), Expected.Equals(Ring->PlaneRotation.RotateVector(FVector::UpVector), 0.1));
			for (const FFieldCargo& One : Ring->Generate(Context))
			{
				TestTrue(TEXT("normal is the rotated ring normal"),
					FVector::CrossProduct(One.Orbit.StartAxis, One.Orbit.TangentAxis).Equals(Expected, 1e-6));
			}
		});

		It("gives the same cargo for the same seed, and keeps the earlier cargo when Count grows", [this]()
		{
			const TArray<FFieldCargo> First = RingCargo();
			const TArray<FFieldCargo> Again = RingCargo();
			Ring->Count = 50;
			const TArray<FFieldCargo> More = RingCargo();
			for (int32 Index = 0; Index < First.Num(); ++Index)
			{
				TestTrue(TEXT("same seed, same orbit"), IsSameStart(First[Index].Orbit, Again[Index].Orbit));
				TestTrue(TEXT("a larger Count keeps it"), IsSameStart(First[Index].Orbit, More[Index].Orbit));
			}
		});

		It("draws the inner and the outer circle at the lowest and at the highest height as its range", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->bDrawPreview = false;
			Spawner->bDrawOrbits = false;
			Spawner->bDrawRange = true;
			Spawner->RefreshPreview();
			const ACargoSourceActor* RingActor = SourceActorOf(*Spawner, Ring);
			if (!TestNotNull(TEXT("ring actor"), RingActor))
			{
				return;
			}
			constexpr int32 SegmentsPerCircle = 24;
			TestEqual(TEXT("four circles"), RingActor->GetEditorLines()->BatchedLines.Num(), 4 * SegmentsPerCircle);
		});

#if WITH_EDITOR
		It("rejects a BodyId that is empty or not in the system when the list is validated", [this]()
		{
			FDataValidationContext Valid;
			TestTrue(TEXT("a known star"), List->IsDataValid(Valid) != EDataValidationResult::Invalid);
			Ring->BodyId = TEXT("star-9");
			FDataValidationContext Unknown;
			TestTrue(TEXT("unknown BodyId"), List->IsDataValid(Unknown) == EDataValidationResult::Invalid);
			Ring->BodyId = NAME_None;
			FDataValidationContext None;
			TestTrue(TEXT("no BodyId"), List->IsDataValid(None) == EDataValidationResult::Invalid);
		});

		It("keeps the inner radius at or below the outer radius", [this]()
		{
			Ring->InnerRadiusCm = Ring->OuterRadiusCm + 500.f;
			FPropertyChangedEvent Event(FindFProperty<FProperty>(URingCargoSource::StaticClass(), GET_MEMBER_NAME_CHECKED(URingCargoSource, InnerRadiusCm)));
			Ring->PostEditChangeProperty(Event);
			TestEqual(TEXT("inner clamped"), Ring->InnerRadiusCm, Ring->OuterRadiusCm);
		});

		It("keeps the height range's minimum at or below its maximum", [this]()
		{
			const FProperty* Property = FindFProperty<FProperty>(URingCargoSource::StaticClass(), GET_MEMBER_NAME_CHECKED(URingCargoSource, HeightRangeCm));
			Ring->HeightRangeCm = FFloatInterval(400.f, 100.f);
			FPropertyChangedEvent Event(const_cast<FProperty*>(Property));
			Ring->PostEditChangeProperty(Event);
			TestTrue(TEXT("ordered"), Ring->HeightRangeCm.Min <= Ring->HeightRangeCm.Max);
		});
#endif
	});

	Describe("belt", [this]()
	{
		BeforeEach([this]()
		{
			Scatter->Count = 0;
			AddStarAndPlanet();
			Belt = NewObject<UBeltCargoSource>(List.Get());
			Belt->System = HomeSystem.Get();
			Belt->BodyId = HomeSystem->Stars[0].StarId;
			Belt->SegmentCount = 4;
			Belt->SegmentArcDeg = 30.f;
			Belt->ClustersPerSegment = 2;
			Belt->ClusterRadiusCm = 500.f;
			Belt->InnerRadiusCm = 20000.f;
			Belt->OuterRadiusCm = 22000.f;
			Belt->HeightRangeCm = FFloatInterval(-300.f, 300.f);
			Belt->Count = 80;
			List->Sources.Add(Belt);
		});

		It("keeps every cargo in a segment's arc and turns the belt as one", [this]()
		{
			const TArray<FFieldCargo> Generated = Belt->Generate(ContextAt(FVector::ZeroVector));
			if (!TestEqual(TEXT("count"), Generated.Num(), 80))
			{
				return;
			}
			const double FirstSpeed = Generated[0].Orbit.AngularSpeedRadS;
			TestTrue(TEXT("positive speed"), FirstSpeed > 0.0);

			const double SegmentSpanDeg = 360.0 / Belt->SegmentCount;
			const double MarginDeg = FMath::RadiansToDegrees(double(Belt->ClusterRadiusCm) / (Belt->InnerRadiusCm - Belt->ClusterRadiusCm));
			for (const FFieldCargo& One : Generated)
			{
				const FCargoOrbit& Orbit = One.Orbit;
				TestEqual(TEXT("the belt turns as one"), Orbit.AngularSpeedRadS, FirstSpeed, 1e-9);
				const double AngleDeg = StartAngleDeg(Orbit);
				// Shifting by the margin before the modulo keeps a small negative angle in its own segment.
				double InSegmentDeg = FMath::Fmod(AngleDeg + MarginDeg, SegmentSpanDeg);
				InSegmentDeg = (InSegmentDeg < 0.0 ? InSegmentDeg + SegmentSpanDeg : InSegmentDeg) - MarginDeg;
				TestTrue(TEXT("start angle in a segment's arc"), InSegmentDeg <= Belt->SegmentArcDeg + MarginDeg);
				TestTrue(TEXT("radius near the belt"),
					Orbit.RadiusCm >= Belt->InnerRadiusCm - Belt->ClusterRadiusCm - 0.01 && Orbit.RadiusCm <= Belt->OuterRadiusCm + Belt->ClusterRadiusCm + 0.01);
				TestTrue(TEXT("height near the belt"),
					Orbit.HeightOffsetCm >= Belt->HeightRangeCm.Min - Belt->ClusterRadiusCm - 0.01
						&& Orbit.HeightOffsetCm <= Belt->HeightRangeCm.Max + Belt->ClusterRadiusCm + 0.01);
			}
		});

		It("gives the same cargo for the same seed, and keeps the earlier cargo when Count grows", [this]()
		{
			Belt->Count = 40;
			const TArray<FFieldCargo> First = Belt->Generate(ContextAt(FVector::ZeroVector));
			Belt->Count = 80;
			const TArray<FFieldCargo> More = Belt->Generate(ContextAt(FVector::ZeroVector));
			if (!TestEqual(TEXT("first count"), First.Num(), 40) || !TestEqual(TEXT("more count"), More.Num(), 80))
			{
				return;
			}
			for (int32 Index = 0; Index < First.Num(); ++Index)
			{
				TestTrue(TEXT("a larger Count keeps the orbit"), IsSameStart(First[Index].Orbit, More[Index].Orbit));
				TestEqual(TEXT("a larger Count keeps the height"), First[Index].Orbit.HeightOffsetCm, More[Index].Orbit.HeightOffsetCm);
			}
		});

		It("moves and shortens the segments by their own draws when SegmentRandomness is 1", [this]()
		{
			Belt->SegmentRandomness = 1.f;
			const TArray<FFieldCargo> Generated = Belt->Generate(ContextAt(FVector::ZeroVector));
			if (!TestEqual(TEXT("count"), Generated.Num(), 80))
			{
				return;
			}
			const double SegmentSpanDeg = 360.0 / Belt->SegmentCount;
			const double MarginDeg = FMath::RadiansToDegrees(double(Belt->ClusterRadiusCm) / (Belt->InnerRadiusCm - Belt->ClusterRadiusCm));
			double LatestInShareDeg = -MarginDeg;
			for (int32 Index = 0; Index < Generated.Num(); ++Index)
			{
				const int32 SegmentIndex = (Index % (Belt->SegmentCount * Belt->ClustersPerSegment)) / Belt->ClustersPerSegment;
				// Shifting by the margin before the modulo keeps a small negative angle and the wrap at 360 in the right share.
				double InShareDeg = FMath::Fmod(StartAngleDeg(Generated[Index].Orbit) - SegmentIndex * SegmentSpanDeg + MarginDeg, 360.0);
				InShareDeg = (InShareDeg < 0.0 ? InShareDeg + 360.0 : InShareDeg) - MarginDeg;
				TestTrue(TEXT("in its own share"), InShareDeg >= -MarginDeg && InShareDeg <= SegmentSpanDeg + MarginDeg);
				LatestInShareDeg = FMath::Max(LatestInShareDeg, InShareDeg);
			}
			TestTrue(TEXT("some segment starts later than an even split puts it"), LatestInShareDeg > Belt->SegmentArcDeg + MarginDeg);
		});

		It("gives another layout for another SeedOffset, and the same one for the same", [this]()
		{
			const TArray<FFieldCargo> First = Belt->Generate(ContextAt(FVector::ZeroVector));
			const TArray<FFieldCargo> Again = Belt->Generate(ContextAt(FVector::ZeroVector));
			Belt->SeedOffset = 7;
			const TArray<FFieldCargo> Other = Belt->Generate(ContextAt(FVector::ZeroVector));
			if (!TestEqual(TEXT("same count"), First.Num(), Other.Num()) || !TestEqual(TEXT("again count"), First.Num(), Again.Num()))
			{
				return;
			}
			bool bAnyDiffers = false;
			for (int32 Index = 0; Index < First.Num(); ++Index)
			{
				TestTrue(TEXT("same offset, same orbit"), IsSameStart(First[Index].Orbit, Again[Index].Orbit));
				TestEqual(TEXT("same offset, same height"), First[Index].Orbit.HeightOffsetCm, Again[Index].Orbit.HeightOffsetCm);
				bAnyDiffers |= !IsSameStart(First[Index].Orbit, Other[Index].Orbit);
			}
			TestTrue(TEXT("another offset, another layout"), bAnyDiffers);
		});
	});

	Describe("thrust", [this]()
	{
		BeforeEach([this]()
		{
			Scatter->Count = 0;
			AddThrustOnPlanet();
			SetSteadyThrust();
		});

		It("evaluates the ease presets at 0, a quarter, a half and 1", [this]()
		{
			struct FEaseCase
			{
				ECargoEase Ease;
				float Quarter;
				float Half;
			};
			const FEaseCase Cases[] = {
				{ECargoEase::Linear, 0.25f, 0.5f},
				{ECargoEase::EaseIn, 0.0625f, 0.25f},
				{ECargoEase::EaseOut, 0.4375f, 0.75f},
				{ECargoEase::EaseInOut, 0.125f, 0.5f},
			};
			for (const FEaseCase& Case : Cases)
			{
				TestEqual(TEXT("at 0"), UThrustCargoSource::EvaluateEase(Case.Ease, 0.f), 0.f, 1e-6f);
				TestEqual(TEXT("at a quarter"), UThrustCargoSource::EvaluateEase(Case.Ease, 0.25f), Case.Quarter, 1e-6f);
				TestEqual(TEXT("at a half"), UThrustCargoSource::EvaluateEase(Case.Ease, 0.5f), Case.Half, 1e-6f);
				TestEqual(TEXT("at 1"), UThrustCargoSource::EvaluateEase(Case.Ease, 1.f), 1.f, 1e-6f);
			}
		});

		It("places nothing before play", [this]()
		{
			TestEqual(TEXT("no start points"), Thrust->Generate(ThrustContext()).Num(), 0);
		});

		It("emits BurstCount cargo on the first tick", [this]()
		{
			Thrust->Jet.BurstCount = 3;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			TestEqual(TEXT("nothing before the first tick"), Source->GetCargoCount(), 0);
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("one burst"), Source->GetCargoCount(), 3);
			TestEqual(TEXT("drawn"), Source->GetCargoMesh()->GetInstanceCount(), 3);
		});

		It("emits once per EmitIntervalS", [this]()
		{
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			TickSource(*Source, 3, ThrustStepS);
			TestEqual(TEXT("one emission at 0.75 s"), Source->GetCargoCount(), 1);
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("two emissions at 1 s"), Source->GetCargoCount(), 2);
			TickSource(*Source, 4, ThrustStepS);
			TestEqual(TEXT("three emissions at 2 s"), Source->GetCargoCount(), 3);
		});

		It("never has more than MaxCount alive", [this]()
		{
			Thrust->Jet.MaxCount = 3;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			for (int32 Step = 0; Step < 40; ++Step)
			{
				Source->Tick(ThrustStepS);
				TestTrue(TEXT("at most MaxCount"), Source->GetCargoCount() <= 3);
			}
			TestEqual(TEXT("full"), Source->GetCargoCount(), 3);
			TestEqual(TEXT("drawn"), Source->GetCargoMesh()->GetInstanceCount(), 3);
		});

		It("cuts a burst to the room left under MaxCount", [this]()
		{
			Thrust->Jet.MaxCount = 4;
			Thrust->Jet.BurstCount = 3;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("first burst"), Source->GetCargoCount(), 3);
			TickSource(*Source, 3, ThrustStepS);
			TestEqual(TEXT("second burst cut to the room left"), Source->GetCargoCount(), 4);
		});

		It("emits every missed emission when one tick is longer than the interval", [this]()
		{
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(3.5f);
			TestEqual(TEXT("emissions at 0, 1, 2 and 3 s"), Source->GetCargoCount(), 4);

			TArray<double> Distances;
			for (const FVector& Offset : OffsetsOf(*Source))
			{
				Distances.Add(Offset.Size());
			}
			Distances.Sort();
			const double ExpectedAges[] = {0.5, 1.5, 2.5, 3.5};
			for (int32 Index = 0; Index < Distances.Num() && Index < 4; ++Index)
			{
				TestEqual(TEXT("each has the age it would have"), Distances[Index], 500.0 * ExpectedAges[Index], 0.5);
			}
		});

		It("keeps every direction inside the cone, for a body above the system actor and for one below", [this]()
		{
			Thrust->Jet.MaxCount = 30;
			Thrust->Jet.BurstCount = 30;
			for (const FVector& Axis : {FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, -1.0)})
			{
				ThrustBody()->SetActorLocation(FieldLocation + Axis * 5000.0);
				ACargoSourceActor* Source = BeginThrust();
				if (!TestNotNull(TEXT("source actor"), Source))
				{
					return;
				}
				Source->Tick(ThrustStepS);
				const TArray<FVector> Offsets = OffsetsOf(*Source);
				TestEqual(TEXT("burst"), Offsets.Num(), 30);
				for (const FVector& Offset : Offsets)
				{
					const double AngleDeg = FMath::RadiansToDegrees(
						FMath::Acos(FMath::Clamp(Offset.GetSafeNormal().Dot(Thrust->GetJetAxis(ThrustContext())), -1.0, 1.0)));
					TestTrue(TEXT("within the half angle"), AngleDeg <= Thrust->Jet.ConeHalfAngleDeg + 0.01);
				}
			}
		});

		It("sends cargo to both sides of the axis with a half angle of 180", [this]()
		{
			Thrust->Jet.ConeHalfAngleDeg = 180.f;
			Thrust->Jet.MaxCount = 40;
			Thrust->Jet.BurstCount = 40;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			int32 Above = 0;
			int32 Below = 0;
			for (const FVector& Offset : OffsetsOf(*Source))
			{
				(Offset.Z > 0.0 ? Above : Below) += 1;
			}
			TestTrue(TEXT("some above the body"), Above > 0);
			TestTrue(TEXT("some below the body"), Below > 0);
		});

		It("gives each cargo a base speed inside SpeedRangeCmS", [this]()
		{
			Thrust->Jet.SpeedRangeCmS = FFloatInterval(400.f, 800.f);
			Thrust->Jet.MaxCount = 20;
			Thrust->Jet.BurstCount = 20;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			double Lowest = TNumericLimits<double>::Max();
			double Highest = 0.0;
			for (const FVector& Offset : OffsetsOf(*Source))
			{
				const double SpeedCmS = Offset.Size() / ThrustStepS;
				TestTrue(TEXT("inside the range"), SpeedCmS >= 400.0 - 0.5 && SpeedCmS <= 800.0 + 0.5);
				Lowest = FMath::Min(Lowest, SpeedCmS);
				Highest = FMath::Max(Highest, SpeedCmS);
			}
			TestTrue(TEXT("not one speed for all"), Highest - Lowest > 50.0);
		});

		It("moves a cargo by speed times age from the body when the multiplier is 1", [this]()
		{
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			TickSource(*Source, 7, ThrustStepS);
			TestEqual(TEXT("distance after 2 s"), FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()), 1000.0, 0.5);
		});

		It("slows the cargo towards the end of its life when the multiplier ends at 0", [this]()
		{
			Thrust->Jet.MaxCount = 1;
			Thrust->Jet.SpeedMultiplierEnd = 0.f;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			TArray<double> Distances;
			Distances.Add(FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()));
			for (int32 Step = 0; Step < 78; ++Step)
			{
				Source->Tick(ThrustStepS);
				Distances.Add(FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()));
			}
			const double FirstStep = Distances[1] - Distances[0];
			const double LastStep = Distances.Last() - Distances.Last(1);
			TestTrue(TEXT("still going out"), LastStep > 0.0);
			TestTrue(TEXT("the last step is shorter than the first"), LastStep < FirstStep * 0.1);
		});

		It("brings the cargo back near the body at the end of life when the multiplier goes from 1 to -1", [this]()
		{
			Thrust->Jet.MaxCount = 1;
			Thrust->Jet.SpeedMultiplierEnd = -1.f;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			double Farthest = 0.0;
			double Last = 0.0;
			for (int32 Step = 0; Step < 78; ++Step)
			{
				Source->Tick(ThrustStepS);
				Last = FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation());
				Farthest = FMath::Max(Farthest, Last);
			}
			TestTrue(TEXT("went far out"), Farthest > 2000.0);
			TestTrue(TEXT("back near the body"), Last < Farthest * 0.1);
		});

		It("emits the jet and the explosion at once, the explosion to both sides of the jet's axis", [this]()
		{
			Thrust->Explosion = FCargoThrustEmitter();
			Thrust->Explosion.MaxCount = 20;
			Thrust->Explosion.BurstCount = 20;
			Thrust->Explosion.ConeHalfAngleDeg = 180.f;
			Thrust->Explosion.EmitIntervalS = 5.f;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("one of the jet and one burst"), Source->GetCargoCount(), 21);
			const FVector JetAxis = Thrust->GetJetAxis(ThrustContext());
			int32 AgainstJet = 0;
			for (const FVector& Offset : OffsetsOf(*Source))
			{
				AgainstJet += Offset.Dot(JetAxis) < 0.0 ? 1 : 0;
			}
			TestTrue(TEXT("some cargo go against the jet"), AgainstJet > 0);
			TickSource(*Source, 4, ThrustStepS);
			TestEqual(TEXT("the jet goes on between explosions"), Source->GetCargoCount(), 22);
		});

		It("explodes again after the explosion's interval", [this]()
		{
			Thrust->Jet.MaxCount = 0;
			Thrust->Explosion = FCargoThrustEmitter();
			Thrust->Explosion.MaxCount = 40;
			Thrust->Explosion.BurstCount = 10;
			Thrust->Explosion.EmitIntervalS = 2.f;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("first explosion"), Source->GetCargoCount(), 10);
			TickSource(*Source, 6, ThrustStepS);
			TestEqual(TEXT("nothing more before the interval"), Source->GetCargoCount(), 10);
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("second explosion at 2 s"), Source->GetCargoCount(), 20);
		});

		It("destroys a cargo at the end of its lifetime and fills its place with a later emission", [this]()
		{
			Thrust->Jet.MaxCount = 1;
			Thrust->Jet.LifetimeSRange = FFloatInterval(2.f, 2.f);
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			TickSource(*Source, 6, ThrustStepS);
			TestEqual(TEXT("alive before the end, at speed times age"),
				FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()), 500.0 * 1.75, 0.5);
			Source->Tick(ThrustStepS);
			if (TestEqual(TEXT("the place is filled"), Source->GetCargoCount(), 1))
			{
				TestTrue(TEXT("by a new cargo, born at the body"),
					FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()) < 0.5);
			}
			TestEqual(TEXT("one cargo drawn"), Source->GetCargoMesh()->GetInstanceCount(), 1);
		});

		It("frees the place of a picked-up cargo, leaves the cargo on the ring and fills the place later", [this]()
		{
			Thrust->Jet.MaxCount = 1;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			const TOptional<FCargoPickup> Taken = TakeCargoAt(*Source, 0);
			ACargoRing* HoldingRing = SpawnHoldingRing();
			if (!TestTrue(TEXT("taken"), Taken.IsSet()) || !TestTrue(TEXT("picked up"), HoldingRing->PickUp(*Taken)))
			{
				return;
			}

			Source->Tick(ThrustStepS);
			TestEqual(TEXT("the place is empty"), Source->GetCargoCount(), 0);
			TickSource(*Source, 2, ThrustStepS);
			if (!TestEqual(TEXT("filled by the next emission"), Source->GetCargoCount(), 1))
			{
				return;
			}
			TestTrue(TEXT("not the picked-up cargo, which would be further out"),
				FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()) < 200.0);

			TickSource(*Source, 40, ThrustStepS);
			TestEqual(TEXT("still held by the ring"), HoldingRing->GetHeldCount(), 1);
			TestEqual(TEXT("drawn once"), Source->GetCargoMesh()->GetInstanceCount(), Source->GetCargoCount());
		});

		It("follows its body when the body moves", [this]()
		{
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			ThrustBody()->SetActorLocation(ThrustBody()->GetActorLocation() + FVector(3000.0, -2000.0, 500.0));
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("still speed times age from the body"),
				FVector::Dist(Source->GetCargoTransform(0).GetLocation(), ThrustBody()->GetActorLocation()), 500.0 * 2.0 * ThrustStepS, 0.5);
		});

		It("scales the mesh from 0 at birth to full after ScaleInS and back to 0 at the end of life", [this]()
		{
			Thrust->Jet.MaxCount = 1;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(0.001f);
			if (!TestTrue(TEXT("emitted"), Source->GetCargoCount() > 0))
			{
				return;
			}
			const double BornMesh = Source->GetCargoTransform(0).GetScale3D().GetMax();

			Source->Tick(4.999f);
			const double FullMesh = Source->GetCargoTransform(0).GetScale3D().GetMax();
			TestTrue(TEXT("a full size exists"), FullMesh > 0.0);
			TestTrue(TEXT("mesh 0 at birth"), BornMesh < FullMesh * 1e-3);

			Source->Tick(14.f);
			TestEqual(TEXT("mesh half way down the shrink"), Source->GetCargoTransform(0).GetScale3D().GetMax(), FullMesh * 0.5, FullMesh * 1e-3);
			Source->Tick(0.999f);
			TestTrue(TEXT("mesh 0 at the end"), Source->GetCargoTransform(0).GetScale3D().GetMax() < FullMesh * 1e-3);
		});

		It("points the jet from the system actor to a body that does not orbit, and turns it as the body moves", [this]()
		{
			APlanet* Planet = CastChecked<APlanet>(ThrustBody());
			Planet->OrbitalSpeedDegS = 0.f;
			Planet->SetActorLocation(FieldLocation + FVector(5000.0, 0.0, 0.0));
			TestTrue(TEXT("away from the system"), Thrust->GetJetAxis(ThrustContext()).Equals(FVector::ForwardVector, 1e-6));
			Planet->SetActorLocation(FieldLocation + FVector(0.0, -5000.0, 0.0));
			TestTrue(TEXT("follows the body"), Thrust->GetJetAxis(ThrustContext()).Equals(-FVector::RightVector, 1e-6));
		});

		It("points the jet against a planet's travel on its orbit, for both turns", [this]()
		{
			APlanet* Planet = CastChecked<APlanet>(ThrustBody());
			Planet->Orbit = World->SpawnActor<AStellarOrbitActor>(FieldLocation, FRotator::ZeroRotator);
			Planet->TimeScale = 1.f;
			Planet->OrbitalSpeedDegS = 10.f;
			Planet->SetActorLocation(FieldLocation + FVector(5000.0, 0.0, 0.0));
			TestTrue(TEXT("travels to +Y, jet to -Y"), Thrust->GetJetAxis(ThrustContext()).Equals(-FVector::RightVector, 1e-6));
			Planet->SetActorLocation(FieldLocation + FVector(0.0, 5000.0, 0.0));
			TestTrue(TEXT("a quarter turn on: travels to -X, jet to +X"), Thrust->GetJetAxis(ThrustContext()).Equals(FVector::ForwardVector, 1e-6));
			Planet->OrbitalSpeedDegS = -10.f;
			TestTrue(TEXT("the other turn: jet to -X"), Thrust->GetJetAxis(ThrustContext()).Equals(-FVector::ForwardVector, 1e-6));
		});

		It("emits the jet's cargo behind an orbiting planet", [this]()
		{
			APlanet* Planet = CastChecked<APlanet>(ThrustBody());
			Planet->Orbit = World->SpawnActor<AStellarOrbitActor>(FieldLocation, FRotator::ZeroRotator);
			Planet->TimeScale = 1.f;
			Planet->OrbitalSpeedDegS = 10.f;
			Planet->SetActorLocation(FieldLocation + FVector(5000.0, 0.0, 0.0));
			Thrust->Jet.MaxCount = 10;
			Thrust->Jet.BurstCount = 10;
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			const TArray<FVector> Offsets = OffsetsOf(*Source);
			TestEqual(TEXT("burst"), Offsets.Num(), 10);
			for (const FVector& Offset : Offsets)
			{
				TestTrue(TEXT("behind the travel to +Y"), Offset.Y < 0.0);
			}
		});

		It("gives the same directions, speeds and lifetimes for the same seed, and others for another seed", [this]()
		{
			Thrust->Jet.SpeedRangeCmS = FFloatInterval(400.f, 800.f);
			Thrust->Jet.LifetimeSRange = FFloatInterval(10.f, 20.f);
			Thrust->Jet.MaxCount = 6;
			Thrust->Jet.BurstCount = 6;
			ACargoSourceSpawner* First = SpawnSpawner();
			First->DispatchBeginPlay();
			ACargoSourceSpawner* Same = SpawnSpawner();
			Same->DispatchBeginPlay();
			ACargoSourceSpawner* Other = SpawnSpawner();
			Other->Seed = FieldSeed + 1;
			Other->DispatchBeginPlay();
			ACargoSourceActor* FirstSource = SourceActorOf(*First, Thrust);
			ACargoSourceActor* SameSource = SourceActorOf(*Same, Thrust);
			ACargoSourceActor* OtherSource = SourceActorOf(*Other, Thrust);
			if (!TestTrue(TEXT("three thrusts"), FirstSource && SameSource && OtherSource))
			{
				return;
			}
			TickSource(*FirstSource, 1, ThrustStepS);
			TickSource(*SameSource, 1, ThrustStepS);
			TickSource(*OtherSource, 1, ThrustStepS);
			TestTrue(TEXT("same seed, same places"), OffsetsOf(*FirstSource) == OffsetsOf(*SameSource));
			TestTrue(TEXT("another seed, other places"), OffsetsOf(*FirstSource) != OffsetsOf(*OtherSource));

			TickSource(*FirstSource, 60, ThrustStepS);
			TickSource(*SameSource, 60, ThrustStepS);
			TestTrue(TEXT("same seed, same cargo alive and same places after 15 s"), OffsetsOf(*FirstSource) == OffsetsOf(*SameSource));
		});

		It("leaves out an item whose BodyId is not in the system", [this]()
		{
			Thrust->BodyId = TEXT("planet-9");
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			Spawner->DispatchBeginPlay();
			TestEqual(TEXT("nothing spawned"), CargoCountOf(*Spawner), 0);
		});

		It("draws the jet's cone and the explosion's sphere as its range, with no preview instance and no orbit", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->bDrawRange = true;
			Spawner->bDrawOrbits = true;
			Spawner->RefreshPreview();
			const ACargoSourceActor* ThrustActor = SourceActorOf(*Spawner, Thrust);
			if (!TestNotNull(TEXT("thrust actor"), ThrustActor))
			{
				return;
			}
			TestEqual(TEXT("no instances"), ThrustActor->GetCargoMesh()->GetInstanceCount(), 0);
			TestTrue(TEXT("12 rim lines and a sphere"), ThrustActor->GetEditorLines()->BatchedLines.Num() > 12);
			Spawner->bDrawRange = false;
			Spawner->RefreshPreview();
			TestEqual(TEXT("no orbit lines"), CountLinesOf(*Spawner), 0);
		});
	});

	Describe("respawn", [this]()
	{
		for (const bool bOnRing : {false, true})
		{
			Describe(bOnRing ? TEXT("ring item") : TEXT("scatter item"), [this, bOnRing]()
			{
				BeforeEach([this, bOnRing]()
				{
					bRespawnOnRing = bOnRing;
					if (bOnRing)
					{
						Scatter->Count = 0;
						AddRingOnStar(6);
						RespawnItem = Ring;
					}
					else
					{
						Scatter->Count = 6;
						RespawnItem = Scatter;
					}
				});

				It("takes a picked-up cargo out of the source and keeps its place empty before the delay", [this]()
				{
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					TestTrue(TEXT("picked up"), HoldCargoAt(*Source, 0, *SpawnHoldingRing()));

					TickSource(*Source, 5, 1.f);
					TestEqual(TEXT("one place empty"), Source->GetCargoCount(), RespawnCount - 1);
					TestEqual(TEXT("taken cargo no longer drawn"), Source->GetCargoMesh()->GetInstanceCount(), RespawnCount - 1);
					TestEqual(TEXT("no cargo actor"), CountInWorld<ACargoActor>(), 0);
				});

				It("refills the place after the delay on the same orbit and look, and never above Count", [this]()
				{
					TStrongObjectPtr<UCargoDefinition> Look(NewObject<UCargoDefinition>());
					RespawnItem->Cargo = Look.Get();
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					const FCargoOrbit Before = Source->GetCargoOrbit(0);
					const FCargoSpin BeforeSpin = Source->GetCargoSpin(0);
					ACargoRing* HoldingRing = SpawnHoldingRing();
					HoldCargoAt(*Source, 0, *HoldingRing);

					TickSource(*Source, 6, 1.f);
					if (!TestEqual(TEXT("back to Count"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					constexpr int32 RefilledIndex = 0;
					const FCargoOrbit& After = Source->GetCargoOrbit(RefilledIndex);
					TestTrue(TEXT("centre actor"), After.CentreActor == Before.CentreActor);
					TestTrue(TEXT("start axis"), After.StartAxis.Equals(Before.StartAxis));
					TestTrue(TEXT("tangent axis"), After.TangentAxis.Equals(Before.TangentAxis));
					TestEqual(TEXT("radius"), After.RadiusCm, Before.RadiusCm);
					TestEqual(TEXT("height offset"), After.HeightOffsetCm, Before.HeightOffsetCm);
					TestEqual(TEXT("angular speed"), After.AngularSpeedRadS, Before.AngularSpeedRadS);
					TestTrue(TEXT("spin axis"), Source->GetCargoSpin(RefilledIndex).SpinAxis.Equals(BeforeSpin.SpinAxis));
					TestEqual(TEXT("spin speed"), Source->GetCargoSpin(RefilledIndex).SpinDegS, BeforeSpin.SpinDegS);
					TestEqual(TEXT("picked-up cargo still held by the ring"), HoldingRing->GetHeldCount(), 1);

					for (int32 Step = 0; Step < 10; ++Step)
					{
						Source->Tick(1.f);
						TestEqual(TEXT("never above Count"), Source->GetCargoCount(), RespawnCount);
					}
					TestEqual(TEXT("the refill replaces the picked-up cargo in the instances"), Source->GetCargoMesh()->GetInstanceCount(), RespawnCount);
					TestEqual(TEXT("no cargo actor"), CountInWorld<ACargoActor>(), 0);

					const TOptional<FCargoPickup> Refilled = TakeCargoAt(*Source, RefilledIndex);
					if (TestTrue(TEXT("refilled cargo taken"), Refilled.IsSet()))
					{
						TestTrue(TEXT("definition"), Refilled->Definition == Look.Get());
					}
				});

				It("starts the refilled cargo at scale 0 and grows it to the full size", [this]()
				{
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					const FVector FullScale = Source->GetCargoTransform(0).GetScale3D();
					HoldCargoAt(*Source, 0, *SpawnHoldingRing());
					TickSource(*Source, 6, 1.f);
					if (!TestEqual(TEXT("back to Count"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}

					constexpr int32 RefilledIndex = 0;
					TestEqual(TEXT("mesh starts at 0"), Source->GetCargoTransform(RefilledIndex).GetScale3D().GetMax(), 0.0);

					Source->Tick(ACargoSourceActor::RespawnGrowS * 0.5f);
					const double Halfway = Source->GetCargoTransform(RefilledIndex).GetScale3D().GetMax();
					TestTrue(TEXT("growing"), Halfway > 0.0 && Halfway < FullScale.GetMax());

					Source->Tick(ACargoSourceActor::RespawnGrowS * 0.5f);
					TestTrue(TEXT("mesh at the full scale"), Source->GetCargoTransform(RefilledIndex).GetScale3D().Equals(FullScale, 1e-4));

					Source->Tick(1.f);
					TestTrue(TEXT("stays at the full scale"), Source->GetCargoTransform(RefilledIndex).GetScale3D().Equals(FullScale, 1e-4));
				});

				It("puts the refilled cargo where the original would be now", [this]()
				{
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					const double SpeedRadS = Source->GetCargoOrbit(0).AngularSpeedRadS;
					HoldCargoAt(*Source, 0, *SpawnHoldingRing());
					TickSource(*Source, 6, 1.f);
					if (!TestEqual(TEXT("back to Count"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}

					constexpr int32 RefilledIndex = 0;
					const FCargoOrbit& RefilledOrbit = Source->GetCargoOrbit(RefilledIndex);
					TestEqual(TEXT("angle advanced by speed times elapsed"), RefilledOrbit.AngleRad,
						FMath::Fmod(SpeedRadS * 6.0, UE_TWO_PI), 1e-6);
					TestTrue(TEXT("at the point of that angle"),
						Source->GetCargoTransform(RefilledIndex).GetLocation().Equals(RefilledOrbit.GetPoint(), 0.01));
				});

				It("refills on the next tick when RespawnDelayS is 0", [this]()
				{
					SetRespawnDelayS(0.f);
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					HoldCargoAt(*Source, 0, *SpawnHoldingRing());
					Source->Tick(0.1f);
					TestEqual(TEXT("back to Count"), Source->GetCargoCount(), RespawnCount);
					TestEqual(TEXT("the new cargo replaces the picked-up one in the instances"), Source->GetCargoMesh()->GetInstanceCount(), RespawnCount);
				});

				It("refills a taken place after RespawnDelayS, counted from the next tick", [this]()
				{
					SetRespawnDelayS(1.f);
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount)
						|| !TestTrue(TEXT("taken"), TakeCargoAt(*Source, 0).IsSet()))
					{
						return;
					}

					Source->Tick(0.5f);
					TestEqual(TEXT("place empty"), Source->GetCargoCount(), RespawnCount - 1);
					Source->Tick(0.5f);
					TestEqual(TEXT("still empty before the delay"), Source->GetCargoCount(), RespawnCount - 1);
					Source->Tick(0.5f);
					TestEqual(TEXT("refilled"), Source->GetCargoCount(), RespawnCount);
				});

				It("can be picked up while it grows, and ends at the held scale", [this]()
				{
					ACargoSourceActor* Source = BeginSourceActor(RespawnItem);
					if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					ACargoRing* HoldingRing = SpawnHoldingRing();
					HoldCargoAt(*Source, 0, *HoldingRing);
					HoldingRing->StepRing(HoldingRing->PickupBlendS + 0.1f);
					const FVector HeldScale = HoldingRing->GetSlotTransform(0).GetScale3D();

					TickSource(*Source, 6, 1.f);
					if (!TestEqual(TEXT("back to Count"), Source->GetCargoCount(), RespawnCount))
					{
						return;
					}
					Source->Tick(ACargoSourceActor::RespawnGrowS * 0.5f);
					TestTrue(TEXT("picked up"), HoldCargoAt(*Source, 0, *HoldingRing));
					TestEqual(TEXT("held"), HoldingRing->GetHeldCount(), 2);

					HoldingRing->StepRing(HoldingRing->PickupBlendS + 0.1f);
					TestTrue(TEXT("held scale"), HoldingRing->GetSlotTransform(1).GetScale3D().Equals(HeldScale, 1e-4));
					Source->Tick(0.1f);
					TestEqual(TEXT("left the source"), Source->GetCargoCount(), RespawnCount - 1);
				});
			});
		}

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

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			const TArray<FCargoOrbit> All = LiveOrbitsOf(*Spawner);
			if (!TestEqual(TEXT("both items spawn"), All.Num(), 12))
			{
				return;
			}
			for (int32 Index = 0; Index < 12; ++Index)
			{
				const FCargoOrbit& Orbit = All[Index];
				TestTrue(FString::Printf(TEXT("cargo %d round its item's centre"), Index),
					Orbit.CentreCm.Equals(Index < 5 ? FieldLocation : OtherLocation));
			}
			FCargoSourceContext SecondContext = ContextAt(OtherLocation);
			SecondContext.Seed = FieldSeed + 1;
			TestEqual(TEXT("item 1 draws from the seed plus its index"), All[5].RadiusCm,
				Second->Generate(SecondContext)[0].Orbit.RadiusCm);
		});

		It("spawns item 0 as the generator gives it", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			const TArray<FCargoOrbit> All = LiveOrbitsOf(*Spawner);
			const TArray<FCargoOrbit> Expected = OrbitsOf(ContextAt(FieldLocation));
			if (!TestEqual(TEXT("count"), All.Num(), Expected.Num()))
			{
				return;
			}
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("orbit %d"), Index), IsSameStart(All[Index], Expected[Index]));
			}
		});

		It("leaves out an item whose system has no actor in the level, and an empty item", [this]()
		{
			AddScatter(*List, NewObject<UStellarSystemDefinition>(List.Get()), 9);
			AddScatter(*List, nullptr, 9);
			List->Sources.Add(nullptr);

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			Spawner->DispatchBeginPlay();
			TestEqual(TEXT("one actor"), Spawner->GetSourceActors().Num(), 1);
			TestEqual(TEXT("only the item with a system actor"), CargoCountOf(*Spawner), Scatter->Count);
		});

		It("spawns nothing, and does not crash, without a list or without a resolvable item", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->Sources = nullptr;
			Spawner->RefreshPreview();
			Spawner->DispatchBeginPlay();
			TestEqual(TEXT("no list"), Spawner->GetSourceActors().Num(), 0);

			ACargoSourceSpawner* WithoutActor = SpawnSpawner();
			Scatter->System = NewObject<UStellarSystemDefinition>(List.Get());
			AddExpectedError(TEXT("left out"), EAutomationExpectedErrorFlags::Contains, 0);
			WithoutActor->DispatchBeginPlay();
			TestEqual(TEXT("no actor"), WithoutActor->GetSourceActors().Num(), 0);
		});
	});

	Describe("preview", [this]()
	{
		It("draws one instance per orbit", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Scatter->Count = 7;
			Spawner->RefreshPreview();
			TestEqual(TEXT("instances"), CountInstancesOf(*Spawner), 7);
			if (TestEqual(TEXT("one actor"), Spawner->GetSourceActors().Num(), 1))
			{
				TestFalse(TEXT("the same component shows the cargo in play"), Spawner->GetSourceActors()[0]->GetCargoMesh()->bHiddenInGame);
			}
		});

		It("draws nothing when bDrawPreview is off, and draws again when it is back on", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Scatter->Count = 7;
			Spawner->bDrawPreview = false;
			Spawner->RefreshPreview();
			if (!TestEqual(TEXT("one actor"), Spawner->GetSourceActors().Num(), 1))
			{
				return;
			}
			TestEqual(TEXT("instances off"), CountInstancesOf(*Spawner), 0);
			TestFalse(TEXT("invisible off"), Spawner->GetSourceActors()[0]->GetCargoMesh()->GetVisibleFlag());

			Spawner->bDrawPreview = true;
			Spawner->RefreshPreview();
			TestEqual(TEXT("instances on"), CountInstancesOf(*Spawner), 7);
			TestTrue(TEXT("visible on"), Spawner->GetSourceActors()[0]->GetCargoMesh()->GetVisibleFlag());
		});

		It("draws every item's start points", [this]()
		{
			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(FVector(80000.0, 0.0, 0.0), OtherSystem);
			Scatter->Count = 3;
			AddScatter(*List, OtherSystem, 4);
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->RefreshPreview();
			TestEqual(TEXT("instances"), CountInstancesOf(*Spawner), 7);
		});

		It("draws the range spheres of every item only while bDrawRange is on", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->bDrawOrbits = false;
			Spawner->bDrawRange = true;
			Spawner->RefreshPreview();
			const int32 OneItem = CountLinesOf(*Spawner);
			TestTrue(TEXT("lines with the range"), OneItem > 0);

			UStellarSystemDefinition* OtherSystem = NewObject<UStellarSystemDefinition>(List.Get());
			SpawnSystem(FVector(80000.0, 0.0, 0.0), OtherSystem);
			AddScatter(*List, OtherSystem, 1);
			Spawner->RefreshPreview();
			TestEqual(TEXT("two items draw twice the lines"), CountLinesOf(*Spawner), OneItem * 2);

			Spawner->bDrawRange = false;
			Spawner->RefreshPreview();
			TestEqual(TEXT("lines without the range"), CountLinesOf(*Spawner), 0);
		});

		It("draws one orbit per cargo only while bDrawOrbits is on", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->bDrawRange = false;
			Spawner->bDrawOrbits = true;
			Scatter->Count = 3;
			Spawner->RefreshPreview();
			const int32 ThreeOrbits = CountLinesOf(*Spawner);
			Scatter->Count = 6;
			Spawner->RefreshPreview();
			TestTrue(TEXT("lines for three orbits"), ThreeOrbits > 0);
			TestEqual(TEXT("six orbits draw twice the lines"), CountLinesOf(*Spawner), ThreeOrbits * 2);

			Spawner->bDrawOrbits = false;
			Spawner->RefreshPreview();
			TestEqual(TEXT("lines without orbits"), CountLinesOf(*Spawner), 0);
		});

		It("culls the preview and the spawned cargo at MaxDrawDistanceCm", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Scatter->Count = 2;
			Spawner->MaxDrawDistanceCm = 5000.f;
			Spawner->RefreshPreview();
			if (!TestEqual(TEXT("one actor"), Spawner->GetSourceActors().Num(), 1))
			{
				return;
			}
			TestEqual(TEXT("preview cull"), Spawner->GetSourceActors()[0]->GetCargoMesh()->InstanceEndCullDistance, 5000);
			Spawner->DispatchBeginPlay();
			if (!TestEqual(TEXT("one actor in play"), Spawner->GetSourceActors().Num(), 1))
			{
				return;
			}
			TestEqual(TEXT("cargo cull"), Spawner->GetSourceActors()[0]->GetCargoMesh()->InstanceEndCullDistance, 5000);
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

	Describe("instances", [this]()
	{
		It("makes no cargo actor, and draws one instance per generated cargo", [this]()
		{
			ACargoSourceActor* Source = BeginSourceActor(Scatter);
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			TestEqual(TEXT("no cargo actor"), CountInWorld<ACargoActor>(), 0);
			TestEqual(TEXT("cargo"), Source->GetCargoCount(), Scatter->Count);
			TestEqual(TEXT("cargo instances"), Source->GetCargoMesh()->GetInstanceCount(), Scatter->Count);
		});

		It("moves each instance along its orbit and turns it by its spin when the source ticks", [this]()
		{
			Scatter->Count = 8;
			ACargoSourceActor* Source = BeginSourceActor(Scatter);
			if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("cargo"), Source->GetCargoCount(), 8))
			{
				return;
			}
			const double StartAngleRad = Source->GetCargoOrbit(0).AngleRad;
			TickSource(*Source, 3, 2.f);
			const FCargoOrbit& First = Source->GetCargoOrbit(0);
			TestEqual(TEXT("angle advanced by speed times time"),
				FMath::FindDeltaAngleRadians(StartAngleRad + First.AngularSpeedRadS * 6.0, First.AngleRad), 0.0, 1e-6);

			for (int32 Index = 0; Index < Source->GetCargoCount(); ++Index)
			{
				FTransform Instance;
				Source->GetCargoMesh()->GetInstanceTransform(Index, Instance, true);
				TestTrue(TEXT("at the orbit's point"), Instance.GetLocation().Equals(Source->GetCargoOrbit(Index).GetPoint(), 0.05));
				const double OffRad = Instance.GetRotation().AngularDistance(Source->GetCargoSpin(Index).GetRotation());
				TestTrue(*FString::Printf(TEXT("turned by the spin (off by %f rad)"), OffRad), OffRad < 1e-3);
			}
		});

		It("hands the cargo inside the sphere to the callback and removes its instances, and leaves the cargo outside", [this]()
		{
			TStrongObjectPtr<UCargoDefinition> Look(NewObject<UCargoDefinition>());
			Scatter->Cargo = Look.Get();
			Scatter->Count = 6;
			ACargoSourceActor* Source = BeginSourceActor(Scatter);
			if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), 6))
			{
				return;
			}
			const FTransform First = Source->GetCargoTransform(0);
			const FVector Second = Source->GetCargoTransform(1).GetLocation();
			const TOptional<FCargoPickup> Taken = TakeCargoAt(*Source, 0);
			if (!TestTrue(TEXT("handed over"), Taken.IsSet()))
			{
				return;
			}
			TestTrue(TEXT("definition"), Taken->Definition == Look.Get());
			TestTrue(TEXT("mesh location"), Taken->MeshTransform.GetLocation().Equals(First.GetLocation(), 0.05));
			TestTrue(TEXT("mesh scale"), Taken->MeshTransform.GetScale3D().Equals(First.GetScale3D(), 1e-3));
			TestEqual(TEXT("one left the source"), Source->GetCargoCount(), 5);
			TestEqual(TEXT("cargo instances"), Source->GetCargoMesh()->GetInstanceCount(), 5);
			TestTrue(TEXT("the next cargo stays where it was"), Source->GetCargoTransform(0).GetLocation().Equals(Second, 0.05));
		});

		It("takes nothing when the callback refuses, and stops at the first refusal", [this]()
		{
			Scatter->Count = 6;
			ACargoSourceActor* Source = BeginSourceActor(Scatter);
			if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), 6))
			{
				return;
			}
			int32 Offered = 0;
			Source->TakeCargoInSphere(FieldLocation, 1.0e7, [&Offered](const FCargoPickup&)
			{
				++Offered;
				return false;
			});
			TestEqual(TEXT("offered once"), Offered, 1);
			TestEqual(TEXT("nothing taken"), Source->GetCargoCount(), 6);
			TestEqual(TEXT("instances kept"), Source->GetCargoMesh()->GetInstanceCount(), 6);
		});

		It("refills a taken place after RespawnDelayS and grows it from nothing to full size within RespawnGrowS", [this]()
		{
			Scatter->Count = 6;
			Scatter->RespawnDelayS = 2.f;
			ACargoSourceActor* Source = BeginSourceActor(Scatter);
			if (!TestNotNull(TEXT("source actor"), Source) || !TestEqual(TEXT("full"), Source->GetCargoCount(), 6))
			{
				return;
			}
			const FVector FullScale = Source->GetCargoTransform(0).GetScale3D();
			TestTrue(TEXT("taken"), TakeCargoAt(*Source, 0).IsSet());

			TickSource(*Source, 2, 1.f);
			TestEqual(TEXT("still empty before the delay"), Source->GetCargoCount(), 5);
			Source->Tick(1.f);
			if (!TestEqual(TEXT("refilled"), Source->GetCargoCount(), 6))
			{
				return;
			}
			TestEqual(TEXT("mesh starts at 0"), Source->GetCargoTransform(0).GetScale3D().GetMax(), 0.0);

			Source->Tick(ACargoSourceActor::RespawnGrowS * 0.5f);
			const double Halfway = Source->GetCargoTransform(0).GetScale3D().GetMax();
			TestTrue(TEXT("growing"), Halfway > 0.0 && Halfway < FullScale.GetMax());
			Source->Tick(ACargoSourceActor::RespawnGrowS * 0.5f);
			TestTrue(TEXT("mesh at the full scale"), Source->GetCargoTransform(0).GetScale3D().Equals(FullScale, 1e-4));
		});

		It("draws a thrust particle from its birth to the end of its lifetime, never more than MaxCount, and drops a taken one", [this]()
		{
			AddThrustOnPlanet();
			Scatter->Count = 0;
			SetSteadyThrust();
			Thrust->Jet.MaxCount = 3;
			Thrust->Jet.LifetimeSRange = FFloatInterval(2.f, 2.f);
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			int32 Most = 0;
			for (int32 Step = 0; Step < 40; ++Step)
			{
				Source->Tick(ThrustStepS);
				Most = FMath::Max(Most, Source->GetCargoCount());
				TestEqual(TEXT("one instance per particle"), Source->GetCargoMesh()->GetInstanceCount(), Source->GetCargoCount());
			}
			TestEqual(TEXT("two alive at a time: one per second, each for 2 s"), Most, 2);
			TestEqual(TEXT("no cargo actor"), CountInWorld<ACargoActor>(), 0);

			TestEqual(TEXT("two in flight"), Source->GetCargoCount(), 2);
			TestTrue(TEXT("taken"), TakeCargoAt(*Source, 0).IsSet());
			TestEqual(TEXT("one left"), Source->GetCargoCount(), 1);
			TestEqual(TEXT("instance gone"), Source->GetCargoMesh()->GetInstanceCount(), 1);
		});

		It("removes a thrust particle at the end of its lifetime", [this]()
		{
			AddThrustOnPlanet();
			Scatter->Count = 0;
			SetSteadyThrust();
			Thrust->Jet.EmitIntervalS = 100.f;
			Thrust->Jet.LifetimeSRange = FFloatInterval(2.f, 2.f);
			ACargoSourceActor* Source = BeginThrust();
			if (!TestNotNull(TEXT("source actor"), Source))
			{
				return;
			}
			Source->Tick(ThrustStepS);
			TestEqual(TEXT("born"), Source->GetCargoMesh()->GetInstanceCount(), 1);
			TickSource(*Source, 8, ThrustStepS);
			TestEqual(TEXT("gone with its lifetime"), Source->GetCargoMesh()->GetInstanceCount(), 0);
			TestEqual(TEXT("cargo"), Source->GetCargoCount(), 0);
		});
	});

	Describe("floating", [this]()
	{
		It("spawns every cargo floating and keeps it on its orbit as it ticks", [this]()
		{
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			if (!TestEqual(TEXT("spawned"), CargoCountOf(*Spawner), Scatter->Count))
			{
				return;
			}

			ACargoSourceActor* Source = SourceActorOf(*Spawner, Scatter);
			const FVector Before = Source->GetCargoTransform(0).GetLocation();
			Source->Tick(5.f);
			TestFalse(TEXT("moved"), Source->GetCargoTransform(0).GetLocation().Equals(Before));
			TestEqual(TEXT("radius kept"), FVector::Dist(Source->GetCargoTransform(0).GetLocation(), FieldLocation), Source->GetCargoOrbit(0).RadiusCm, 0.01);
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

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			const TArray<FCargoOrbit> All = LiveOrbitsOf(*Spawner);
			TestEqual(TEXT("spawned"), All.Num(), Scatter->Count);
			for (const FCargoOrbit& Orbit : All)
			{
				const double GapCm = FMath::Abs(Orbit.RadiusCm - OrbitRadiusCm);
				TestTrue(TEXT("clear of the planet's path"), GapCm >= BodyRadiusCm + Scatter->ClearanceCm);
			}
		});

		It("spawns no cargo on a radius that a moving star passes through", [this]()
		{
			const double PathRadiusCm = 15000.0;
			const float BodyRadiusCm = 500.f;
			SpawnOrbitingStar(FieldLocation + FVector(PathRadiusCm, 0.0, 0.0), BodyRadiusCm, FieldLocation);

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			const TArray<FCargoOrbit> All = LiveOrbitsOf(*Spawner);
			TestTrue(TEXT("spawned"), All.Num() > 0);
			for (const FCargoOrbit& Orbit : All)
			{
				const double GapCm = FMath::Abs(Orbit.RadiusCm - PathRadiusCm);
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

			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			TestEqual(TEXT("spawned"), CargoCountOf(*Spawner), Scatter->Count);
		});

		It("tumbles the mesh by its spin and wobble, and sizes it by its rolled scale", [this]()
		{
			Scatter->Count = 1;
			Scatter->ScaleRange = FFloatInterval(2.f, 2.f);
			Scatter->SpinDegSRange = FFloatInterval(90.f, 90.f);
			Scatter->WobbleDegSRange = FFloatInterval(10.f, 10.f);
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			if (!TestTrue(TEXT("cargo spawned"), CargoCountOf(*Spawner) > 0))
			{
				return;
			}

			ACargoSourceActor* Source = SourceActorOf(*Spawner, Scatter);
			const double EdgeCm = Source->GetCargoMesh()->GetStaticMesh()->GetBoundingBox().GetSize().GetMax() * Source->GetCargoTransform(0).GetScale3D().GetMax();
			const double DefaultEdgeCm = GetDefault<UCargoDefinition>()->DisplayEdgeCm;
			TestEqual(TEXT("edge is twice the definition's"), EdgeCm, DefaultEdgeCm * 2.0, 0.01);

			Source->Tick(0.5f);
			FCargoSpin Expected = Source->GetCargoSpin(0);
			TestEqual(TEXT("spin advanced 45 degrees"), FMath::Abs(Expected.SpinDeg), 45.f, 0.01f);
			TestEqual(TEXT("wobble advanced 5 degrees"), FMath::Abs(Expected.WobbleDeg), 5.f, 0.01f);
			// The relative rotation is stored as an FRotator, so the read-back carries its rounding.
			const double AngleOffRad = Source->GetCargoTransform(0).GetRotation().AngularDistance(Expected.GetRotation());
			TestTrue(*FString::Printf(TEXT("mesh turned by the spin (off by %f rad)"), AngleOffRad), AngleOffRad < 1e-3);
		});

		It("follows the system actor when it moves", [this]()
		{
			Scatter->Count = 1;
			ACargoSourceSpawner* Spawner = SpawnSpawner();
			Spawner->DispatchBeginPlay();
			if (!TestTrue(TEXT("cargo spawned"), CargoCountOf(*Spawner) > 0))
			{
				return;
			}

			ACargoSourceActor* Source = SourceActorOf(*Spawner, Scatter);
			const FVector Moved(5000.0, -3000.0, 800.0);
			Home->SetActorLocation(Moved);
			Source->Tick(1.f);
			TestEqual(TEXT("radius about the moved centre"), FVector::Dist(Source->GetCargoTransform(0).GetLocation(), Moved), Source->GetCargoOrbit(0).RadiusCm, 0.01);
		});
	});
}

#endif
