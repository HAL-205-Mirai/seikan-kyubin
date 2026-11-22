#include "Misc/AutomationTest.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraTypes.h"
#include "Ship/SKKBExhaustFxComponent.h"
#include "Ship/SKKBExhaustFxParams.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The engine exhaust on the real ships: every SKKB ship carries it in C++ (BP_SKKBShip needs no resave), it ticks
 * after the model's motion, and a teleport or a reset in mid-burn leaves nothing burning, with the nozzle back at its
 * idle glow at once (Review Focus 2). The world
 * is a bare game world like the scout lifecycle spec's: the tests dispatch BeginPlay themselves and drive StepExhaust
 * with explicit input, since no tick and no async physics run in it.
 */
BEGIN_DEFINE_SPEC(FSKKBShipExhaustLifecycleSpec, "SKKB.Ship.ExhaustLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the scout lifecycle spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** The BP_SKKBShip spawned by BeforeEach; construction has run, BeginPlay has not. */
	ASKKBShipPawn* Ship = nullptr;

	/** The ship's exhaust component, the fixture's component under test. */
	USKKBExhaustFxComponent* Exhaust = nullptr;

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** The temp tuning the ship flies in a test that drives the exhaust. */
	USKKBShipTuning* Numbers = nullptr;

	/**
	 * Every number these tests assert on, distinct from the class defaults: the full-thrust nozzle brightness (the
	 * default is 4), the nozzle's idle glow and the halo's share, the motes' rates and lifetime and the haze's
	 * strengths, which the relocation test reads back, and the plume's lengths, which decide whether it shows.
	 */
	static constexpr float ThrusterIntensity = 3.f;
	static constexpr float NozzleIdleIntensity = 0.7f;
	static constexpr float HaloShare = 0.3f;
	static constexpr float MotesPerSecond = 100.f;
	static constexpr float MotesBurnerPerSecond = 300.f;
	static constexpr float MoteLifetimeS = 0.5f;
	static constexpr float HazeStrength = 0.2f;
	static constexpr float HazeBurnerStrength = 0.5f;
	static constexpr float PlumeLengthM = 2.5f;
	static constexpr float PlumeBurnerLengthM = 5.5f;

	/** The glow slot the exhaust lights: the hull's engine nozzle (#51). */
	static FName ThrusterSlot() { return FName(TEXT("M_Thruster")); }

	/** The game's ship. */
	static UClass* LoadShipClass()
	{
		return LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
	}

	/** A temp tuning with every number these tests' expectations are worked out from. */
	USKKBShipTuning* MakeTuning()
	{
		USKKBShipTuning* Tuning = TempTunings.Make(TEXT("ExhaustLifecycle"));
		if (Tuning)
		{
			Tuning->ExhaustRiseS = 0.1f;
			Tuning->ExhaustFallS = 0.2f;
			// The plume's own fall outlasts the motes' 0.2 s, so a relocation can land in the middle of it.
			Tuning->ExhaustPlumeFallS = 0.5f;
			Tuning->GlowThrusterIntensity = ThrusterIntensity;
			Tuning->ExhaustNozzleIdleIntensity = NozzleIdleIntensity;
			// The nozzle's own ramps: LightBurner's 12 frames pass the 0.1 s rise; the 0.6 s fall is still running
			// when a relocation in mid-burn must drop the nozzle to idle at once.
			Tuning->ExhaustNozzleRiseS = 0.1f;
			Tuning->ExhaustNozzleFallS = 0.6f;
			Tuning->ExhaustHaloShare = HaloShare;
			Tuning->ExhaustMotesPerSecond = MotesPerSecond;
			Tuning->ExhaustMotesBurnerPerSecond = MotesBurnerPerSecond;
			Tuning->ExhaustMoteLifetimeS = MoteLifetimeS;
			Tuning->ExhaustHazeStrength = HazeStrength;
			Tuning->ExhaustHazeBurnerStrength = HazeBurnerStrength;
			Tuning->ExhaustPlumeLengthM = PlumeLengthM;
			Tuning->ExhaustPlumeBurnerLengthM = PlumeBurnerLengthM;
			Tuning->NotifyEdited();
		}
		return Tuning;
	}

	/** The nozzle's dynamic instance through the ship's glow component; null without the slot. */
	UMaterialInstanceDynamic* NozzleMid() const
	{
		return Ship && Ship->Glow ? Ship->Glow->GetGlowMaterial(ThrusterSlot()) : nullptr;
	}

	/** A scalar parameter of Mid, or -1 when there is no MID. */
	static float ScalarOf(UMaterialInstanceDynamic* Mid, const FName Name)
	{
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	/** A float user parameter the component wrote on one of its Niagara systems; Fallback when it has none. */
	static float EffectParam(const UNiagaraComponent* Effect, const FName Name, const float Fallback)
	{
		const uint8* Data = Effect
			? Effect->GetOverrideParameters().GetParameterData(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), Name))
			: nullptr;
		return Data ? *reinterpret_cast<const float*>(Data) : Fallback;
	}

	/** Drives the exhaust to a full burner at full throttle: 12 frames of 1/60 s pass the tuning's 0.1 s rise. */
	void LightBurner(USKKBExhaustFxComponent& Component) const
	{
		FSKKBExhaustInput In;
		In.Throttle = 1.f;
		In.bAfterburner = true;
		In.Dt = 1.f / 60.f;
		const FVector Velocity = Ship ? Ship->GetFlightVelocity() : FVector::ZeroVector;
		for (int32 Index = 0; Index < 12; ++Index)
		{
			Component.StepExhaust(In, Velocity);
		}
	}

	/** One step with zero input at 1/60 s, at the ship's current velocity. */
	void StepDark(USKKBExhaustFxComponent& Component) const
	{
		FSKKBExhaustInput In;
		In.Dt = 1.f / 60.f;
		Component.StepExhaust(In, Ship ? Ship->GetFlightVelocity() : FVector::ZeroVector);
	}

	/** True when Tick lists Prerequisite among its prerequisites. */
	static bool HasPrerequisite(const FTickFunction& Tick, const FTickFunction& Prerequisite)
	{
		return Tick.GetPrerequisites().ContainsByPredicate([&Prerequisite](const FTickPrerequisite& Entry)
		{
			return Entry.PrerequisiteTickFunction == &Prerequisite;
		});
	}

	/** The halo's dynamic instance; null without the halo. */
	UMaterialInstanceDynamic* HaloMid() const
	{
		const UMaterialBillboardComponent* Halo = Exhaust ? Exhaust->GetHalo() : nullptr;
		return Halo && Halo->Elements.Num() > 0 ? Cast<UMaterialInstanceDynamic>(Halo->Elements[0].Material) : nullptr;
	}

	/** Asserts the nozzle and its halo are at the idle glow now. */
	void CheckNozzleIdle(const TCHAR* When)
	{
		UMaterialInstanceDynamic* Nozzle = NozzleMid();
		if (TestNotNull(*FString::Printf(TEXT("%s: the thruster's MID"), When), Nozzle))
		{
			TestEqual(*FString::Printf(TEXT("%s: the nozzle glows at idle"), When),
				ScalarOf(Nozzle, SKKBExhaustFxParams::Material::Intensity), NozzleIdleIntensity);
		}
		UMaterialInstanceDynamic* Halo = HaloMid();
		if (TestNotNull(*FString::Printf(TEXT("%s: the halo's MID"), When), Halo))
		{
			TestEqual(*FString::Printf(TEXT("%s: the halo at idle x share"), When),
				ScalarOf(Halo, SKKBExhaustFxParams::Material::Intensity), NozzleIdleIntensity * HaloShare, 1e-5f);
		}
	}

	/** Asserts the plume's beam and outer glow are built and Visible (or hidden). */
	void CheckPlumeVisible(const TCHAR* When, const bool bVisible)
	{
		const UStaticMeshComponent* Beam = Exhaust ? Exhaust->GetPlume() : nullptr;
		const UStaticMeshComponent* Glow = Exhaust ? Exhaust->GetPlumeGlow() : nullptr;
		if (TestNotNull(*FString::Printf(TEXT("%s: the plume beam"), When), Beam))
		{
			TestEqual(*FString::Printf(TEXT("%s: the plume beam is %s"), When, bVisible ? TEXT("shown") : TEXT("hidden")),
				Beam->IsVisible(), bVisible);
		}
		if (TestNotNull(*FString::Printf(TEXT("%s: the plume glow"), When), Glow))
		{
			TestEqual(*FString::Printf(TEXT("%s: the plume glow is %s"), When, bVisible ? TEXT("shown") : TEXT("hidden")),
				Glow->IsVisible(), bVisible);
		}
	}

	/**
	 * Asserts the exhaust is at rest now: both levels 0, the haze flat with no sprites spawning, no motes spawning, the
	 * plume hidden, and the nozzle and its halo at the idle glow.
	 */
	void CheckAtRest(const TCHAR* When)
	{
		if (!Exhaust)
		{
			return;
		}
		TestEqual(*FString::Printf(TEXT("%s: the thrust level"), When), Exhaust->GetThrustLevel(), 0.f);
		TestEqual(*FString::Printf(TEXT("%s: the burner level"), When), Exhaust->GetBurnerLevel(), 0.f);
		TestEqual(*FString::Printf(TEXT("%s: the plume's thrust level"), When), Exhaust->GetPlumeThrustLevel(), 0.f);
		TestEqual(*FString::Printf(TEXT("%s: the plume's burner level"), When), Exhaust->GetPlumeBurnerLevel(), 0.f);
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (TestNotNull(*FString::Printf(TEXT("%s: the haze"), When), Haze)
			&& TestNotNull(*FString::Printf(TEXT("%s: the motes"), When), Motes))
		{
			TestEqual(*FString::Printf(TEXT("%s: no haze sprites spawn"), When),
				EffectParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate, -1.f), 0.f);
			TestEqual(*FString::Printf(TEXT("%s: the haze is flat"), When),
				EffectParam(Haze, SKKBExhaustFxParams::Haze::Strength, -1.f), 0.f);
			TestEqual(*FString::Printf(TEXT("%s: no motes spawn"), When),
				EffectParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate, -1.f), 0.f);
		}
		CheckPlumeVisible(When, false);
		CheckNozzleIdle(When);
	}

END_DEFINE_SPEC(FSKKBShipExhaustLifecycleSpec)

void FSKKBShipExhaustLifecycleSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		// A delegate-dispatched UFUNCTION is silently dropped without it, as the flight's own specs found.
		World->InitializeActorsForPlay(FURL());
		UClass* ShipClass = LoadShipClass();
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
		{
			return;
		}
		Exhaust = Ship->GetExhaustFx();
		if (!TestNotNull(TEXT("the ship's exhaust"), Exhaust))
		{
			return;
		}
		Numbers = MakeTuning();
		if (TestNotNull(TEXT("the temp tuning"), Numbers))
		{
			SetShipTuning(Ship, Numbers);
		}
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		Numbers = nullptr;
		Exhaust = nullptr;
		Ship = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("every SKKB ship has the exhaust", [this]()
	{
		if (!World)
		{
			return;
		}
		// A plain C++ ship, with no Blueprint behind it.
		ASKKBShipPawn* NativeShip = World->SpawnActor<ASKKBShipPawn>();
		if (TestNotNull(TEXT("a spawned SKKB ship"), NativeShip))
		{
			TestNotNull(TEXT("the native ship's exhaust"), NativeShip->GetExhaustFx());
		}

		// BP_SKKBShip was saved before the exhaust existed; the component comes from the C++ class, so the Blueprint
		// neither stores it nor needs a resave. Its class defaults and an instance both have it.
		UClass* ShipClass = LoadShipClass();
		const ASKKBShipPawn* ShipDefaults = ShipClass ? GetDefault<ASKKBShipPawn>(ShipClass) : nullptr;
		if (TestNotNull(TEXT("BP_SKKBShip"), ShipClass) && TestNotNull(TEXT("BP_SKKBShip's defaults"), ShipDefaults))
		{
			TestNotNull(TEXT("the Blueprint's exhaust"), ShipDefaults->GetExhaustFx());
		}
		if (TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
		{
			USKKBExhaustFxComponent* ShipExhaust = Ship->GetExhaustFx();
			if (TestNotNull(TEXT("the instance's exhaust"), ShipExhaust))
			{
				TestTrue(TEXT("it is the ship's own component"), ShipExhaust->GetOwner() == Ship);
			}
		}
	});

	It("ticks after the model's motion", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		Ship->DispatchBeginPlay();
		USKKBShipModelMotionComponent* Motion = Ship->ModelMotion;
		if (!TestNotNull(TEXT("the model motion"), Motion))
		{
			return;
		}
		// The pawn's BeginPlay adds the edge, so the exhaust writes this frame's numbers after the model has moved.
		TestTrue(TEXT("the exhaust ticks after the model's motion"),
			HasPrerequisite(Exhaust->PrimaryComponentTick, Motion->PrimaryComponentTick));
		TestEqual(TEXT("the exhaust ticks in the post-physics group"),
			static_cast<int32>(Exhaust->PrimaryComponentTick.TickGroup), static_cast<int32>(TG_PostPhysics));
	});

	It("starts at idle when the ship begins play", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		// No tick and no step runs here: this is the state straight after the pawn's BeginPlay, whose ApplyShipTuning
		// relights the glow's thruster instance and then re-applies the exhaust's rest frame on top of it.
		Ship->DispatchBeginPlay();
		CheckNozzleIdle(TEXT("BeginPlay"));
		if (const UMaterialBillboardComponent* Halo = Exhaust->GetHalo())
		{
			TestTrue(TEXT("the halo is visible at rest"), Halo->IsVisible());
		}
		else
		{
			AddError(TEXT("the ship's exhaust built no halo"));
		}
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		if (TestNotNull(TEXT("the haze"), Haze))
		{
			TestEqual(TEXT("no haze sprites spawn"), EffectParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate, -1.f), 0.f);
			TestEqual(TEXT("the haze is flat"), EffectParam(Haze, SKKBExhaustFxParams::Haze::Strength, -1.f), 0.f);
		}
		CheckPlumeVisible(TEXT("BeginPlay"), false);
	});

	It("a live tuning edit keeps the nozzle at idle", [this]()
	{
		if (!Ship || !Numbers || !Ship->Glow)
		{
			return;
		}
		Ship->DispatchBeginPlay();
		UMaterialInstanceDynamic* Nozzle = NozzleMid();
		if (!TestNotNull(TEXT("the thruster's MID"), Nozzle))
		{
			return;
		}
		TestEqual(TEXT("idle at BeginPlay"), ScalarOf(Nozzle, SKKBExhaustFxParams::Material::Intensity),
			NozzleIdleIntensity);

		// The glow's own write is visible on the instance first, so the idle assertion below is not vacuous.
		Ship->Glow->ApplyGlow();
		TestEqual(TEXT("ApplyGlow lights the nozzle"), ScalarOf(Nozzle, SKKBExhaustFxParams::Material::Intensity),
			ThrusterIntensity);

		// The path Tick takes for a live edit: the version bumps, ApplyShipTuning runs, ApplyGlow writes the thruster's
		// brightness, and the exhaust re-applies its rest frame.
		Numbers->GlowThrusterIntensity = 5.f;
		Numbers->NotifyEdited();
		TestTrue(TEXT("the live edit applies"), Ship->RefreshTuningIfChanged());
		TestEqual(TEXT("the nozzle stays at idle"), ScalarOf(Nozzle, SKKBExhaustFxParams::Material::Intensity),
			NozzleIdleIntensity);

		// An edit of the idle glow itself shows at once, with no tick after it (a paused world).
		Numbers->ExhaustNozzleIdleIntensity = 0.9f;
		Numbers->NotifyEdited();
		TestTrue(TEXT("the idle edit applies"), Ship->RefreshTuningIfChanged());
		TestEqual(TEXT("the nozzle takes the new idle glow"), ScalarOf(Nozzle, SKKBExhaustFxParams::Material::Intensity),
			0.9f);
	});

	It("a teleport in mid-burn leaves nothing behind", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Ship->DispatchBeginPlay();

		const FTransform Where(FRotator(0.0, 45.0, 0.0), FVector(100000.0, 20000.0, -50000.0));
		for (const bool bTeleport : { true, false })
		{
			LightBurner(*Exhaust);
			TestTrue(*FString::Printf(TEXT("the thrust level is lit before the %s: %.4f"),
				bTeleport ? TEXT("teleport") : TEXT("reset"), Exhaust->GetThrustLevel()), Exhaust->GetThrustLevel() > 0.f);
			TestTrue(*FString::Printf(TEXT("the burner level is lit before the %s: %.4f"),
				bTeleport ? TEXT("teleport") : TEXT("reset"), Exhaust->GetBurnerLevel()), Exhaust->GetBurnerLevel() > 0.f);
			if (UNiagaraComponent* Haze = Exhaust->GetHaze())
			{
				TestEqual(TEXT("the haze bends at the burner's strength before the relocation"),
					EffectParam(Haze, SKKBExhaustFxParams::Haze::Strength, -1.f), HazeBurnerStrength);
				TestTrue(TEXT("haze sprites spawn before the relocation"),
					EffectParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate, -1.f) > 0.f);
			}
			if (UNiagaraComponent* Motes = Exhaust->GetMotes())
			{
				TestTrue(TEXT("the motes spawn before the relocation"),
					EffectParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate, -1.f) > 0.f);
			}
			CheckPlumeVisible(TEXT("before the relocation"), true);

			if (bTeleport)
			{
				Ship->TeleportTo(Where);
			}
			else
			{
				Ship->ResetTo(Where);
			}
			// Before any tick: the relocation hook cleared the rule and wrote the rest frame (the nozzle at idle at
			// once, not through its slow fall), and the old motes were restarted where the ship now is.
			CheckAtRest(bTeleport ? TEXT("right after the teleport") : TEXT("right after the reset"));

			// The next step with zero input stays at rest: the rule starts from the reset, not from the old levels.
			StepDark(*Exhaust);
			CheckAtRest(bTeleport ? TEXT("the step after the teleport") : TEXT("the step after the reset"));
		}
	});

	It("a teleport while the plume fades hides it at once", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Ship->DispatchBeginPlay();

		const FTransform Where(FRotator(0.0, -30.0, 0.0), FVector(-80000.0, 40000.0, 30000.0));
		for (const bool bTeleport : { true, false })
		{
			const TCHAR* const Relocation = bTeleport ? TEXT("teleport") : TEXT("reset");
			LightBurner(*Exhaust);
			// 15 dark frames (0.25 s) pass the motes' 0.2 s fall but not the plume's 0.5 s.
			for (int32 Index = 0; Index < 15; ++Index)
			{
				StepDark(*Exhaust);
			}
			TestEqual(*FString::Printf(TEXT("the motes are out before the %s"), Relocation), Exhaust->GetThrustLevel(), 0.f);
			TestTrue(*FString::Printf(TEXT("the plume still fades before the %s: %.4f"), Relocation,
				Exhaust->GetPlumeBurnerLevel()), Exhaust->GetPlumeBurnerLevel() > 0.f);
			CheckPlumeVisible(*FString::Printf(TEXT("mid-fade before the %s"), Relocation), true);

			if (bTeleport)
			{
				Ship->TeleportTo(Where);
			}
			else
			{
				Ship->ResetTo(Where);
			}
			CheckAtRest(bTeleport ? TEXT("right after the mid-fade teleport") : TEXT("right after the mid-fade reset"));
			StepDark(*Exhaust);
			CheckAtRest(bTeleport ? TEXT("the step after the mid-fade teleport") : TEXT("the step after the mid-fade reset"));
		}
	});

	It("a relocation before BeginPlay is safe", [this]()
	{
		// Not the fixture's ship: that one begins play in other cases. A ship that was only constructed has no haze or
		// motes yet, and the relocation hooks must still clear the rule without touching them.
		UClass* ShipClass = LoadShipClass();
		if (!World || !TestNotNull(TEXT("BP_SKKBShip"), ShipClass))
		{
			return;
		}
		// It overlaps the fixture's ship at the origin; AlwaysSpawn says the collision does not matter to this case.
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASKKBShipPawn* PendingShip = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity, SpawnParams);
		if (!TestNotNull(TEXT("a BP_SKKBShip that never began play"), PendingShip))
		{
			return;
		}
		USKKBExhaustFxComponent* PendingExhaust = PendingShip->GetExhaustFx();
		if (!TestNotNull(TEXT("its exhaust"), PendingExhaust))
		{
			return;
		}
		TestFalse(TEXT("play has not begun"), PendingShip->HasActorBegunPlay());
		TestNull(TEXT("no haze before BeginPlay"), PendingExhaust->GetHaze());
		TestNull(TEXT("no motes before BeginPlay"), PendingExhaust->GetMotes());
		TestNull(TEXT("no halo before BeginPlay"), PendingExhaust->GetHalo());
		TestNull(TEXT("no plume beam before BeginPlay"), PendingExhaust->GetPlume());
		TestNull(TEXT("no plume glow before BeginPlay"), PendingExhaust->GetPlumeGlow());

		// This is what SKKB.Ship.ScoutLifecycle already does to the wings: the hook runs on such a ship without a crash.
		const FTransform Where(FRotator(0.0, 90.0, 0.0), FVector(5000.0, 0.0, 0.0));
		PendingShip->TeleportTo(Where);
		TestEqual(TEXT("the teleport left the thrust level at 0"), PendingExhaust->GetThrustLevel(), 0.f);
		PendingShip->ResetTo(Where);
		TestEqual(TEXT("the reset left the burner level at 0"), PendingExhaust->GetBurnerLevel(), 0.f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
