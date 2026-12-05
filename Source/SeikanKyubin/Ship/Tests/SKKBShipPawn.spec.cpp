#include "Misc/AutomationTest.h"

#include "Cargo/CargoRing.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h" // defines ENABLE_DRAW_DEBUG, which guards the ShowAttachPoints test
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "PhysicsEngine/BodySetup.h"
#include "Ship/SKKBShipAttachPoints.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "Stellar/StellarCollision.h"
#include "Stellar/StellarSystemActor.h"
#include "UObject/UnrealType.h"
#include "World/WorldBoundaryActor.h"
#include "World/WorldBoundaryVisualComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipPawnSpec, "SKKB.Ship.SKKBShipPawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** A USKKBShipTuning asset in /Temp, never the designers' asset. */
	USKKBShipTuning* MakeTuning()
	{
		return TempTunings.Make(TEXT("PawnTuning"));
	}

	ASKKBShipPawn* SpawnShip(const FTransform& Where = FTransform::Identity)
	{
		return World ? World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), Where) : nullptr;
	}

	ASKKBShipPawn* SpawnShipAt(const FVector& Where)
	{
		return World ? World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform(Where)) : nullptr;
	}

	/** Spawns the ship without running its construction, so the test can set the authored properties first. */
	ASKKBShipPawn* SpawnShipDeferred()
	{
		return World ? World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity) : nullptr;
	}

	/** AFlightShipPawn::Tick is protected; AActor::Tick is public and virtual. */
	void TickShip(ASKKBShipPawn* Ship, float Dt)
	{
		if (Ship)
		{
			static_cast<AActor*>(Ship)->Tick(Dt);
		}
	}

	/** The mesh's first simple-collision sphere radius in cm, or -1 when it has none. */
	static float SphereRadiusCm(const UStaticMesh* Mesh)
	{
		const UBodySetup* BodySetup = Mesh ? Mesh->GetBodySetup() : nullptr;
		return BodySetup && BodySetup->AggGeom.SphereElems.Num() > 0
			? BodySetup->AggGeom.SphereElems[0].Radius
			: -1.f;
	}

	/** Reads the bool property of Class's CDO; false when there is no such property, so callers test that too. */
	static bool DefaultBoolProperty(const UClass* Class, const FName Name, bool& OutValue)
	{
		const FBoolProperty* Property = FindFProperty<FBoolProperty>(Class, Name);
		if (!Property)
		{
			return false;
		}
		OutValue = Property->GetPropertyValue_InContainer(Class->GetDefaultObject());
		return true;
	}

END_DEFINE_SPEC(FSKKBShipPawnSpec)

void FSKKBShipPawnSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world, like the plugin's own ship specs: no game mode and no player controller.
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("spawns and ticks a frame with no mesh, model transform or tuning set", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestNull(TEXT("no model mesh"), Ship->GetShipModel() ? Ship->GetShipModel()->GetStaticMesh() : nullptr);
		TickShip(Ship, 1.0f / 60.0f);
	});

	It("points only game-world ships at the class defaults and warns once per ship", [this]()
	{
		// The fallback pointer must never be written on a CDO: a saved Blueprint or level would then carry it.
		TestNull(TEXT("the native CDO's Tuning"), GetDefault<ASKKBShipPawn>()->GetTuning());

		// An editor-world ship is not a game-world instance; its Tuning must stay as authored.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (TestNotNull(TEXT("editor world"), EditorWorld))
		{
			ASKKBShipPawn* EditorShip = EditorWorld->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass());
			if (TestNotNull(TEXT("an editor-world ship"), EditorShip))
			{
				TestNull(TEXT("the editor-world ship keeps Tuning unset"), EditorShip->GetTuning());
			}
			EditorWorld->DestroyWorld(false);
		}

		// Construction and the tick both resolve the fallback; the "no Tuning asset" message must still be said once.
		// The PIE world type makes it a Warning, the level the automation log capture checks (a bare Game world logs
		// it at Log level, which the expected-message filter does not see).
		AddExpectedMessagePlain(TEXT("has no Tuning asset"), EAutomationExpectedMessageFlags::Contains, 1);
		TGuardValue<TEnumAsByte<EWorldType::Type>> PIEPlayInEditorWorld(World->WorldType, EWorldType::PIE);
		ASKKBShipPawn* Ship = SpawnShip();
		if (TestNotNull(TEXT("ship spawned"), Ship))
		{
			TickShip(Ship, 1.0f / 60.0f);
			TickShip(Ship, 1.0f / 60.0f);
			TestTrue(TEXT("the ship flies the class defaults"),
				Ship->GetTuning() == GetDefault<USKKBShipTuning>());
			TestTrue(TEXT("GetShipNumbers is the class defaults"),
				Ship->GetShipNumbers() == GetDefault<USKKBShipTuning>());
		}
	});

	It("places every attach point at its anchor plus its table offset, on its row's parent", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube mesh"), Cube))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// The engine cube is 100 cm across; the ModelRadiusM that scales its bounds by 0.5 also scales the 100 cm
		// cube by 0.5, so it spans 25 cm each way, whatever the yaw.
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->ModelRadiusM = static_cast<float>(0.5 * Cube->GetBounds().SphereRadius / 100.0);
		Ship->ShipModelMesh = Cube;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);

		const FBox ModelBox(FVector(-25.0), FVector(25.0));
		const FBox ShipBox = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("model box %s"), *ShipBox.ToString()),
			ShipBox.IsValid && ShipBox.Min.Equals(ModelBox.Min, 1e-3) && ShipBox.Max.Equals(ModelBox.Max, 1e-3));

		for (const FSKKBAttachPointSpec& Row : SKKBAttachPoints::GetTable())
		{
			const FString Name = SKKBAttachPoints::GetPointName(Row.Point).ToString();
			const FVector Expected = SKKBAttachPoints::GetAnchorLocation(Row.Anchor, ModelBox) + Row.OffsetM * 100.0;
			const USceneComponent* Parent = Row.Parent == ESKKBAttachParent::Body ? Ship->GetBody() : Ship->GetVisualRoot();

			const USceneComponent* Component = Ship->GetAttachPoint(Row.Point);
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), *Name), Component))
			{
				TestEqualSensitive(TEXT("component named after the point"), Component->GetName(), Name);
				TestTrue(*FString::Printf(TEXT("%s at %s, expected %s"), *Name, *Component->GetRelativeLocation().ToString(),
					*Expected.ToString()), Component->GetRelativeLocation().Equals(Expected, 1e-3));
				TestTrue(*FString::Printf(TEXT("%s on its row's parent"), *Name), Component->GetAttachParent() == Parent);
			}

			if (Row.Mirror != ESKKBAttachPoint::Count)
			{
				const FString MirrorName = SKKBAttachPoints::GetPointName(Row.Mirror).ToString();
				const FVector MirrorExpected(Expected.X, -Expected.Y, Expected.Z);
				const USceneComponent* Mirror = Ship->GetAttachPoint(Row.Mirror);
				if (TestNotNull(*FString::Printf(TEXT("%s exists"), *MirrorName), Mirror))
				{
					TestEqualSensitive(TEXT("mirror named after the point"), Mirror->GetName(), MirrorName);
					TestTrue(*FString::Printf(TEXT("%s mirrors Y: %s, expected %s"), *MirrorName,
						*Mirror->GetRelativeLocation().ToString(), *MirrorExpected.ToString()),
						Mirror->GetRelativeLocation().Equals(MirrorExpected, 1e-3));
					TestTrue(*FString::Printf(TEXT("%s on its row's parent"), *MirrorName), Mirror->GetAttachParent() == Parent);
				}
			}
		}

		TestTrue(TEXT("ship model hangs on the visual root"), Ship->GetShipModel()->GetAttachParent() == Ship->GetVisualRoot());
	});

	It("has no attach point for Count", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestNull(TEXT("no component for Count"), Ship->GetAttachPoint(ESKKBAttachPoint::Count));
		TestTrue(TEXT("identity transform for Count"),
			Ship->GetAttachPointTransform(ESKKBAttachPoint::Count).Equals(FTransform::Identity));
		TestFalse(TEXT("Count cannot be nudged"), Ship->NudgeAttachPoint(ESKKBAttachPoint::Count, FVector(1.0, 0.0, 0.0)));
		TestTrue(TEXT("no row for Count"), Ship->DescribeAttachPointRow(ESKKBAttachPoint::Count).IsEmpty());
	});

	It("nudges a point and its mirror on this ship only and describes the row to paste", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		ASKKBShipPawn* Other = SpawnShipAt(FVector(1000.0, 0.0, 0.0));
		const FSKKBAttachPointSpec* Row = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::WingTipRight);
		// The components before the nudges; a missing point is a named failure, not the crash the dereference would be.
		USceneComponent* const RightTip = Ship ? Ship->GetAttachPoint(ESKKBAttachPoint::WingTipRight) : nullptr;
		USceneComponent* const LeftTip = Ship ? Ship->GetAttachPoint(ESKKBAttachPoint::WingTipLeft) : nullptr;
		USceneComponent* const OtherRightTip = Other ? Other->GetAttachPoint(ESKKBAttachPoint::WingTipRight) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("other ship spawned"), Other)
			|| !TestNotNull(TEXT("the wing tip row"), Row)
			|| !TestNotNull(TEXT("the right wing tip component"), RightTip)
			|| !TestNotNull(TEXT("the left wing tip component"), LeftTip)
			|| !TestNotNull(TEXT("the other ship's right wing tip"), OtherRightTip))
		{
			return;
		}
		// No model: every anchor is the origin, so a point sits at its offset.
		const FVector Before = Row->OffsetM * 100.0;

		TestTrue(TEXT("nudge the right wing tip"), Ship->NudgeAttachPoint(ESKKBAttachPoint::WingTipRight, FVector(0.1, 0.2, 0.0)));
		TestTrue(*FString::Printf(TEXT("right wing tip moved: %s"), *RightTip->GetRelativeLocation().ToString()),
			RightTip->GetRelativeLocation().Equals(Before + FVector(10.0, 20.0, 0.0), 1e-3));
		TestTrue(*FString::Printf(TEXT("left wing tip follows, mirrored: %s"), *LeftTip->GetRelativeLocation().ToString()),
			LeftTip->GetRelativeLocation().Equals(FVector(Before.X + 10.0, -(Before.Y + 20.0), Before.Z), 1e-3));
		TestTrue(TEXT("the other ship keeps its wing tip"), OtherRightTip->GetRelativeLocation().Equals(Before, 1e-3));
		TestEqualSensitive(TEXT("the row to paste"), Ship->DescribeAttachPointRow(ESKKBAttachPoint::WingTipRight),
			SKKBAttachPoints::FormatRow(*Row, Row->OffsetM + FVector(0.1, 0.2, 0.0)));
		TestEqualSensitive(TEXT("the mirror describes its row"), Ship->DescribeAttachPointRow(ESKKBAttachPoint::WingTipLeft),
			Ship->DescribeAttachPointRow(ESKKBAttachPoint::WingTipRight));

		// Nudging the mirror moves the row's point with Y negated: 0.2 m inward on the left (+Y) takes the right's
		// +0.2 m back.
		TestTrue(TEXT("nudge the left wing tip"), Ship->NudgeAttachPoint(ESKKBAttachPoint::WingTipLeft, FVector(0.0, 0.2, 0.0)));
		TestTrue(*FString::Printf(TEXT("right wing tip back on Y: %s"), *RightTip->GetRelativeLocation().ToString()),
			RightTip->GetRelativeLocation().Equals(Before + FVector(10.0, 0.0, 0.0), 1e-3));
	});

#if !UE_BUILD_SHIPPING
	It("nudges every SKKB ship's point from skkb.NudgeAttachPoint", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		const FSKKBAttachPointSpec* Row = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::CargoMuzzle);
		USceneComponent* Muzzle = Ship ? Ship->GetAttachPoint(ESKKBAttachPoint::CargoMuzzle) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the cargo muzzle row"), Row)
			|| !TestNotNull(TEXT("the cargo muzzle component"), Muzzle))
		{
			return;
		}
		TestTrue(TEXT("the console command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.NudgeAttachPoint cargomuzzle 0.1 0 -0.05"), *GLog, World));
		TestTrue(*FString::Printf(TEXT("cargo muzzle moved: %s"), *Muzzle->GetRelativeLocation().ToString()),
			Muzzle->GetRelativeLocation().Equals(Row->OffsetM * 100.0 + FVector(10.0, 0.0, -5.0), 1e-3));
	});

	It("rejects a nudge that is not four finite numbers after a point's name", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip();
		USceneComponent* Muzzle = Ship ? Ship->GetAttachPoint(ESKKBAttachPoint::CargoMuzzle) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the cargo muzzle component"), Muzzle))
		{
			return;
		}
		const FVector Before = Muzzle->GetRelativeLocation();
		for (const TCHAR* Command : { TEXT("skkb.NudgeAttachPoint CargoMuzzle inf 0 0"),
			TEXT("skkb.NudgeAttachPoint CargoMuzzle 1e999 0 0"), TEXT("skkb.NudgeAttachPoint CargoMuzzle 0.1x 0 0"),
			TEXT("skkb.NudgeAttachPoint CargoMuzzle 0.1 0"),
			TEXT("skkb.NudgeAttachPoint Nope 0.1 0 0"), TEXT("skkb.NudgeAttachPoint Count 0.1 0 0") })
		{
			IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, World);
			TestTrue(*FString::Printf(TEXT("muzzle unmoved after: %s"), Command),
				Muzzle->GetRelativeLocation().Equals(Before, 1e-6));
		}
	});

	It("refuses a nudge outside a game world", [this]()
	{
		// A placed ship in the editor world owns its attach points; a nudge there would rewrite the level with no
		// transaction. The command is a play-mode tool, like skkb.Tune.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		ASKKBShipPawn* Ship = EditorWorld->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass());
		USceneComponent* Muzzle = Ship ? Ship->GetAttachPoint(ESKKBAttachPoint::CargoMuzzle) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the cargo muzzle component"), Muzzle))
		{
			EditorWorld->DestroyWorld(false);
			return;
		}
		const FVector Before = Muzzle->GetRelativeLocation();
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.NudgeAttachPoint CargoMuzzle 0.1 0 0"), Output, EditorWorld));
		TestTrue(*FString::Printf(TEXT("says PIE or a game world only: %s"), *Output),
			Output.Contains(TEXT("PIE or a game world only")));
		TestTrue(*FString::Printf(TEXT("muzzle unmoved: %s"), *Muzzle->GetRelativeLocation().ToString()),
			Muzzle->GetRelativeLocation().Equals(Before, 1e-6));

		// Without any world the same refusal comes back and nothing crashes.
		FStringOutputDevice NullWorldOutput;
		TestTrue(TEXT("the command ran without a world"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("skkb.NudgeAttachPoint CargoMuzzle 0.1 0 0"), NullWorldOutput, nullptr));
		TestTrue(*FString::Printf(TEXT("says PIE or a game world only without a world: %s"), *NullWorldOutput),
			NullWorldOutput.Contains(TEXT("PIE or a game world only")));
		EditorWorld->DestroyWorld(false);
	});
#endif

#if ENABLE_DRAW_DEBUG
	It("ticks with skkb.ShowAttachPoints on", [this]()
	{
		IConsoleVariable* Show = IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.ShowAttachPoints"));
		ASKKBShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("skkb.ShowAttachPoints"), Show) || !TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// SetByConsole: a value typed in the console earlier in the session outranks SetByCode.
		const int32 Previous = Show->GetInt();
		Show->Set(1, ECVF_SetByConsole);
		TestEqual(TEXT("drawing on"), Show->GetInt(), 1);
		TickShip(Ship, 1.0f / 60.0f);
		Show->Set(Previous, ECVF_SetByConsole);
	});
#endif

	It("writes the model mesh and its computed transform to ShipModel", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube mesh"), Cube))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const FTransform ModelTransform(FRotator(0.0, -90.0, 0.0), FVector::ZeroVector, FVector(0.5, 0.5, 0.5));
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->ModelRadiusM = static_cast<float>(0.5 * Cube->GetBounds().SphereRadius / 100.0);
		Ship->ShipModelMesh = Cube;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);

		TestTrue(TEXT("model mesh"), Ship->GetShipModel()->GetStaticMesh() == Cube);
		TestTrue(TEXT("the computed transform"), Ship->ComputeModelTransform().Equals(ModelTransform, 1e-4f));
		TestTrue(TEXT("model transform"), Ship->GetShipModel()->GetRelativeTransform().Equals(ModelTransform, 1e-4f));
	});

	It("reports the cargo muzzle's world transform", [this]()
	{
		ASKKBShipPawn* Ship = World ? World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(),
			FTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 0.0, 0.0))) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// No model: the nose anchor is the origin, so the muzzle sits at its table offset, turned with the ship.
		const FSKKBAttachPointSpec* Row = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::CargoMuzzle);
		if (!TestNotNull(TEXT("the cargo muzzle row"), Row))
		{
			return;
		}
		const FVector Expected = FVector(1000.0, 0.0, 0.0) + FRotator(0.0, 90.0, 0.0).RotateVector(Row->OffsetM * 100.0);
		const FTransform Muzzle = Ship->GetAttachPointTransform(ESKKBAttachPoint::CargoMuzzle);
		TestTrue(*FString::Printf(TEXT("muzzle at %s, expected %s"), *Muzzle.GetLocation().ToString(),
			*Expected.ToString()), Muzzle.GetLocation().Equals(Expected, 0.01));
	});

	It("re-applies a size edit to the sphere the world boundary constrains", [this]()
	{
		UStaticMesh* Collision = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Ship/SM_SKKBShipCollision.SM_SKKBShipCollision"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("the 1 m collision sphere (run git lfs pull)"), Collision)
			|| !TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Collision);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Collision->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		// The boundary needs begun-play actors and a registered physics body.
		World->InitializeActorsForPlay(FURL());
		AWorldBoundaryActor* Boundary = World->SpawnActor<AWorldBoundaryActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("world boundary"), Boundary))
		{
			return;
		}
		Boundary->DispatchBeginPlay();

		ASKKBShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Ship->GetBody()->SetStaticMesh(Collision);
		Ship->ShipModelMesh = Cube;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);
		Ship->DispatchBeginPlay();

		// RefreshWorldBoundary builds its visual on the first begun-play refresh. The radius it hands the sim callback
		// is the body's world sphere radius, Sphere.Radius x the collision scale, i.e. CollisionRadiusM in cm.
		TWeakObjectPtr<UWorldBoundaryVisualComponent> Before = Ship->FindComponentByClass<UWorldBoundaryVisualComponent>();
		if (!TestTrue(TEXT("the world boundary was set up at BeginPlay"), Before.IsValid()))
		{
			return;
		}
		TestEqual(TEXT("the boundary starts on the asset's collision radius"),
			SphereRadiusCm(Collision) * Ship->GetBody()->GetComponentScale().X,
			static_cast<double>(Tuning->CollisionRadiusM) * 100.0, 1e-2);

		Tuning->CollisionRadiusM = 2.f;
		Tuning->NotifyEdited();
		TickShip(Ship, 1.0f / 120.0f);

		const double ExpectedScale = 200.0 / RadiusCm;
		TestTrue(*FString::Printf(TEXT("the body is scaled to 2 m: %s"), *Ship->GetBody()->GetComponentScale().ToString()),
			Ship->GetBody()->GetComponentScale().Equals(FVector(ExpectedScale), 1e-4));
		TestEqual(TEXT("the boundary's radius is now 2 m"),
			SphereRadiusCm(Collision) * Ship->GetBody()->GetComponentScale().X, 200.0, 1e-2);
		// A changed radius makes RefreshWorldBoundary rebuild the visual: the old one is gone and a new one replaced it.
		TWeakObjectPtr<UWorldBoundaryVisualComponent> After = Ship->FindComponentByClass<UWorldBoundaryVisualComponent>();
		TestTrue(TEXT("the boundary rebuilt when its radius changed"),
			After.IsValid() && After != Before && !Before.IsValid());
	});

	It("moves the wing tips with a model resize, keeps a nudge, and the cargo ring stays on its point", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		Ship->ShipModelMesh = Cube;
		Ship->CargoRingClass = ACargoRing::StaticClass();
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);
		Ship->DispatchBeginPlay();

		ACargoRing* Ring = Ship->GetCargoRing();
		USceneComponent* RightTip = Ship->GetAttachPoint(ESKKBAttachPoint::WingTipRight);
		USceneComponent* RingPoint = Ship->GetAttachPoint(ESKKBAttachPoint::CargoRing);
		if (!TestNotNull(TEXT("the cargo ring"), Ring) || !TestNotNull(TEXT("the right wing tip"), RightTip)
			|| !TestNotNull(TEXT("the cargo ring attach point"), RingPoint))
		{
			return;
		}
		// Follow at once: the ring's lag would otherwise hide where the resize put it.
		Ring->PositionSpringHz = 0.f;
		Ring->PitchLagS = 0.f;
		Ring->RollLagS = 0.f;
		Ring->StepRing(0.f);

		TestTrue(TEXT("nudge the right wing tip"), Ship->NudgeAttachPoint(ESKKBAttachPoint::WingTipRight, FVector(0.1, 0.2, 0.0)));
		const FVector RightTipBefore = RightTip->GetRelativeLocation();
		const FVector RingPointBefore = RingPoint->GetComponentLocation();
		const FVector RingBefore = Ring->GetActorLocation();
		TestTrue(TEXT("the ring starts on its point"), RingBefore.Equals(RingPointBefore, 0.01));

		Tuning->ModelRadiusM *= 2.f;
		Tuning->NotifyEdited();
		TickShip(Ship, 1.0f / 120.0f);
		Ring->StepRing(0.f);

		// The right tip's anchor is the model box's right edge, so a bigger model moves it out; the row's offset and
		// the nudge ride along. The row's own values are pinned in SKKB.Ship.AttachPoints, not here.
		const FSKKBAttachPointSpec* TipSpec = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::WingTipRight);
		const FVector TipOffsetM = TipSpec ? TipSpec->OffsetM : FVector::ZeroVector;
		const FBox ModelBox = Ship->GetModelBox();
		const FVector ExpectedTip((TipOffsetM.X + 0.1) * 100.0, ModelBox.Max.Y + (TipOffsetM.Y + 0.2) * 100.0,
			TipOffsetM.Z * 100.0);
		TestTrue(*FString::Printf(TEXT("the right tip followed the model: %s, expected %s"),
			*RightTip->GetRelativeLocation().ToString(), *ExpectedTip.ToString()),
			RightTip->GetRelativeLocation().Equals(ExpectedTip, 1e-2));
		TestFalse(TEXT("the right tip moved out from where it was"),
			RightTip->GetRelativeLocation().Equals(RightTipBefore, 1e-2));

		// The ring's point is the model's centre; the ring still rides on it after the re-apply.
		TestTrue(*FString::Printf(TEXT("the cargo ring followed its point: %s vs %s"),
			*Ring->GetActorLocation().ToString(), *RingPoint->GetComponentLocation().ToString()),
			Ring->GetActorLocation().Equals(RingPoint->GetComponentLocation(), 0.01));
	});

	It("measures the distance to the nearest stellar system's centre in metres", [this]()
	{
		if (!World)
		{
			return;
		}
		// A system without a definition is all this test needs: the actor's location.
		AStellarSystemActor* Near = World->SpawnActor<AStellarSystemActor>(FVector(1000.0, 0.0, 0.0), FRotator::ZeroRotator);
		AStellarSystemActor* Far = World->SpawnActor<AStellarSystemActor>(FVector(-5000.0, 0.0, 0.0), FRotator::ZeroRotator);
		ASKKBShipPawn* Ship = SpawnShipAt(FVector(1000.0, 600.0, 0.0));
		if (!TestNotNull(TEXT("near system"), Near) || !TestNotNull(TEXT("far system"), Far) || !TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}

		TestTrue(TEXT("the nearest system"), Ship->GetNearestStellarSystem() == Near);
		TestEqual(TEXT("6 m from the nearest system"), Ship->GetDistanceToSystemCentreM(), 6.0f, 1e-4f);
	});

	It("measures to the world origin when the level has no solar system", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShipAt(FVector(300.0, 400.0, 0.0));
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		TestEqual(TEXT("5 m from the origin"), Ship->GetDistanceToSystemCentreM(), 5.0f, 1e-4f);
	});

	It("finds no player ship without a world context or a player controller", [this]()
	{
		TestNull(TEXT("no world context"), ASKKBShipPawn::GetPlayerShip(nullptr));
		ASKKBShipPawn* Ship = SpawnShip();
		TestNotNull(TEXT("ship spawned"), Ship);
		TestNull(TEXT("no player controller"), ASKKBShipPawn::GetPlayerShip(World));
	});

	Describe("stellar collision", [this]()
	{
		It("ignores stellar bodies while still blocking world static on native and Blueprint ships", [this]()
		{
			UClass* Blueprint = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
			if (!TestNotNull(TEXT("ship Blueprint"), Blueprint)) return;
			for (UClass* Class : {ASKKBShipPawn::StaticClass(), Blueprint})
			{
				ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(Class);
				if (!TestNotNull(TEXT("spawned ship"), Ship)) continue;
				TestEqual(TEXT("stellar ignored"), Ship->GetBody()->GetCollisionResponseToChannel(StellarCollision::Channel), ECR_Ignore);
				TestEqual(TEXT("world static blocked"), Ship->GetBody()->GetCollisionResponseToChannel(ECC_WorldStatic), ECR_Block);
			}
		});
	});

	It("draws no sphere over a new Blueprint's model", [this]()
	{
		// The base pawn copies the body's mesh onto VisualMesh (bVisualCopiesBody); the game ship has its own model,
		// so its constructor turns the copy off and a new Blueprint starts without the 1 m sphere drawn over it.
		bool bVisualCopiesBody = true;
		if (TestTrue(TEXT("bVisualCopiesBody property"),
			DefaultBoolProperty(ASKKBShipPawn::StaticClass(), TEXT("bVisualCopiesBody"), bVisualCopiesBody)))
		{
			TestFalse(TEXT("the native CDO copies no body mesh to the visual"), bVisualCopiesBody);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
