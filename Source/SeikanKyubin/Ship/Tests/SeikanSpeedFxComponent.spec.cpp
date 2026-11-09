#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "FlightTestPlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuning.h"
#include "Ship/SeikanSpeedFxComponent.h"
#include "Ship/Tests/SeikanShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanSpeedFxComponentSpec, "SeikanKyubin.Ship.SpeedFxComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASeikanShipPawn* Ship = nullptr;
	USeikanSpeedFxComponent* SpeedFx = nullptr;

	/** The temp numbers the ship flies: tests edit this, never the real DA_SeikanShipTuning (spec 4.8). */
	FSeikanShipTempTunings TempTunings;
	USeikanShipTuning* Numbers = nullptr;

	/** The value a user parameter of Type has been given; Fallback when it has none. */
	template <typename T>
	static T Param(const UNiagaraComponent* Component, const FNiagaraTypeDefinition& Type, const FName Name, const T& Fallback)
	{
		const uint8* Data = Component ? Component->GetOverrideParameters().GetParameterData(FNiagaraVariable(Type, Name)) : nullptr;
		return Data ? *reinterpret_cast<const T*>(Data) : Fallback;
	}

	static float FloatParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<float>(Component, FNiagaraTypeDefinition::GetFloatDef(), Name, -1.f);
	}

	static FVector3f VectorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FVector3f>(Component, FNiagaraTypeDefinition::GetVec3Def(), Name, FVector3f(-1.f));
	}

	static FLinearColor ColorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FLinearColor>(Component, FNiagaraTypeDefinition::GetColorDef(), Name, FLinearColor(-1.f, -1.f, -1.f, -1.f));
	}

	/** Does System expose a user parameter of this type and name? */
	static bool Exposes(const UNiagaraSystem* System, const FNiagaraTypeDefinition& Type, const FName Name)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Name)) != INDEX_NONE;
	}

	/** Starts the ship's components; kept out of BeforeEach so a test can change the ship (drop its camera) first. */
	void StartShip()
	{
		if (Ship)
		{
			Ship->DispatchBeginPlay();
		}
	}

END_DEFINE_SPEC(FSeikanSpeedFxComponentSpec)

void FSeikanSpeedFxComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Ship = World ? World->SpawnActor<ASeikanShipPawn>() : nullptr;
		SpeedFx = Ship ? Ship->FindComponentByClass<USeikanSpeedFxComponent>() : nullptr;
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
		TestEqual(TEXT("left ribbon spawn rate"), FloatParam(Left, SeikanSpeedFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("right ribbon spawn rate"), FloatParam(Right, SeikanSpeedFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("lines spawn rate"), FloatParam(Dust, SeikanSpeedFxParams::SpawnRate), 0.f);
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
		TestTrue(TEXT("left on the left tip"), Left->GetAttachParent() == Ship->GetAttachPoint(ESeikanAttachPoint::WingTipLeft));
		TestTrue(TEXT("right on the right tip"), Right->GetAttachParent() == Ship->GetAttachPoint(ESeikanAttachPoint::WingTipRight));
		TestTrue(TEXT("lines on the camera"), Dust->GetAttachParent() == Ship->FindComponentByClass<UCameraComponent>());
	});

	It("gives both trails 60 points a second only while they lay trail", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		FSeikanSpeedFxFrame Frame;
		Frame.bTrailEmit = true;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestEqual(TEXT("laying, left"), FloatParam(SpeedFx->GetTrail(true), SeikanSpeedFxParams::SpawnRate), 60.f);
		TestEqual(TEXT("laying, right"), FloatParam(SpeedFx->GetTrail(false), SeikanSpeedFxParams::SpawnRate), 60.f);
		Frame.bTrailEmit = false;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestEqual(TEXT("not laying, left"), FloatParam(SpeedFx->GetTrail(true), SeikanSpeedFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("not laying, right"), FloatParam(SpeedFx->GetTrail(false), SeikanSpeedFxParams::SpawnRate), 0.f);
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
		FSeikanSpeedFxFrame Frame;
		Frame.TrailLifetimeS = 0.2f;
		Frame.TrailStrength = 0.5f;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		const UNiagaraComponent* Trail = SpeedFx->GetTrail(false);
		TestEqual(TEXT("40 cm wide"), FloatParam(Trail, SeikanSpeedFxParams::TrailWidth), 40.f, 1e-3f);
		TestEqual(TEXT("the tip's width is a quarter of that"), FloatParam(Trail, SeikanSpeedFxParams::TrailWidthShare), 0.25f, 1e-5f);
		TestEqual(TEXT("a point lives 0.2 s"), FloatParam(Trail, SeikanSpeedFxParams::Lifetime), 0.2f, 1e-5f);
		TestEqual(TEXT("a quarter of the longest life"), FloatParam(Trail, SeikanSpeedFxParams::TrailLifeShare), 0.25f, 1e-5f);
		TestEqual(TEXT("the colour carries TrailAlpha x the strength"), ColorParam(Trail, SeikanSpeedFxParams::Color).A, 0.1f, 1e-5f);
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
		SpeedFx->ApplyFrame(FSeikanSpeedFxFrame(), *Numbers, FVector2D(1.0, 1.0));
		const FLinearColor BlueWhite = ColorParam(SpeedFx->GetDust(), SeikanSpeedFxParams::Color);
		TestEqual(TEXT("0: the prototype's red"), BlueWhite.R, 0.78f, 1e-5f);
		TestEqual(TEXT("0: the prototype's blue"), BlueWhite.B, 1.f, 1e-5f);
		TestEqual(TEXT("the alpha is DustAlpha"), BlueWhite.A, 0.7f, 1e-5f);
		Numbers->DustWhiteness = 1.f;
		SpeedFx->ApplyFrame(FSeikanSpeedFxFrame(), *Numbers, FVector2D(1.0, 1.0));
		const FLinearColor White = ColorParam(SpeedFx->GetDust(), SeikanSpeedFxParams::Color);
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
		FSeikanSpeedFxFrame Frame;
		Frame.DustStrength = 0.25f;
		Frame.FlowMs = FVector(0.0, 80.0, 60.0); // 100 m/s
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		TestEqual(TEXT("a quarter of 1000 a second"), FloatParam(Dust, SeikanSpeedFxParams::SpawnRate), 250.f, 1e-3f);
		TestEqual(TEXT("a line lives DustLifetimeS"), FloatParam(Dust, SeikanSpeedFxParams::Lifetime), 0.7f, 1e-5f);
		const FVector2f Size = Param<FVector2f>(Dust, FNiagaraTypeDefinition::GetVec2Def(), SeikanSpeedFxParams::DustSpriteSize, FVector2f(-1.f));
		TestEqual(TEXT("2 cm wide"), Size.X, 2.f, 1e-3f);
		TestEqual(TEXT("100 m/s x 0.05 s is 5 m long"), Size.Y, 500.f, 1e-2f);
		TestTrue(*FString::Printf(TEXT("along the flow: %s"), *VectorParam(Dust, SeikanSpeedFxParams::DustFlowDirection).ToString()),
			VectorParam(Dust, SeikanSpeedFxParams::DustFlowDirection).Equals(FVector3f(0.f, 0.8f, 0.6f), 1e-5f));
	});

	It("keeps the lines lying the way they last did when the camera stops", [this]()
	{
		if (!SpeedFx)
		{
			return;
		}
		StartShip();
		FSeikanSpeedFxFrame Frame;
		Frame.FlowMs = FVector(0.0, 100.0, 0.0);
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		Frame.FlowMs = FVector::ZeroVector;
		SpeedFx->ApplyFrame(Frame, *Numbers, FVector2D(1.0, 1.0));
		TestTrue(TEXT("still to the right"), VectorParam(SpeedFx->GetDust(), SeikanSpeedFxParams::DustFlowDirection).Equals(FVector3f(0.f, 1.f, 0.f), 1e-5f));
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
		SpeedFx->ApplyFrame(FSeikanSpeedFxFrame(), *Numbers, FVector2D(2.0, 1.0));
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		TestTrue(*FString::Printf(TEXT("centred at 30 m: %s"), *VectorParam(Dust, SeikanSpeedFxParams::DustBoxCenter).ToString()),
			VectorParam(Dust, SeikanSpeedFxParams::DustBoxCenter).Equals(FVector3f(3000.f, 0.f, 0.f), 1e-2f));
		// The view at 30 m: half width 30 x 2, half height 30 x 1.
		TestTrue(*FString::Printf(TEXT("40 m deep, 120 m wide, 60 m high: %s"), *VectorParam(Dust, SeikanSpeedFxParams::DustBoxSize).ToString()),
			VectorParam(Dust, SeikanSpeedFxParams::DustBoxSize).Equals(FVector3f(4000.f, 12000.f, 6000.f), 1e-2f));
		TestEqual(TEXT("near, for the material"), FloatParam(Dust, SeikanSpeedFxParams::DustNear), 1000.f, 1e-2f);
		TestEqual(TEXT("far, for the material"), FloatParam(Dust, SeikanSpeedFxParams::DustFar), 5000.f, 1e-2f);
	});

	It("feeds TickComponent the camera's move and the afterburner's top speed", [this]()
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

		AFlightTestPlayerController* Controller = World ? World->SpawnActor<AFlightTestPlayerController>() : nullptr;
		if (!TestNotNull(TEXT("a player controller"), Controller))
		{
			return;
		}
		// A bare world has no game mode to spawn a player's controller, and no net driver: APlayerController's
		// IsLocalController (PlayerController.cpp) then counts only a controller with a ULocalPlayer. Mark it local the
		// way GameModeBase does, or the ship reads as not locally controlled and the lines stay dark.
		Controller->SetAsLocalPlayerController();
		Controller->Possess(Ship);
		TestTrue(TEXT("the ship is locally controlled"), Ship->IsLocallyControlled());
		StartShip();
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		const UNiagaraComponent* Dust = SpeedFx->GetDust();
		if (!TestNotNull(TEXT("the camera"), Camera) || !TestNotNull(TEXT("lines"), Dust))
		{
			return;
		}

		// The camera is moved by hand: the chase arm never ticks in this bare world, so nothing re-places it between
		// these ticks (and no other component moves the ship).
		const FVector Start = Camera->GetComponentLocation();
		Camera->SetWorldLocation(Start + FVector(600.0, 0.0, 0.0)); // 6 m in 0.1 s: 60 m/s
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		Camera->SetWorldLocation(Start + FVector(1500.0, 0.0, 0.0)); // 9 m more in 0.1 s: 90 m/s
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);

		// The burner's top speed is 60 x 100/60 = 100 m/s (SpeedLimit(true)); without it, 60. DustMinSpeedMs is
		// 60, so 90 m/s asks for (90 - 60) / (100 - 60) = 0.75 of the lines. One 0.1 s step at 6/s covers
		// 1 - e^-0.6 = 0.451188 of the way there, leaving 0.338391, and 0.338391 x 4000 = 1353.565 lines a
		// second. Had TopSpeedMs used SpeedLimit(false), the top speed would be 60, the at-or-under-the-minimum
		// switch would light them fully instead, and the rate would be 0.451188 x 4000 = 1804.753: this fails.
		TestEqual(TEXT("the lines' spawn rate"), FloatParam(Dust, SeikanSpeedFxParams::SpawnRate), 1353.565f, 0.01f);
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
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("left ribbon"), Left) || !TestNotNull(TEXT("right ribbon"), Right) || !TestNotNull(TEXT("lines"), Dust)
			|| !TestNotNull(TEXT("the camera"), Camera))
		{
			return;
		}

		const FVector Start = Camera->GetComponentLocation();
		Camera->SetWorldLocation(Start + FVector(600.0, 0.0, 0.0)); // 60 m/s
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);
		Camera->SetWorldLocation(Start + FVector(1500.0, 0.0, 0.0)); // 90 m/s
		SpeedFx->TickComponent(0.1f, LEVELTICK_All, nullptr);

		TestFalse(TEXT("no controller"), Ship->IsLocallyControlled());
		TestEqual(TEXT("no lines"), FloatParam(Dust, SeikanSpeedFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("no left ribbon"), FloatParam(Left, SeikanSpeedFxParams::SpawnRate), 0.f);
		TestEqual(TEXT("no right ribbon"), FloatParam(Right, SeikanSpeedFxParams::SpawnRate), 0.f);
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
		const FNiagaraTypeDefinition& Float = FNiagaraTypeDefinition::GetFloatDef();
		const FNiagaraTypeDefinition& Color = FNiagaraTypeDefinition::GetColorDef();
		const FNiagaraTypeDefinition& Vec2 = FNiagaraTypeDefinition::GetVec2Def();
		const FNiagaraTypeDefinition& Vec3 = FNiagaraTypeDefinition::GetVec3Def();

		const TPair<const FNiagaraTypeDefinition*, FName> TrailParams[] = {
			{ &Float, SeikanSpeedFxParams::SpawnRate }, { &Float, SeikanSpeedFxParams::Lifetime }, { &Color, SeikanSpeedFxParams::Color },
			{ &Float, SeikanSpeedFxParams::TrailWidth }, { &Float, SeikanSpeedFxParams::TrailWidthShare }, { &Float, SeikanSpeedFxParams::TrailLifeShare },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& P : TrailParams)
		{
			TestTrue(*FString::Printf(TEXT("NS_ShipTrail exposes %s"), *P.Value.ToString()), Exposes(Trail, *P.Key, P.Value));
		}
		const TPair<const FNiagaraTypeDefinition*, FName> DustParams[] = {
			{ &Float, SeikanSpeedFxParams::SpawnRate }, { &Float, SeikanSpeedFxParams::Lifetime }, { &Color, SeikanSpeedFxParams::Color },
			{ &Vec2, SeikanSpeedFxParams::DustSpriteSize }, { &Vec3, SeikanSpeedFxParams::DustBoxCenter }, { &Vec3, SeikanSpeedFxParams::DustBoxSize },
			{ &Vec3, SeikanSpeedFxParams::DustFlowDirection }, { &Float, SeikanSpeedFxParams::DustNear }, { &Float, SeikanSpeedFxParams::DustFar },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& P : DustParams)
		{
			TestTrue(*FString::Printf(TEXT("NS_SpeedDust exposes %s"), *P.Value.ToString()), Exposes(Dust, *P.Key, P.Value));
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
