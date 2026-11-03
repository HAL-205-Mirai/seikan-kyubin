#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h" // defines ENABLE_DRAW_DEBUG, which guards the ShowAttachPoints test
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "Ship/SeikanShipAttachPoints.h"
#include "Ship/SeikanShipPawn.h"
#include "UObject/UnrealType.h"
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

	It("places every attach point at its anchor plus its table offset, on its row's parent", [this]()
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
		// The engine cube is 100 cm across; the ModelRadiusM that scales its bounds by 0.5 also scales the 100 cm
		// cube by 0.5, so it spans 25 cm each way, whatever the yaw.
		Ship->ShipModelMesh = Cube;
		Ship->ShipTuning->ModelRadiusM = static_cast<float>(0.5 * Cube->GetBounds().SphereRadius / 100.0);
		Ship->FinishSpawning(FTransform::Identity);

		const FBox ModelBox(FVector(-25.0), FVector(25.0));
		const FBox ShipBox = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("model box %s"), *ShipBox.ToString()),
			ShipBox.IsValid && ShipBox.Min.Equals(ModelBox.Min, 1e-3) && ShipBox.Max.Equals(ModelBox.Max, 1e-3));

		for (const FSeikanAttachPointSpec& Row : SeikanAttachPoints::GetTable())
		{
			const FString Name = SeikanAttachPoints::GetPointName(Row.Point).ToString();
			const FVector Expected = SeikanAttachPoints::GetAnchorLocation(Row.Anchor, ModelBox) + Row.OffsetM * 100.0;
			const USceneComponent* Parent = Row.Parent == ESeikanAttachParent::Body ? Ship->GetBody() : Ship->GetVisualRoot();

			const USceneComponent* Component = Ship->GetAttachPoint(Row.Point);
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), *Name), Component))
			{
				TestEqualSensitive(TEXT("component named after the point"), Component->GetName(), Name);
				TestTrue(*FString::Printf(TEXT("%s at %s, expected %s"), *Name, *Component->GetRelativeLocation().ToString(),
					*Expected.ToString()), Component->GetRelativeLocation().Equals(Expected, 1e-3));
				TestTrue(*FString::Printf(TEXT("%s on its row's parent"), *Name), Component->GetAttachParent() == Parent);
			}

			if (Row.Mirror != ESeikanAttachPoint::Count)
			{
				const FString MirrorName = SeikanAttachPoints::GetPointName(Row.Mirror).ToString();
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
		TestTrue(TEXT("GetCargoMuzzle is the cargo muzzle point"),
			Ship->GetCargoMuzzle() == Ship->GetAttachPoint(ESeikanAttachPoint::CargoMuzzle));
		TestTrue(TEXT("GetWingTipLeft is the left wing tip point"),
			Ship->GetWingTipLeft() == Ship->GetAttachPoint(ESeikanAttachPoint::WingTipLeft));
		TestTrue(TEXT("GetWingTipRight is the right wing tip point"),
			Ship->GetWingTipRight() == Ship->GetAttachPoint(ESeikanAttachPoint::WingTipRight));
	});

	It("has no attach point for Count", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestNull(TEXT("no component for Count"), Ship->GetAttachPoint(ESeikanAttachPoint::Count));
		TestTrue(TEXT("identity transform for Count"),
			Ship->GetAttachPointTransform(ESeikanAttachPoint::Count).Equals(FTransform::Identity));
		TestFalse(TEXT("Count cannot be nudged"), Ship->NudgeAttachPoint(ESeikanAttachPoint::Count, FVector(1.0, 0.0, 0.0)));
		TestTrue(TEXT("no row for Count"), Ship->DescribeAttachPointRow(ESeikanAttachPoint::Count).IsEmpty());
	});

	It("nudges a point and its mirror on this ship only and describes the row to paste", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		ASeikanShipPawn* Other = SpawnShipAt(FVector(1000.0, 0.0, 0.0));
		const FSeikanAttachPointSpec* Row = SeikanAttachPoints::FindSpec(ESeikanAttachPoint::WingTipRight);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("other ship spawned"), Other)
			|| !TestNotNull(TEXT("the wing tip row"), Row))
		{
			return;
		}
		// No model: every anchor is the origin, so a point sits at its offset.
		const FVector Before = Row->OffsetM * 100.0;

		TestTrue(TEXT("nudge the right wing tip"), Ship->NudgeAttachPoint(ESeikanAttachPoint::WingTipRight, FVector(0.1, 0.2, 0.0)));
		TestTrue(*FString::Printf(TEXT("right wing tip moved: %s"), *Ship->GetWingTipRight()->GetRelativeLocation().ToString()),
			Ship->GetWingTipRight()->GetRelativeLocation().Equals(Before + FVector(10.0, 20.0, 0.0), 1e-3));
		TestTrue(*FString::Printf(TEXT("left wing tip follows, mirrored: %s"), *Ship->GetWingTipLeft()->GetRelativeLocation().ToString()),
			Ship->GetWingTipLeft()->GetRelativeLocation().Equals(FVector(Before.X + 10.0, -(Before.Y + 20.0), Before.Z), 1e-3));
		TestTrue(TEXT("the other ship keeps its wing tip"), Other->GetWingTipRight()->GetRelativeLocation().Equals(Before, 1e-3));
		TestEqualSensitive(TEXT("the row to paste"), Ship->DescribeAttachPointRow(ESeikanAttachPoint::WingTipRight),
			SeikanAttachPoints::FormatRow(*Row, Row->OffsetM + FVector(0.1, 0.2, 0.0)));
		TestEqualSensitive(TEXT("the mirror describes its row"), Ship->DescribeAttachPointRow(ESeikanAttachPoint::WingTipLeft),
			Ship->DescribeAttachPointRow(ESeikanAttachPoint::WingTipRight));

		// Nudging the mirror moves the row's point with Y negated: 0.2 m inward on the left (+Y) takes the right's
		// +0.2 m back.
		TestTrue(TEXT("nudge the left wing tip"), Ship->NudgeAttachPoint(ESeikanAttachPoint::WingTipLeft, FVector(0.0, 0.2, 0.0)));
		TestTrue(*FString::Printf(TEXT("right wing tip back on Y: %s"), *Ship->GetWingTipRight()->GetRelativeLocation().ToString()),
			Ship->GetWingTipRight()->GetRelativeLocation().Equals(Before + FVector(10.0, 0.0, 0.0), 1e-3));
	});

#if !UE_BUILD_SHIPPING
	It("nudges every Seikan ship's point from seikan.NudgeAttachPoint", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		const FSeikanAttachPointSpec* Row = SeikanAttachPoints::FindSpec(ESeikanAttachPoint::CargoMuzzle);
		USceneComponent* Muzzle = Ship ? Ship->GetAttachPoint(ESeikanAttachPoint::CargoMuzzle) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the cargo muzzle row"), Row)
			|| !TestNotNull(TEXT("the cargo muzzle component"), Muzzle))
		{
			return;
		}
		TestTrue(TEXT("the console command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("seikan.NudgeAttachPoint cargomuzzle 0.1 0 -0.05"), *GLog, World));
		TestTrue(*FString::Printf(TEXT("cargo muzzle moved: %s"), *Muzzle->GetRelativeLocation().ToString()),
			Muzzle->GetRelativeLocation().Equals(Row->OffsetM * 100.0 + FVector(10.0, 0.0, -5.0), 1e-3));
	});

	It("rejects a nudge that is not four finite numbers after a point's name", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		USceneComponent* Muzzle = Ship ? Ship->GetAttachPoint(ESeikanAttachPoint::CargoMuzzle) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the cargo muzzle component"), Muzzle))
		{
			return;
		}
		const FVector Before = Muzzle->GetRelativeLocation();
		for (const TCHAR* Command : { TEXT("seikan.NudgeAttachPoint CargoMuzzle inf 0 0"),
			TEXT("seikan.NudgeAttachPoint CargoMuzzle 1e999 0 0"), TEXT("seikan.NudgeAttachPoint CargoMuzzle 0.1x 0 0"),
			TEXT("seikan.NudgeAttachPoint CargoMuzzle 0.1 0"),
			TEXT("seikan.NudgeAttachPoint Nope 0.1 0 0"), TEXT("seikan.NudgeAttachPoint Count 0.1 0 0") })
		{
			IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, World);
			TestTrue(*FString::Printf(TEXT("muzzle unmoved after: %s"), Command),
				Muzzle->GetRelativeLocation().Equals(Before, 1e-6));
		}
	});

	It("refuses a nudge outside a game world", [this]()
	{
		// A placed ship in the editor world owns its attach points; a nudge there would rewrite the level with no
		// transaction. The command is a play-mode tool, like seikan.Tune.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), EditorWorld))
		{
			return;
		}
		ASeikanShipPawn* Ship = EditorWorld->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass());
		USceneComponent* Muzzle = Ship ? Ship->GetAttachPoint(ESeikanAttachPoint::CargoMuzzle) : nullptr;
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the cargo muzzle component"), Muzzle))
		{
			EditorWorld->DestroyWorld(false);
			return;
		}
		const FVector Before = Muzzle->GetRelativeLocation();
		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("seikan.NudgeAttachPoint CargoMuzzle 0.1 0 0"), Output, EditorWorld));
		TestTrue(*FString::Printf(TEXT("says PIE or a game world only: %s"), *Output),
			Output.Contains(TEXT("PIE or a game world only")));
		TestTrue(*FString::Printf(TEXT("muzzle unmoved: %s"), *Muzzle->GetRelativeLocation().ToString()),
			Muzzle->GetRelativeLocation().Equals(Before, 1e-6));

		// Without any world the same refusal comes back and nothing crashes.
		FStringOutputDevice NullWorldOutput;
		TestTrue(TEXT("the command ran without a world"), IConsoleManager::Get().ProcessUserConsoleInput(
			TEXT("seikan.NudgeAttachPoint CargoMuzzle 0.1 0 0"), NullWorldOutput, nullptr));
		TestTrue(*FString::Printf(TEXT("says PIE or a game world only without a world: %s"), *NullWorldOutput),
			NullWorldOutput.Contains(TEXT("PIE or a game world only")));
		EditorWorld->DestroyWorld(false);
	});
#endif

#if ENABLE_DRAW_DEBUG
	It("ticks with seikan.ShowAttachPoints on", [this]()
	{
		IConsoleVariable* Show = IConsoleManager::Get().FindConsoleVariable(TEXT("seikan.ShowAttachPoints"));
		ASeikanShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("seikan.ShowAttachPoints"), Show) || !TestNotNull(TEXT("ship spawned"), Ship))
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
		ASeikanShipPawn* Ship = SpawnShipDeferred();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const FTransform ModelTransform(FRotator(0.0, -90.0, 0.0), FVector::ZeroVector, FVector(0.5, 0.5, 0.5));
		Ship->ShipModelMesh = Cube;
		Ship->ShipTuning->ModelRadiusM = static_cast<float>(0.5 * Cube->GetBounds().SphereRadius / 100.0);
		Ship->FinishSpawning(FTransform::Identity);

		TestTrue(TEXT("model mesh"), Ship->GetShipModel()->GetStaticMesh() == Cube);
		TestTrue(TEXT("the computed transform"), Ship->ComputeModelTransform().Equals(ModelTransform, 1e-4f));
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

		// No model: the nose anchor is the origin, so the muzzle sits at its table offset, turned with the ship.
		const FSeikanAttachPointSpec* Row = SeikanAttachPoints::FindSpec(ESeikanAttachPoint::CargoMuzzle);
		if (!TestNotNull(TEXT("the cargo muzzle row"), Row))
		{
			return;
		}
		const FVector Expected = FVector(1000.0, 0.0, 0.0) + FRotator(0.0, 90.0, 0.0).RotateVector(Row->OffsetM * 100.0);
		TestTrue(*FString::Printf(TEXT("muzzle at %s, expected %s"), *Ship->GetCargoMuzzleTransform().GetLocation().ToString(),
			*Expected.ToString()), Ship->GetCargoMuzzleTransform().GetLocation().Equals(Expected, 0.01));
		TestTrue(TEXT("the same as the attach point's transform"),
			Ship->GetCargoMuzzleTransform().Equals(Ship->GetAttachPointTransform(ESeikanAttachPoint::CargoMuzzle)));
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

		TestEqual(TEXT("6 m from the system"), Ship->GetDistanceToSystemCentreM(), 6.0f, 1e-4f);
	});

	It("measures to the world origin when the level has no solar system", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShipAt(FVector(300.0, 400.0, 0.0));
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		TestEqual(TEXT("5 m from the origin"), Ship->GetDistanceToSystemCentreM(), 5.0f, 1e-4f);
	});

	It("finds no player ship without a world context or a player controller", [this]()
	{
		TestNull(TEXT("no world context"), ASeikanShipPawn::GetPlayerShip(nullptr));
		ASeikanShipPawn* Ship = SpawnShip();
		TestNotNull(TEXT("ship spawned"), Ship);
		TestNull(TEXT("no player controller"), ASeikanShipPawn::GetPlayerShip(World));
	});

	It("draws no sphere over a new Blueprint's model", [this]()
	{
		// The base pawn copies the body's mesh onto VisualMesh (bVisualCopiesBody); the game ship has its own model,
		// so its constructor turns the copy off and a new Blueprint starts without the 1 m sphere drawn over it.
		bool bVisualCopiesBody = true;
		if (TestTrue(TEXT("bVisualCopiesBody property"),
			DefaultBoolProperty(ASeikanShipPawn::StaticClass(), TEXT("bVisualCopiesBody"), bVisualCopiesBody)))
		{
			TestFalse(TEXT("the native CDO copies no body mesh to the visual"), bVisualCopiesBody);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
