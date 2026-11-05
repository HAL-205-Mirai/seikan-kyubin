#include "Misc/AutomationTest.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoField.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoFieldSpec, "SeikanKyubin.Cargo.Field",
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
			TestEqual(TEXT("count"), Field->GenerateOrbits({}).Num(), Field->Count);
		});

		It("starts every cargo in the shell, with unit perpendicular axes and a speed in range", [this]()
		{
			const ACargoField* Field = SpawnField();
			for (const FCargoOrbit& Orbit : Field->GenerateOrbits({}))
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
			const TArray<FCargoOrbit> Fewer = Field->GenerateOrbits({});
			Field->Count = 20;
			const TArray<FCargoOrbit> More = Field->GenerateOrbits({});
			for (int32 Index = 0; Index < Fewer.Num(); ++Index)
			{
				TestTrue(FString::Printf(TEXT("cargo %d unchanged"), Index), IsSameStart(Fewer[Index], More[Index]));
			}
			Field->Seed += 1;
			TestFalse(TEXT("another seed moves cargo 0"), IsSameStart(Fewer[0], Field->GenerateOrbits({})[0]));
		});

		It("moves a start point off an obstacle", [this]()
		{
			const ACargoField* Field = SpawnField();
			const FVector Blocked = Field->GenerateOrbits({})[0].GetPoint();
			const FSphere Obstacle(Blocked, 2000.0);
			const FVector Moved = Field->GenerateOrbits({ Obstacle })[0].GetPoint();
			TestTrue(TEXT("outside the obstacle and clearance"), FVector::Dist(Moved, Blocked) >= Obstacle.W + Field->ClearanceCm);
		});

		It("centres the shell on OrbitCentre", [this]()
		{
			ACargoField* Field = SpawnField();
			const FVector CentreLocation(-40000.0, 20000.0, 0.0);
			Field->OrbitCentre = SpawnCentre(CentreLocation);
			const FCargoOrbit Orbit = Field->GenerateOrbits({})[0];
			const double Distance = FVector::Dist(Orbit.GetPoint(), CentreLocation);
			TestTrue(TEXT("in the shell round the centre"), Distance >= Field->MinRadiusCm - 0.01 && Distance <= Field->MaxRadiusCm + 0.01);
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
}

#endif
