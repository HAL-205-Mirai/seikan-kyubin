#include "Misc/AutomationTest.h"

#include "Cargo/CargoRing.h"
#include "Cargo/CargoSunLight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Stellar/Star.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoSunLightSpec, "SKKB.Cargo.SunLight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	const FVector LitLocation = FVector(0.0, -80000.0, 0.0);

	AStar* SpawnStar(const FVector& Location)
	{
		const FTransform Where(Location);
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Where);
		FStarSpawnParams Params;
		Params.Light.AttenuationRadius = 100000.f;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(Where);
		return Star;
	}

	UStaticMeshComponent* SpawnMesh()
	{
		AActor* Owner = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Owner);
		Owner->SetRootComponent(Mesh);
		Mesh->RegisterComponent();
		return Mesh;
	}

	void TestSun(const TCHAR* What, const UPrimitiveComponent& Mesh, const FVector& ExpectedPosition, const float ExpectedHasSun)
	{
		const TArray<float>& Data = Mesh.GetCustomPrimitiveData().Data;
		if (!TestTrue(FString::Printf(TEXT("%s has index 8"), What), Data.Num() > CargoSunLight::HasSunIndex))
		{
			return;
		}
		const int32 First = CargoSunLight::PositionIndex;
		const FVector Position(Data[First], Data[First + 1], Data[First + 2]);
		TestTrue(FString::Printf(TEXT("%s position %s, expected %s"), What, *Position.ToString(), *ExpectedPosition.ToString()),
			Position.Equals(ExpectedPosition, 0.5));
		TestEqual(FString::Printf(TEXT("%s has sun"), What), Data[CargoSunLight::HasSunIndex], ExpectedHasSun);
	}

END_DEFINE_SPEC(FCargoSunLightSpec)

void FCargoSunLightSpec::Define()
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

	It("puts the star's position into custom primitive data 5 to 7 and 1 into 8", [this]()
	{
		SpawnStar(FVector(1000.0, 2000.0, 0.0));
		UStaticMeshComponent* Mesh = SpawnMesh();
		CargoSunLight::ApplySun(*Mesh, LitLocation);
		TestSun(TEXT("one star"), *Mesh, FVector(1000.0, 2000.0, 0.0), 1.f);
	});

	It("puts 0 into 8 without a star", [this]()
	{
		UStaticMeshComponent* Mesh = SpawnMesh();
		CargoSunLight::ApplySun(*Mesh, LitLocation);
		TestSun(TEXT("no star"), *Mesh, FVector::ZeroVector, 0.f);
	});

	It("ignores a star beyond its attenuation radius", [this]()
	{
		SpawnStar(FVector::ZeroVector);
		SpawnStar(FVector(0.0, -300000.0, 0.0));
		UStaticMeshComponent* Mesh = SpawnMesh();
		CargoSunLight::ApplySun(*Mesh, LitLocation);
		TestSun(TEXT("near star only"), *Mesh, FVector::ZeroVector, 1.f);
	});

	It("weighs two stars by the light each brings", [this]()
	{
		SpawnStar(FVector::ZeroVector);
		SpawnStar(FVector(20000.0, 0.0, 0.0));
		UStaticMeshComponent* Mesh = SpawnMesh();
		CargoSunLight::ApplySun(*Mesh, FVector(10000.0, -50000.0, 0.0));
		TestSun(TEXT("two equal stars"), *Mesh, FVector(10000.0, 0.0, 0.0), 1.f);
	});

	It("leans the sun toward the star that brings more light", [this]()
	{
		SpawnStar(FVector::ZeroVector);
		SpawnStar(FVector(20000.0, 0.0, 0.0));
		UStaticMeshComponent* Mesh = SpawnMesh();
		CargoSunLight::ApplySun(*Mesh, FVector(90000.0, 0.0, 0.0));
		const TArray<float>& Data = Mesh->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("weighted sun has index 8"), Data.Num() > CargoSunLight::HasSunIndex))
		{
			const float SunX = Data[CargoSunLight::PositionIndex];
			TestTrue(FString::Printf(TEXT("sun X %f is past the plain average 10000, toward the nearer star"), SunX),
				SunX > 12000.f && SunX < 20000.f);
		}
	});

	It("matches the custom primitive data indices M_CargoBox reads", [this]()
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Cargo/Box/MI_CargoBox"));
		if (!TestNotNull(TEXT("MI_CargoBox loads"), Material))
		{
			return;
		}
		// The index lookup only enumerates materials of existing sections, so the probe needs section 0.
		UProceduralMeshComponent* Probe = NewObject<UProceduralMeshComponent>();
		Probe->CreateMeshSection(0, {FVector::ZeroVector}, {}, {}, {}, {}, {}, false);
		Probe->SetMaterial(0, Material);
		TestEqual(TEXT("SunPosition index"),
			Probe->GetCustomPrimitiveDataIndexForVectorParameter(TEXT("SunPosition")), CargoSunLight::PositionIndex);
		TestEqual(TEXT("has-sun flag is SunPosition's alpha"), CargoSunLight::HasSunIndex, CargoSunLight::PositionIndex + 3);
	});

	It("a ring step writes the sun on its cargo meshes", [this]()
	{
		SpawnStar(FVector::ZeroVector);
		ACargoRing* Ring = World->SpawnActor<ACargoRing>(LitLocation, FRotator::ZeroRotator);
		Ring->DispatchBeginPlay();
		Ring->AddCargo(2);
		Ring->StepRing(1.f / 60.f);
		TArray<UInstancedStaticMeshComponent*> Meshes;
		Ring->GetComponents(Meshes);
		if (TestTrue(TEXT("ring has a cargo mesh"), Meshes.Num() > 0))
		{
			TestSun(TEXT("ring mesh"), *Meshes[0], FVector::ZeroVector, 1.f);
		}
	});
}

#endif
