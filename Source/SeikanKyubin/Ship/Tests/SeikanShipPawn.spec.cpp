#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Ship/SeikanShipPawn.h"
#include "World/SolarSystemActor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipPawnSpec, "SeikanKyubin.Ship.SeikanShipPawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	ASeikanShipPawn* SpawnShip(const FTransform& Where = FTransform::Identity)
	{
		return World ? World->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(), Where) : nullptr;
	}

	ASeikanShipPawn* SpawnShipAt(const FVector& Where)
	{
		return World ? World->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(), FTransform(Where)) : nullptr;
	}

	/** Spawns the ship without running its construction, so the test can set the authored properties first. */
	ASeikanShipPawn* SpawnShipDeferred()
	{
		return World ? World->SpawnActorDeferred<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(), FTransform::Identity) : nullptr;
	}

	/** AFlightShipPawn::Tick is protected; AActor::Tick is public and virtual. */
	void TickShip(ASeikanShipPawn* Ship, float Dt)
	{
		if (Ship)
		{
			static_cast<AActor*>(Ship)->Tick(Dt);
		}
	}

END_DEFINE_SPEC(FSeikanShipPawnSpec)

void FSeikanShipPawnSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world, like the plugin's own ship specs: no game mode and no player controller.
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

	It("spawns and ticks a frame with no mesh, model transform or tuning set", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestNull(TEXT("no model mesh"), Ship->GetShipModel() ? Ship->GetShipModel()->GetStaticMesh() : nullptr);
		TickShip(Ship, 1.0f / 60.0f);
	});

	It("writes the attach point offsets on construction, mirroring Y for the left wing tip", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Ship->CargoMuzzleOffset = FVector(140.0, 0.0, 0.0);
		Ship->WingTipRightOffset = FVector(-20.0, 90.0, 5.0);
		Ship->FinishSpawning(FTransform::Identity);

		TestTrue(TEXT("cargo muzzle offset"), Ship->GetCargoMuzzle()->GetRelativeLocation().Equals(FVector(140.0, 0.0, 0.0), 1e-4));
		TestTrue(TEXT("right wing tip offset"), Ship->GetWingTipRight()->GetRelativeLocation().Equals(FVector(-20.0, 90.0, 5.0), 1e-4));
		TestTrue(TEXT("left wing tip offset"), Ship->GetWingTipLeft()->GetRelativeLocation().Equals(FVector(-20.0, -90.0, 5.0), 1e-4));
		TestTrue(TEXT("cargo muzzle hangs on the body"), Ship->GetCargoMuzzle()->GetAttachParent() == Ship->GetBody());
		TestTrue(TEXT("ship model hangs on the visual root"), Ship->GetShipModel()->GetAttachParent() == Ship->GetVisualRoot());
		TestTrue(TEXT("left wing tip hangs on the visual root"), Ship->GetWingTipLeft()->GetAttachParent() == Ship->GetVisualRoot());
		TestTrue(TEXT("right wing tip hangs on the visual root"), Ship->GetWingTipRight()->GetAttachParent() == Ship->GetVisualRoot());
	});

	It("writes the model mesh and transform to ShipModel", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube mesh"), Cube))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const FTransform ModelTransform(FRotator(0.0, -90.0, 0.0), FVector::ZeroVector, FVector(0.5, 0.5, 0.5));
		Ship->ShipModelMesh = Cube;
		Ship->ShipModelTransform = ModelTransform;
		Ship->FinishSpawning(FTransform::Identity);

		TestTrue(TEXT("model mesh"), Ship->GetShipModel()->GetStaticMesh() == Cube);
		TestTrue(TEXT("model transform"), Ship->GetShipModel()->GetRelativeTransform().Equals(ModelTransform, 1e-4f));
	});

	It("reports the cargo muzzle's world transform", [this]()
	{
		ASeikanShipPawn* Ship = World ? World->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(),
			FTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 0.0, 0.0))) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		TestTrue(TEXT("1.4 m ahead of the ship"), Ship->GetCargoMuzzleTransform().GetLocation().Equals(FVector(1000.0, 140.0, 0.0), 0.01));
	});

	It("measures the distance to the solar system's centre in metres", [this]()
	{
		if (!World)
		{
			return;
		}
		// An empty assembly is all this test needs: the actor's location. It reports its missing star on spawn.
		AddExpectedMessagePlain(TEXT("the assembly needs a star"), EAutomationExpectedMessageFlags::Contains, 1);
		ASolarSystemActor* System = World->SpawnActor<ASolarSystemActor>(FVector(1000.0, 0.0, 0.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("system spawned"), System))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShipAt(FVector(1000.0, 600.0, 0.0));
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		TestEqual(TEXT("6 m from the system"), Ship->GetSystemRadiusM(), 6.0f, 1e-4f);
	});

	It("measures to the world origin when the level has no solar system", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShipAt(FVector(300.0, 400.0, 0.0));
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		TestEqual(TEXT("5 m from the origin"), Ship->GetSystemRadiusM(), 5.0f, 1e-4f);
	});

	It("finds no player ship without a world context or a player controller", [this]()
	{
		TestNull(TEXT("no world context"), ASeikanShipPawn::GetPlayerShip(nullptr));
		ASeikanShipPawn* Ship = SpawnShip();
		TestNotNull(TEXT("ship spawned"), Ship);
		TestNull(TEXT("no player controller"), ASeikanShipPawn::GetPlayerShip(World));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
