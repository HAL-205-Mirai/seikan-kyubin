#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "Expressway/SKKBTunnelFxComponent.h"
#include "Expressway/Tests/SKKBExpresswayLookDefaults.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
#include "FlightTestPlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Ship/SKKBShipPawn.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The camera layer inside the tunnel: the Niagara streaks hung on the ship's camera, the amount the camera reads
 * from where it is, the flow direction across a rotated expressway, and the post-process take-over and give-back.
 * The world is the rider spec's bare game world: every frame is driven by hand through StepRide or TickComponent, so
 * nothing but this spec moves the camera or the rider.
 */
BEGIN_DEFINE_SPEC(FSKKBTunnelFxComponentSpec, "SKKB.Expressway.TunnelFx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	UCameraComponent* Camera = nullptr;
	USKKBExpresswayRiderComponent* Rider = nullptr;
	USKKBTunnelFxComponent* TunnelFx = nullptr;

	/** The transient tunings this test made; AfterEach discards them. */
	TArray<TObjectPtr<USKKBExpresswayTuning>> TempTunings;

	USKKBExpresswayTuning* MakeTuning()
	{
		return SKKBExpresswayTest::MakeTuning(GetTransientPackage(), TempTunings);
	}

	/**
	 * The expressway's camera-layer numbers, set explicitly: no behaviour case reads a C++ default. They are
	 * deliberately not the C++ defaults (80 m, 10 m, 600, 0.9, 2), so a hard-coded implementation cannot stay green.
	 */
	static void SetCameraLayerNumbers(ASKKBExpressway& Expressway)
	{
		Expressway.TunnelGateFadeM = 50.f;
		Expressway.TunnelWallFadeM = 5.f;
		Expressway.TunnelStreaksPerSecond = 450.f;
		Expressway.TunnelVignette = 0.7f;
		Expressway.TunnelFringe = 1.5f;
	}

	/** Spawns an expressway at Where, its gate B GateB in the actor's frame, with explicit tunnel colours and numbers. */
	ASKKBExpressway* SpawnExpressway(const FTransform& Where, const FVector& GateB,
		const FLinearColor& ColorA, const FLinearColor& ColorB)
	{
		if (!World)
		{
			return nullptr;
		}
		USKKBExpresswayTuning* ExpresswayTuning = MakeTuning();
		ASKKBExpressway* Expressway =
			World->SpawnActorDeferred<ASKKBExpressway>(ASKKBExpressway::StaticClass(), Where);
		if (!Expressway)
		{
			return nullptr;
		}
		Expressway->Tuning = ExpresswayTuning;
		Expressway->GateB = GateB;
		Expressway->TunnelColorA = ColorA;
		Expressway->TunnelColorB = ColorB;
		SetCameraLayerNumbers(*Expressway);
		Expressway->FinishSpawning(Where);
		return Expressway;
	}

	static FVector Axis(const ASKKBExpressway* Expressway)
	{
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		return (Shape.GateBCm - Shape.GateACm).GetSafeNormal();
	}

	static FVector MidCm(const ASKKBExpressway* Expressway)
	{
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		return Shape.GateACm + (Shape.GateBCm - Shape.GateACm) * 0.5;
	}

	/** Starts the ship's components; kept out of BeforeEach so a test can drop the camera first. */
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
		// A bare world has no game mode or net driver: APlayerController::IsLocalController then counts only a
		// controller with a ULocalPlayer, so mark it local the way GameModeBase does.
		Controller->SetAsLocalPlayerController();
		Controller->Possess(Ship);
		return Ship->IsLocallyControlled();
	}

	/** One frame of the camera layer's own tick. */
	void TickTunnel()
	{
		if (TunnelFx)
		{
			TunnelFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		}
	}

	/** Hands the rider an expressway with a hand-made sample in its corridor; true when that expressway then owns it. */
	bool HandTo(ASKKBExpressway* Expressway)
	{
		if (!Rider || !Expressway)
		{
			return false;
		}
		Rider->StepRide(SKKBExpresswayTest::MakeSample(MidCm(Expressway), Axis(Expressway) * 6000.0));
		return Rider->GetExpressway() == Expressway;
	}

	/** The camera's four post-process values as the take-over contract names them. */
	void SetCameraPostProcess(bool bVignetteOverride, float Vignette, bool bFringeOverride, float Fringe)
	{
		if (!Camera)
		{
			return;
		}
		Camera->PostProcessSettings.bOverride_VignetteIntensity = bVignetteOverride;
		Camera->PostProcessSettings.VignetteIntensity = Vignette;
		Camera->PostProcessSettings.bOverride_SceneFringeIntensity = bFringeOverride;
		Camera->PostProcessSettings.SceneFringeIntensity = Fringe;
	}

END_DEFINE_SPEC(FSKKBTunnelFxComponentSpec)

void FSKKBTunnelFxComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = SKKBExpresswayTest::CreateWorld();
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		SKKBExpresswayTest::InitializeActorsForPlay(World);
		Ship = SKKBExpresswayTest::SpawnShip(World);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Camera = Ship->FindComponentByClass<UCameraComponent>();
		Rider = SKKBExpresswayTest::GetRider(Ship);
		TunnelFx = Ship->FindComponentByClass<USKKBTunnelFxComponent>();
		TestNotNull(TEXT("the ship has its camera"), Camera);
		TestNotNull(TEXT("the ship has its expressway rider"), Rider);
		TestNotNull(TEXT("the ship has its tunnel effects"), TunnelFx);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
			World = nullptr;
		}
		Ship = nullptr;
		Camera = nullptr;
		Rider = nullptr;
		TunnelFx = nullptr;
		for (USKKBExpresswayTuning* Tuning : TempTunings)
		{
			Tuning->MarkAsGarbage();
		}
		TempTunings.Reset();
	});

	It("builds the streaks on the camera at BeginPlay", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		StartShip();
		const UNiagaraComponent* Streaks = TunnelFx->GetStreaks();
		if (!TestNotNull(TEXT("the streaks"), Streaks))
		{
			return;
		}
		TestTrue(TEXT("the streaks hang on the camera"), Streaks->GetAttachParent() == Camera);
		TestEqual(TEXT("they start dark before the first tick"), SKKBNiagaraTest::FloatParam(Streaks, SKKBTunnelFxParams::SpawnRate), 0.f);
	});

	It("builds nothing without a camera", [this]()
	{
		if (!TunnelFx || !Camera)
		{
			return;
		}
		Camera->DestroyComponent();
		StartShip();
		TestNull(TEXT("no streaks"), TunnelFx->GetStreaks());
		TickTunnel();
		TestNull(TEXT("a tick builds nothing"), TunnelFx->GetStreaks());
	});

	It("stops using a camera destroyed after BeginPlay", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestTrue(TEXT("the rider rides"), HandTo(Expressway)))
		{
			return;
		}
		SetCameraPostProcess(true, 0.2f, false, 0.7f);
		Camera->SetWorldLocation(MidCm(Expressway));
		TickTunnel();
		TestEqual(TEXT("inside: the full amount"), TunnelFx->GetAmount(), 1.f);
		TestEqual(TEXT("inside: the layer took the vignette over"), Camera->PostProcessSettings.VignetteIntensity,
			Expressway->TunnelVignette, 1.0e-6f);

		// The camera goes away after BeginPlay. DestroyComponent unregisters it and marks it garbage, but its memory
		// stays until GC: a tick that still used the pointer would write the layer's values over this poisoned one.
		// Niagara re-parents the streaks away from the dead camera, so they must also be told to stop spawning.
		UCameraComponent* const DestroyedCamera = Camera;
		const UNiagaraComponent* const Streaks = TunnelFx->GetStreaks();
		if (!TestNotNull(TEXT("the streaks"), Streaks))
		{
			return;
		}
		DestroyedCamera->DestroyComponent();
		TestFalse(TEXT("the camera is no longer valid"), IsValid(DestroyedCamera));
		DestroyedCamera->PostProcessSettings.VignetteIntensity = 0.33f;

		TickTunnel();
		TestEqual(TEXT("no camera: the streaks stop spawning"), SKKBNiagaraTest::FloatParam(Streaks,
			SKKBTunnelFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("the destroyed camera keeps the value the test gave it"),
			DestroyedCamera->PostProcessSettings.VignetteIntensity, 0.33f, 1.0e-6f);
	});

	It("spawns nothing outside any expressway", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		// Locally controlled, so the tick reaches the rider and finds no expressway; without this it would stop at
		// the local-control gate and never test the no-expressway path the name describes.
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		TestNotNull(TEXT("the streaks"), TunnelFx->GetStreaks());
		TickTunnel();
		TestEqual(TEXT("no expressway, no spawn"), SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("no expressway, no amount"), TunnelFx->GetAmount(), 0.f);
	});

	It("writes the strength to the streaks and the post-process", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		// The camera starts at the engine defaults, as the base contract reads them.
		SetCameraPostProcess(false, 0.4f, false, 0.f);

		TunnelFx->ApplyFrame(1.f, Expressway, FVector(37200.0, 0.0, 0.0));
		TestEqual(TEXT("1: the full spawn rate"), SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 450.f);
		TestEqual(TEXT("1: the vignette"), Camera->PostProcessSettings.VignetteIntensity, 0.7f, 1.0e-6f);
		TestEqual(TEXT("1: the fringe"), Camera->PostProcessSettings.SceneFringeIntensity, 1.5f, 1.0e-6f);
		TestTrue(TEXT("1: the vignette is overridden"), Camera->PostProcessSettings.bOverride_VignetteIntensity);
		TestTrue(TEXT("1: the fringe is overridden"), Camera->PostProcessSettings.bOverride_SceneFringeIntensity);

		TunnelFx->ApplyFrame(0.5f, Expressway, FVector(37200.0, 0.0, 0.0));
		TestEqual(TEXT("half: half the spawn rate"), SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 225.f);
		TestEqual(TEXT("half: the vignette between the default and the tunnel's"), Camera->PostProcessSettings.VignetteIntensity, 0.55f, 1.0e-6f);
		TestEqual(TEXT("half: the fringe between the default and the tunnel's"), Camera->PostProcessSettings.SceneFringeIntensity, 0.75f, 1.0e-6f);
	});

	It("reads the camera's place, not the ship's", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestTrue(TEXT("the rider is held"), HandTo(Expressway)))
		{
			return;
		}
		// The ship is inside the corridor, but the amount reads the camera's place.
		Ship->SetActorLocation(MidCm(Expressway));

		Camera->SetWorldLocation(FVector(-1000.0, 0.0, 0.0));
		TickTunnel();
		TestEqual(TEXT("before gate A: nothing"), TunnelFx->GetAmount(), 0.f);

		// Half the 50 m gate fade, where the fade's smoothstep is 0.5.
		Camera->SetWorldLocation(FVector(2500.0, 0.0, 0.0));
		TickTunnel();
		TestEqual(TEXT("half the gate fade: half"), TunnelFx->GetAmount(), 0.5f, 1.0e-4f);
		TestEqual(TEXT("half: half the streaks"), SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 225.f);

		Camera->SetWorldLocation(FVector(100000.0, 31000.0, 0.0));
		TickTunnel();
		TestEqual(TEXT("outside the wall: nothing"), TunnelFx->GetAmount(), 0.f);
	});

	It("shows while the rider is captured or cooling down", [this]()
	{
		if (!TunnelFx || !Rider)
		{
			return;
		}
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		const FVector Segment = Shape.GateBCm - Shape.GateACm;
		const FVector Mid = Shape.GateACm + Segment * 0.5;
		FVector Up;
		FVector Right;
		SKKBExpresswayMath::SlideFrame(Segment.GetSafeNormal(), Up, Right);

		// Captured: the field holds the ship a metre outside the wall, the camera sits mid-tube.
		Rider->StepRide(SKKBExpresswayTest::MakeSample(Mid + Right * (Shape.TubeRadiusCm + 1000.0)));
		TestEqual(TEXT("captured"), Rider->GetRide(), ESKKBExpresswayRide::Captured);
		Camera->SetWorldLocation(Mid);
		TickTunnel();
		TestEqual(TEXT("captured: the camera shows the tunnel"), TunnelFx->GetAmount(), 1.f);

		// GateCooldown: it left through gate B, and the expressway still owns it.
		Rider->ResetRide();
		Rider->StepRide(SKKBExpresswayTest::MakeSample(Mid, Segment.GetSafeNormal() * 6000.0));
		const double FlowTopMs = static_cast<double>(SKKBExpresswayTest::FeelDefaults().FlowTopSpeedMs);
		Rider->StepRide(SKKBExpresswayTest::WithCarries(
			SKKBExpresswayTest::MakeSample(Shape.GateBCm + Segment.GetSafeNormal() * 5000.0,
				Segment.GetSafeNormal() * 6000.0),
			Segment.GetSafeNormal() * FlowTopMs, FVector::ZeroVector, Segment.GetSafeNormal() * FlowTopMs));
		TestEqual(TEXT("cooling down"), Rider->GetRide(), ESKKBExpresswayRide::GateCooldown);
		TestTrue(TEXT("the expressway still owns it"), Rider->GetExpressway() == Expressway);
		Camera->SetWorldLocation(Mid);
		TickTunnel();
		TestEqual(TEXT("cooling down: the camera still shows the tunnel"), TunnelFx->GetAmount(), 1.f);
	});

	It("reads the expressway it is in", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		const FLinearColor FirstA(0.2f, 0.7f, 0.9f, 1.f);
		const FLinearColor FirstB(0.9f, 0.9f, 0.3f, 1.f);
		const FLinearColor SecondA(0.9f, 0.3f, 0.4f, 1.f);
		const FLinearColor SecondB(0.3f, 0.9f, 0.5f, 1.f);
		ASKKBExpressway* First = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FirstA, FirstB);
		ASKKBExpressway* Second = SpawnExpressway(
			FTransform(FRotator(10.0, 40.0, 0.0), FVector(0.0, 300000.0, 0.0)), FVector(180000.0, 0.0, 0.0),
			SecondA, SecondB);
		if (!TestNotNull(TEXT("first expressway"), First) || !TestNotNull(TEXT("second expressway"), Second)
			|| !TestTrue(TEXT("the first owns the ship"), HandTo(First)))
		{
			return;
		}
		Camera->SetWorldLocation(MidCm(Second));
		TickTunnel();
		TestEqual(TEXT("the first owns it, so the second's tube shows nothing"), TunnelFx->GetAmount(), 0.f);

		// A sample in the second's corridor releases the first and takes the second. A riding ship keeps its owner
		// while it leaves the region (it may be riding out through a gate), so let go first, as a ride that ends does.
		Rider->ResetRide();
		if (!TestTrue(TEXT("the second takes over"), HandTo(Second)))
		{
			return;
		}
		Camera->SetWorldLocation(MidCm(Second));
		TickTunnel();
		TestEqual(TEXT("the second's shape now shows"), TunnelFx->GetAmount(), 1.f);
		const FLinearColor ColorA = SKKBNiagaraTest::ColorParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::ColorA);
		const FLinearColor ColorB = SKKBNiagaraTest::ColorParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::ColorB);
		TestEqual(TEXT("the second's colour A: red"), ColorA.R, SecondA.R, 1.0e-6f);
		TestEqual(TEXT("the second's colour A: green"), ColorA.G, SecondA.G, 1.0e-6f);
		TestEqual(TEXT("the second's colour A: blue"), ColorA.B, SecondA.B, 1.0e-6f);
		TestEqual(TEXT("the second's colour B: red"), ColorB.R, SecondB.R, 1.0e-6f);
		TestEqual(TEXT("the second's colour B: green"), ColorB.G, SecondB.G, 1.0e-6f);
		TestEqual(TEXT("the second's colour B: blue"), ColorB.B, SecondB.B, 1.0e-6f);
	});

	It("flows the streaks along the ship's travel, either way", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(
			FTransform(FRotator(10.0, 40.0, 0.0), FVector::ZeroVector), FVector(180000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		const FVector FlowAxis = Axis(Expressway);

		TunnelFx->ApplyFrame(1.f, Expressway, FlowAxis * 37200.0);
		TestEqual(TEXT("along the axis: the axis"), FVector(SKKBNiagaraTest::VectorParam(TunnelFx->GetStreaks(),
			SKKBTunnelFxParams::FlowDirection)), FlowAxis, 1.0e-4f);

		TunnelFx->ApplyFrame(1.f, Expressway, -FlowAxis * 37200.0);
		TestEqual(TEXT("against the axis: the other way"), FVector(SKKBNiagaraTest::VectorParam(TunnelFx->GetStreaks(),
			SKKBTunnelFxParams::FlowDirection)), -FlowAxis, 1.0e-4f);

		// Under 1 m/s along the axis, the nose's sign decides: at the identity rotation the nose is world +X.
		Ship->SetActorRotation(FRotator::ZeroRotator);
		TunnelFx->ApplyFrame(1.f, Expressway, FVector(10.0, 0.0, 0.0));
		TestEqual(TEXT("at rest, the nose's way"), FVector(SKKBNiagaraTest::VectorParam(TunnelFx->GetStreaks(),
			SKKBTunnelFxParams::FlowDirection)), FlowAxis, 1.0e-4f);

		Ship->SetActorRotation(FRotator(0.0, 180.0, 0.0));
		TunnelFx->ApplyFrame(1.f, Expressway, FVector(10.0, 0.0, 0.0));
		TestEqual(TEXT("at rest, the turned nose's way"), FVector(SKKBNiagaraTest::VectorParam(TunnelFx->GetStreaks(),
			SKKBTunnelFxParams::FlowDirection)), -FlowAxis, 1.0e-4f);
	});

	It("spawns nothing for a ship no player controls locally", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestTrue(TEXT("the rider rides"), HandTo(Expressway)))
		{
			return;
		}
		// The camera is mid-tube, where the place alone reads as fully inside, and has post-process values of its own.
		SetCameraPostProcess(true, 0.2f, false, 0.7f);
		Camera->SetWorldLocation(MidCm(Expressway));
		TestFalse(TEXT("no player controls the ship"), Ship->IsLocallyControlled());
		TickTunnel();
		TestEqual(TEXT("no controller: no amount"), TunnelFx->GetAmount(), 0.f);
		TestEqual(TEXT("no controller: no streaks"),
			SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 0.f);
		TestTrue(TEXT("no controller: the vignette flag is untouched"),
			Camera->PostProcessSettings.bOverride_VignetteIntensity);
		TestEqual(TEXT("no controller: the camera's own vignette"),
			Camera->PostProcessSettings.VignetteIntensity, 0.2f, 1.0e-6f);
		TestFalse(TEXT("no controller: the fringe flag is untouched"),
			Camera->PostProcessSettings.bOverride_SceneFringeIntensity);
		TestEqual(TEXT("no controller: the camera's own fringe"),
			Camera->PostProcessSettings.SceneFringeIntensity, 0.7f, 1.0e-6f);

		// A local player's ship does show the tunnel: the controller decides, not the camera's place.
		if (!TestTrue(TEXT("a local player controls the ship"), PossessShip()))
		{
			return;
		}
		TickTunnel();
		TestEqual(TEXT("with a controller: the full amount"), TunnelFx->GetAmount(), 1.f);
		TestEqual(TEXT("with a controller: the full spawn rate"),
			SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 450.f);
		TestEqual(TEXT("with a controller: the vignette is taken over"),
			Camera->PostProcessSettings.VignetteIntensity, 0.7f, 1.0e-6f);
	});

	It("fades out and restores the post-process when the rider lets go", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		if (!TestTrue(TEXT("the ship is locally controlled"), PossessShip()))
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway) || !TestTrue(TEXT("the rider rides"), HandTo(Expressway)))
		{
			return;
		}
		SetCameraPostProcess(true, 0.2f, false, 0.7f);
		Camera->SetWorldLocation(MidCm(Expressway));
		TickTunnel();
		TestEqual(TEXT("inside: the full amount"), TunnelFx->GetAmount(), 1.f);
		TestEqual(TEXT("inside: the full spawn rate"), SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 450.f);

		// The rider lets go with the camera still mid-tube: the next tick fades out and gives the camera its own back.
		Rider->ResetRide();
		TickTunnel();
		TestEqual(TEXT("let go: nothing spawns"), SKKBNiagaraTest::FloatParam(TunnelFx->GetStreaks(), SKKBTunnelFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("let go: the amount is 0"), TunnelFx->GetAmount(), 0.f);
		TestTrue(TEXT("let go: the vignette flag is back on"), Camera->PostProcessSettings.bOverride_VignetteIntensity);
		TestEqual(TEXT("let go: the camera's own vignette"), Camera->PostProcessSettings.VignetteIntensity, 0.2f, 1.0e-6f);
		TestFalse(TEXT("let go: the fringe flag is back off"), Camera->PostProcessSettings.bOverride_SceneFringeIntensity);
		TestEqual(TEXT("let go: the camera's own fringe"), Camera->PostProcessSettings.SceneFringeIntensity, 0.7f, 1.0e-6f);
	});

	It("restores the camera's own post-process exactly", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		StartShip();
		ASKKBExpressway* Expressway = SpawnExpressway(FTransform::Identity, FVector(200000.0, 0.0, 0.0),
			FLinearColor(0.1f, 0.55f, 1.f, 1.f), FLinearColor(1.f, 0.4f, 0.55f, 1.f));
		if (!TestNotNull(TEXT("expressway"), Expressway))
		{
			return;
		}
		// The camera's own post-process: vignette on at 0.2, fringe off at 0.7.
		SetCameraPostProcess(true, 0.2f, false, 0.7f);

		TunnelFx->ApplyFrame(0.5f, Expressway, FVector(37200.0, 0.0, 0.0));
		TestEqual(TEXT("half: the vignette from 0.2 toward the tunnel's 0.7"), Camera->PostProcessSettings.VignetteIntensity, 0.45f, 1.0e-6f);
		TestEqual(TEXT("half: the fringe from the default 0 toward the tunnel's 1.5"), Camera->PostProcessSettings.SceneFringeIntensity, 0.75f, 1.0e-6f);

		TunnelFx->ApplyFrame(0.f, Expressway, FVector(37200.0, 0.0, 0.0));
		TestTrue(TEXT("out: the vignette flag is back on"), Camera->PostProcessSettings.bOverride_VignetteIntensity);
		TestEqual(TEXT("out: the camera's own vignette"), Camera->PostProcessSettings.VignetteIntensity, 0.2f, 1.0e-6f);
		TestFalse(TEXT("out: the fringe flag is back off"), Camera->PostProcessSettings.bOverride_SceneFringeIntensity);
		TestEqual(TEXT("out: the camera's own fringe"), Camera->PostProcessSettings.SceneFringeIntensity, 0.7f, 1.0e-6f);

		// In and out again: the second take-over saves the camera's own values again, not the layer's.
		TunnelFx->ApplyFrame(1.f, Expressway, FVector(37200.0, 0.0, 0.0));
		TestEqual(TEXT("again in: the tunnel's vignette"), Camera->PostProcessSettings.VignetteIntensity, 0.7f, 1.0e-6f);
		TunnelFx->ApplyFrame(0.f, Expressway, FVector(37200.0, 0.0, 0.0));
		TestTrue(TEXT("again out: the vignette flag is back on"), Camera->PostProcessSettings.bOverride_VignetteIntensity);
		TestEqual(TEXT("again out: the camera's own vignette"), Camera->PostProcessSettings.VignetteIntensity, 0.2f, 1.0e-6f);
		TestFalse(TEXT("again out: the fringe flag is back off"), Camera->PostProcessSettings.bOverride_SceneFringeIntensity);
		TestEqual(TEXT("again out: the camera's own fringe"), Camera->PostProcessSettings.SceneFringeIntensity, 0.7f, 1.0e-6f);

		// Ended while still inside: EndPlay gives the camera its own back too.
		TunnelFx->ApplyFrame(1.f, Expressway, FVector(37200.0, 0.0, 0.0));
		TunnelFx->EndPlay(EEndPlayReason::Quit);
		TestTrue(TEXT("ended: the vignette flag is back on"), Camera->PostProcessSettings.bOverride_VignetteIntensity);
		TestEqual(TEXT("ended: the camera's own vignette"), Camera->PostProcessSettings.VignetteIntensity, 0.2f, 1.0e-6f);
		TestFalse(TEXT("ended: the fringe flag is back off"), Camera->PostProcessSettings.bOverride_SceneFringeIntensity);
		TestEqual(TEXT("ended: the camera's own fringe"), Camera->PostProcessSettings.SceneFringeIntensity, 0.7f, 1.0e-6f);
	});

	It("pins the camera layer start values", [this]()
	{
		// The one place the camera layer's start values are pinned is the look-defaults table; this test reads its
		// group back. The behaviour cases above set their own inputs.
		const ASKKBExpressway* ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("the expressway class defaults"), ClassDefaults))
		{
			return;
		}
		SKKBExpresswayLookDefaults::TestGroup(*this, ClassDefaults,
			SKKBExpresswayLookDefaults::EGroup::CameraLayer);
	});

	It("names only user parameters its Niagara system exposes", [this]()
	{
		if (!TunnelFx)
		{
			return;
		}
		StartShip();
		const UNiagaraComponent* Streaks = TunnelFx->GetStreaks();
		const UNiagaraSystem* System = Streaks ? Streaks->GetAsset() : nullptr;
		if (!TestNotNull(TEXT("NS_SKKBTunnelStreaks"), System))
		{
			return;
		}
		const FNiagaraTypeDefinition& Float = FNiagaraTypeDefinition::GetFloatDef();
		const FNiagaraTypeDefinition& Color = FNiagaraTypeDefinition::GetColorDef();
		const FNiagaraTypeDefinition& Vec3 = FNiagaraTypeDefinition::GetVec3Def();

		const TPair<const FNiagaraTypeDefinition*, FName> Parameters[] = {
			{ &Float, SKKBTunnelFxParams::SpawnRate },
			{ &Color, SKKBTunnelFxParams::ColorA },
			{ &Color, SKKBTunnelFxParams::ColorB },
			{ &Vec3, SKKBTunnelFxParams::FlowDirection },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& Parameter : Parameters)
		{
			TestTrue(*FString::Printf(TEXT("NS_SKKBTunnelStreaks exposes %s"), *Parameter.Value.ToString()),
				SKKBNiagaraTest::Exposes(System, *Parameter.Key, Parameter.Value));
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
