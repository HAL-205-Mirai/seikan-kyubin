#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FlightTestPlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/SKKBSpeedFxComponent.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSpeedFxComponentSpec, "SKKB.Ship.SpeedFxComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBSpeedFxComponent* SpeedFx = nullptr;

	/** The temp numbers the ship flies: tests edit this, never the real DA_SKKBShipTuning. */
	FSKKBShipTempTunings TempTunings;
	USKKBShipTuning* Numbers = nullptr;

	/** Starts the ship's components; kept out of BeforeEach so a test can change the ship (drop its camera) first. */
	void StartShip()
	{
		if (Ship)
		{
			Ship->DispatchBeginPlay();
		}
	}

	/** Gives the ship a local player; true when it then reads as locally controlled. */
	bool PossessShip()
	{
		AFlightTestPlayerController* Controller = World ? World->SpawnActor<AFlightTestPlayerController>() : nullptr;
		if (!Controller || !Ship)
		{
			return false;
		}
		// A bare world has no game mode to spawn a player's controller, and no net driver: APlayerController's
		// IsLocalController (PlayerController.cpp) then counts only a controller with a ULocalPlayer. Mark it local the
		// way GameModeBase does, or the ship reads as not locally controlled and the lines stay dark.
		Controller->SetAsLocalPlayerController();
		Controller->Possess(Ship);
		return Ship->IsLocallyControlled();
	}

	/** Sets the ship flying at VelocityCmS; true when its body then has that velocity. A velocity needs a physics body, so the body gets a cube. */
	bool FlyShip(const FVector& VelocityCmS)
	{
		UStaticMeshComponent* Body = Ship ? Ship->GetBody() : nullptr;
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Body || !Cube)
		{
			return false;
		}
		Body->SetStaticMesh(Cube);
		Body->SetPhysicsLinearVelocity(VelocityCmS);
		return Body->GetPhysicsLinearVelocity().Equals(VelocityCmS, 1.0);
	}

END_DEFINE_SPEC(FSKKBSpeedFxComponentSpec)

void FSKKBSpeedFxComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Ship = World ? World->SpawnActor<ASKKBShipPawn>() : nullptr;
		SpeedFx = Ship ? Ship->FindComponentByClass<USKKBSpeedFxComponent>() : nullptr;
		Numbers = TempTunings.Make(TEXT("SpeedFxComponent"));
		if (Ship && Numbers)
		{
			SetShipTuning(Ship, Numbers);
		}
		TestNotNull(TEXT("the ship has its speed effects"), SpeedFx);
		TestNotNull(TEXT("the ship flies a temp tuning"), Numbers);
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		Numbers = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		SpeedFx = nullptr;
	});

	It("does nothing on a tick before BeginPlay", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		TestNull(TEXT("no left ribbon yet"), SpeedFx->GetTrail(true));
		TestNull(TEXT("no right ribbon yet"), SpeedFx->GetTrail(false));
		TestNull(TEXT("no lines yet"), SpeedFx->GetDust());
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		TestNull(TEXT("still no left ribbon"), SpeedFx->GetTrail(true));
		TestNull(TEXT("still no right ribbon"), SpeedFx->GetTrail(false));
		TestNull(TEXT("still no lines"), SpeedFx->GetDust());
	});

	It("builds nothing on a ship whose camera was destroyed before BeginPlay", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		UCameraComponent* CameraToDestroy = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("the ship starts with a camera"), CameraToDestroy))
		{
			return;
		}
		CameraToDestroy->DestroyComponent();
		StartShip();
		TestNull(TEXT("no left ribbon"), SpeedFx->GetTrail(true));
		TestNull(TEXT("no right ribbon"), SpeedFx->GetTrail(false));
		TestNull(TEXT("no lines"), SpeedFx->GetDust());
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		TestNull(TEXT("a tick lays no left ribbon"), SpeedFx->GetTrail(true));
		TestNull(TEXT("a tick lays no right ribbon"), SpeedFx->GetTrail(false));
		TestNull(TEXT("a tick lays no lines"), SpeedFx->GetDust());
	});

	It("starts the effects dark before the first tick", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		const UNiagaraComponent* Left = SpeedFx->GetTrail(true);
		const UNiagaraComponent* Right = SpeedFx->GetTrail(false);
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		if (!TestNotNull(TEXT("left ribbon"), Left) || !TestNotNull(TEXT("right ribbon"), Right) || !TestNotNull(TEXT("lines"), Dust))
		{
			return;
		}
		TestEqual(TEXT("left ribbon spawn count"), SKKBNiagaraTest::IntParam(Left, SKKBSpeedFxParams::TrailSpawnCount), 0);
		TestEqual(TEXT("right ribbon spawn count"), SKKBNiagaraTest::IntParam(Right, SKKBSpeedFxParams::TrailSpawnCount), 0);
		TestEqual(TEXT("lines spawn rate"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::SpawnRate), 0.f);
	});

	It("hangs a ribbon on each wing tip and the lines on the camera at BeginPlay", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		const UNiagaraComponent* Left = SpeedFx->GetTrail(true);
		const UNiagaraComponent* Right = SpeedFx->GetTrail(false);
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		if (!TestNotNull(TEXT("left ribbon"), Left) || !TestNotNull(TEXT("right ribbon"), Right) || !TestNotNull(TEXT("lines"), Dust))
		{
			return;
		}
		TestTrue(TEXT("left on the left tip"), Left->GetAttachParent() == Ship->GetAttachPoint(ESKKBAttachPoint::WingTipLeft));
		TestTrue(TEXT("right on the right tip"), Right->GetAttachParent() == Ship->GetAttachPoint(ESKKBAttachPoint::WingTipRight));
		TestTrue(TEXT("lines on the camera"), Dust->GetAttachParent() == Ship->FindComponentByClass<UCameraComponent>());
	});

	It("gives both trails one point a frame only while they lay trail", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		FSKKBSpeedFxFrame Frame;
		Frame.bTrailEmit = true;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestEqual(TEXT("laying, left"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(true), SKKBSpeedFxParams::TrailSpawnCount), 1);
		TestEqual(TEXT("laying, right"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(false), SKKBSpeedFxParams::TrailSpawnCount), 1);
		Frame.bTrailEmit = false;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestEqual(TEXT("not laying, left"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(true), SKKBSpeedFxParams::TrailSpawnCount), 0);
		TestEqual(TEXT("not laying, right"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(false), SKKBSpeedFxParams::TrailSpawnCount), 0);
	});

	It("reapplies TrailSpawnCount after a jump reinitializes the ribbons", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		FSKKBSpeedFxFrame Frame;
		Frame.bTrailEmit = false;
		Frame.bTrailJumped = true;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestEqual(TEXT("left stays off after a jump"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(true), SKKBSpeedFxParams::TrailSpawnCount), 0);
		TestEqual(TEXT("right stays off after a jump"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(false), SKKBSpeedFxParams::TrailSpawnCount), 0);
		Frame.bTrailEmit = true;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestEqual(TEXT("left still lays one point a frame"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(true), SKKBSpeedFxParams::TrailSpawnCount), 1);
		TestEqual(TEXT("right still lays one point a frame"), SKKBNiagaraTest::IntParam(SpeedFx->GetTrail(false), SKKBSpeedFxParams::TrailSpawnCount), 1);
	});

	It("draws the trail at its end width and hands the material the shares that narrow and fade it", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		Numbers->TrailStartWidthM = 0.1f;
		Numbers->TrailEndWidthM = 0.4f;
		Numbers->TrailLifetimeS = 0.8f;
		Numbers->TrailAlpha = 0.2f;
		FSKKBSpeedFxFrame Frame;
		Frame.TrailLifetimeS = 0.2f;
		Frame.TrailStrength = 0.5f;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		const UNiagaraComponent* Trail = SpeedFx->GetTrail(false);
		TestEqual(TEXT("40 cm wide"), SKKBNiagaraTest::FloatParam(Trail, SKKBSpeedFxParams::TrailWidth), 40.f, 1e-3f);
		TestEqual(TEXT("the tip's width is a quarter of that"), SKKBNiagaraTest::FloatParam(Trail, SKKBSpeedFxParams::TrailWidthShare), 0.25f, 1e-5f);
		TestEqual(TEXT("a point lives 0.2 s"), SKKBNiagaraTest::FloatParam(Trail, SKKBSpeedFxParams::Lifetime), 0.2f, 1e-5f);
		TestEqual(TEXT("a quarter of the longest life"), SKKBNiagaraTest::FloatParam(Trail, SKKBSpeedFxParams::TrailLifeShare), 0.25f, 1e-5f);
		TestEqual(TEXT("the colour carries TrailAlpha x the strength"), SKKBNiagaraTest::ColorParam(Trail, SKKBSpeedFxParams::Color).A, 0.1f, 1e-5f);
	});

	It("colours the lines from the prototype's blue-white to white by DustWhiteness", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		Numbers->DustAlpha = 0.7f;
		Numbers->DustWhiteness = 0.f;
		SpeedFx->ApplyFrame(FSKKBSpeedFxFrame(), *Numbers, FVector2D(1.0, 1.0));
		const FLinearColor BlueWhite = SKKBNiagaraTest::ColorParam(SpeedFx->GetDust(), SKKBSpeedFxParams::Color);
		TestEqual(TEXT("0: the prototype's red"), BlueWhite.R, 0.78f, 1e-5f);
		TestEqual(TEXT("0: the prototype's blue"), BlueWhite.B, 1.f, 1e-5f);
		TestEqual(TEXT("the alpha is DustAlpha"), BlueWhite.A, 0.7f, 1e-5f);
		Numbers->DustWhiteness = 1.f;
		SpeedFx->ApplyFrame(FSKKBSpeedFxFrame(), *Numbers, FVector2D(1.0, 1.0));
		const FLinearColor White = SKKBNiagaraTest::ColorParam(SpeedFx->GetDust(), SKKBSpeedFxParams::Color);
		TestEqual(TEXT("1: white's red"), White.R, 1.f, 1e-5f);
		TestEqual(TEXT("1: white's green"), White.G, 1.f, 1e-5f);
		TestEqual(TEXT("the alpha is still DustAlpha"), White.A, 0.7f, 1e-5f);
	});

	It("spawns the lines by strength, each as long as the flow's seconds and lying along it", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		Numbers->DustMaxPerSecond = 1000.f;
		Numbers->DustStreakS = 0.05f;
		Numbers->DustLineWidthM = 0.02f;
		Numbers->DustLifetimeS = 0.7f;
		FSKKBSpeedFxFrame Frame;
		Frame.DustStrength = 0.25f;
		Frame.FlowMs = FVector(0.0, 80.0, 60.0); // 100 m/s
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		TestEqual(TEXT("a quarter of 1000 a second"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::SpawnRate), 250.f, 1e-3f);
		TestEqual(TEXT("a line lives DustLifetimeS"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::Lifetime), 0.7f, 1e-5f);
		const FVector2f Size = SKKBNiagaraTest::Param<FVector2f>(Dust, FNiagaraTypeDefinition::GetVec2Def(), SKKBSpeedFxParams::DustSpriteSize, FVector2f(-1.f));
		TestEqual(TEXT("2 cm wide"), Size.X, 2.f, 1e-3f);
		TestEqual(TEXT("100 m/s x 0.05 s is 5 m long"), Size.Y, 500.f, 1e-2f);
		TestTrue(*FString::Printf(TEXT("along the flow: %s"), *SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustFlowDirection).ToString()),
			SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustFlowDirection).Equals(FVector3f(0.f, 0.8f, 0.6f), 1e-5f));
	});

	It("keeps the lines lying the way they last did when the ship stops", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		FSKKBSpeedFxFrame Frame;
		Frame.FlowMs = FVector(0.0, 100.0, 0.0);
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		Frame.FlowMs = FVector::ZeroVector;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestTrue(TEXT("still to the right"), SKKBNiagaraTest::VectorParam(SpeedFx->GetDust(), SKKBSpeedFxParams::DustFlowDirection).Equals(FVector3f(0.f, 1.f, 0.f), 1e-5f));
	});

	It("starts the lines in a box ahead of the camera, as wide and high as the view at 60 percent of its far end", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		Numbers->DustNearM = 10.f;
		Numbers->DustFarM = 50.f;
		SpeedFx->ApplyFrame(FSKKBSpeedFxFrame(), *Numbers, FVector2D(2.0, 1.0));
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		TestTrue(*FString::Printf(TEXT("centred at 30 m: %s"), *SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustBoxCenter).ToString()),
			SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustBoxCenter).Equals(FVector3f(3000.f, 0.f, 0.f), 1e-2f));
		// The view at 30 m: half width 30 x 2, half height 30 x 1.
		TestTrue(*FString::Printf(TEXT("40 m deep, 120 m wide, 60 m high: %s"), *SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustBoxSize).ToString()),
			SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustBoxSize).Equals(FVector3f(4000.f, 12000.f, 6000.f), 1e-2f));
		TestEqual(TEXT("near, for the material"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::DustNear), 1000.f, 1e-2f);
		TestEqual(TEXT("far, for the material"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::DustFar), 5000.f, 1e-2f);
	});

	It("feeds TickComponent the ship's velocity and the afterburner's top speed", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		Numbers->DustMinSpeedMs = 60.f;
		Numbers->DustFollowRate = 6.f;
		Numbers->DustMaxPerSecond = 4000.f;
		Numbers->Control.TopSpeed = 60.f;
		Numbers->Control.AfterburnerMultiplier = 100.f / 60.f;

		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		if (!TestNotNull(TEXT("lines"), Dust))
		{
			return;
		}
		// Sideways, with the camera left where it is: the lines follow the ship, not the camera. The chase arm never
		// ticks in this bare world, so nothing moves the camera.
		if (!TestTrue(TEXT("the ship flies 90 m/s to the right"), FlyShip(FVector(0.0, 9000.0, 0.0))))
		{
			return;
		}
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);

		// The burner's top speed is 60 x 100/60 = 100 m/s (SpeedLimit(true)); without it, 60. DustMinSpeedMs is
		// 60, so 90 m/s asks for (90 - 60) / (100 - 60) = 0.75 of the lines. One 0.1 s step at 6/s covers
		// 1 - e^-0.6 = 0.451188 of the way there, leaving 0.338391, and 0.338391 x 4000 = 1353.565 lines a
		// second. Had TopSpeedMs used SpeedLimit(false), the top speed would be 60, the at-or-under-the-minimum
		// switch would light them fully instead, and the rate would be 0.451188 x 4000 = 1804.753: this fails.
		TestEqual(TEXT("the lines' spawn rate"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::SpawnRate), 1353.565f, 0.01f);
		TestTrue(*FString::Printf(TEXT("lying along the ship's flight: %s"), *SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustFlowDirection).ToString()),
			SKKBNiagaraTest::VectorParam(Dust, SKKBSpeedFxParams::DustFlowDirection).Equals(FVector3f(0.f, 1.f, 0.f), 1e-4f));
	});

	It("lights no line while only the camera moves, as when looking around a ship at rest (#56)", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		if (!TestNotNull(TEXT("the camera"), Camera) || !TestNotNull(TEXT("lines"), Dust))
		{
			return;
		}
		// A free look swings the camera around the ship: 9 m every 0.1 s is 90 m/s, well past DustMinSpeedMs, while the
		// ship itself stays put.
		const FVector Start = Camera->GetComponentLocation();
		for (int32 Step = 1; Step <= 5; ++Step)
		{
			Camera->SetWorldLocation(Start + FVector(0.0, 900.0 * Step, 0.0));
			SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		}
		TestEqual(TEXT("the ship is at rest"), Ship->GetBody()->GetPhysicsLinearVelocity().Size(), 0.0, 1e-3);
		TestEqual(TEXT("no lines"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::SpawnRate), 0.f);
	});

	It("lights no line or ribbon on a ship no player possesses", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		const UNiagaraComponent* Left = SpeedFx->GetTrail(true);
		const UNiagaraComponent* Right = SpeedFx->GetTrail(false);
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		if (!TestNotNull(TEXT("left ribbon"), Left) || !TestNotNull(TEXT("right ribbon"), Right) || !TestNotNull(TEXT("lines"), Dust))
		{
			return;
		}
		if (!TestTrue(TEXT("the ship flies 90 m/s"), FlyShip(FVector(9000.0, 0.0, 0.0))))
		{
			return;
		}
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);

		TestFalse(TEXT("no controller"), Ship->IsLocallyControlled());
		TestEqual(TEXT("no lines"), SKKBNiagaraTest::FloatParam(Dust, SKKBSpeedFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("no left ribbon"), SKKBNiagaraTest::IntParam(Left, SKKBSpeedFxParams::TrailSpawnCount), 0);
		TestEqual(TEXT("no right ribbon"), SKKBNiagaraTest::IntParam(Right, SKKBSpeedFxParams::TrailSpawnCount), 0);
	});

	It("names only user parameters its Niagara systems expose", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		const UNiagaraSystem* Trail = SpeedFx->GetTrail(true) ? SpeedFx->GetTrail(true)->GetAsset() : nullptr;
		const UNiagaraSystem* Dust = SpeedFx->GetDust() ? SpeedFx->GetDust()->GetAsset() : nullptr;
		if (!TestNotNull(TEXT("NS_ShipTrail"), Trail) || !TestNotNull(TEXT("NS_SpeedDust"), Dust))
		{
			return;
		}
		const FNiagaraTypeDefinition& Int = FNiagaraTypeDefinition::GetIntDef();
		const FNiagaraTypeDefinition& Float = FNiagaraTypeDefinition::GetFloatDef();
		const FNiagaraTypeDefinition& Color = FNiagaraTypeDefinition::GetColorDef();
		const FNiagaraTypeDefinition& Vec2 = FNiagaraTypeDefinition::GetVec2Def();
		const FNiagaraTypeDefinition& Vec3 = FNiagaraTypeDefinition::GetVec3Def();

		const TPair<const FNiagaraTypeDefinition*, FName> TrailParams[] = {
			{ &Int, SKKBSpeedFxParams::TrailSpawnCount }, { &Float, SKKBSpeedFxParams::Lifetime }, { &Color, SKKBSpeedFxParams::Color },
			{ &Float, SKKBSpeedFxParams::TrailWidth }, { &Float, SKKBSpeedFxParams::TrailWidthShare }, { &Float, SKKBSpeedFxParams::TrailLifeShare },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& P : TrailParams)
		{
			TestTrue(*FString::Printf(TEXT("NS_ShipTrail exposes %s"), *P.Value.ToString()), SKKBNiagaraTest::Exposes(Trail, *P.Key, P.Value));
		}
		const TPair<const FNiagaraTypeDefinition*, FName> DustParams[] = {
			{ &Float, SKKBSpeedFxParams::SpawnRate }, { &Float, SKKBSpeedFxParams::Lifetime }, { &Color, SKKBSpeedFxParams::Color },
			{ &Vec2, SKKBSpeedFxParams::DustSpriteSize }, { &Vec3, SKKBSpeedFxParams::DustBoxCenter }, { &Vec3, SKKBSpeedFxParams::DustBoxSize },
			{ &Vec3, SKKBSpeedFxParams::DustFlowDirection }, { &Float, SKKBSpeedFxParams::DustNear }, { &Float, SKKBSpeedFxParams::DustFar },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& P : DustParams)
		{
			TestTrue(*FString::Printf(TEXT("NS_SpeedDust exposes %s"), *P.Value.ToString()), SKKBNiagaraTest::Exposes(Dust, *P.Key, P.Value));
		}
	});

	It("disables interpolated spawning on NS_ShipTrail so per-frame points never interpolate backward", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		const UNiagaraSystem* Trail = SpeedFx->GetTrail(true) ? SpeedFx->GetTrail(true)->GetAsset() : nullptr;
		if (!TestNotNull(TEXT("NS_ShipTrail"), Trail))
		{
			return;
		}
		const TArray<FNiagaraEmitterHandle>& Handles = Trail->GetEmitterHandles();
		if (!TestTrue(TEXT("NS_ShipTrail has an emitter"), Handles.Num() > 0))
		{
			return;
		}
		for (const FNiagaraEmitterHandle& Handle : Handles)
		{
			const FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData();
			if (TestNotNull(*FString::Printf(TEXT("%s emitter data"), *Handle.GetName().ToString()), Data))
			{
				TestFalse(*FString::Printf(TEXT("%s disables interpolated spawning"), *Handle.GetName().ToString()),
					Data->UsesInterpolatedSpawning());
				TestEqual(*FString::Printf(TEXT("%s spawn mode is NoInterpolation"), *Handle.GetName().ToString()),
					Data->InterpolatedSpawnMode, ENiagaraInterpolatedSpawnMode::NoInterpolation);
			}
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
