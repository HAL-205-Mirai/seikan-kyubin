#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineDefines.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "Ship/SeikanShipAttachPoints.h"
#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuning.h"
#include "Ship/Tests/SeikanShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipTuningSpec, "SeikanKyubin.Ship.Tuning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** The temp assets this test made; AfterEach discards them. */
	FSeikanShipTempTunings TempTunings;

	/** A USeikanShipTuning asset in /Temp, never the designers' asset (spec 4.8). */
	USeikanShipTuning* MakeTuning()
	{
		return TempTunings.Make(TEXT("Tuning"));
	}

	/**
	 * Spawns a ship that flies Tuning (null: the class-default fallback) with Mesh as its body and Model as its
	 * visible model.
	 */
	ASeikanShipPawn* SpawnShip(UFlightControlTuning* Tuning, UStaticMesh* Mesh = nullptr, UStaticMesh* Model = nullptr)
	{
		if (!World)
		{
			return nullptr;
		}
		ASeikanShipPawn* Ship = World->SpawnActorDeferred<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(),
			FTransform::Identity);
		if (!Ship)
		{
			return nullptr;
		}
		// BodyMesh is protected in the plugin; its OnConstruction keeps a mesh already on the body when BodyMesh is
		// unset, so set the component's mesh the way a Blueprint's default would.
		Ship->GetBody()->SetStaticMesh(Mesh);
		Ship->ShipModelMesh = Model;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(FTransform::Identity);
		return Ship;
	}

	/** AFlightShipPawn::Tick is protected; AActor::Tick is public and virtual. */
	void TickShip(ASeikanShipPawn* Ship, float Dt)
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

END_DEFINE_SPEC(FSeikanShipTuningSpec)

void FSeikanShipTuningSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world, like the ship's other specs: no game mode and no player controller.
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

	It("flies the game's class defaults when no tuning is set", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("USeikanShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		// A pure C++ ship flies the game's numbers, not the plugin's code defaults (120 m/s, no chase camera). The
		// values themselves belong to SeikanShipTuningDefaults.spec.cpp; this test only checks which set the ship uses.
		TestEqual(TEXT("TopSpeed is the game's class default"), Ship->GetControlParams().TopSpeed,
			ClassDefaults->Control.TopSpeed, 1e-4f);
		TestEqual(TEXT("the chase camera follows the class default"), Ship->GetControlParams().bChaseCamera,
			ClassDefaults->Control.bChaseCamera);
		TestTrue(TEXT("GetShipNumbers is the class defaults"), Ship->GetShipNumbers() == ClassDefaults);
		TestTrue(TEXT("the ship flies the class defaults"), Ship->IsFlyingClassDefaults());
		// The class-default fallback is not an asset anyone may write.
		TestNull(TEXT("GetTuningForEdit does not offer the class defaults"), Ship->GetTuningForEdit());
	});

	It("never offers class defaults or an archetype as something to write", [this]()
	{
		// Another template than the USeikanShipTuning CDO must be read-only too: GetTuningForEdit's old pointer test
		// only knew the one class-default object (F9).
		USeikanShipTuning* Archetype = NewObject<USeikanShipTuning>(GetTransientPackage(), NAME_None, RF_ArchetypeObject);
		if (!TestNotNull(TEXT("the archetype"), Archetype))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Archetype);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestTrue(TEXT("the ship flies the archetype"), Ship->GetShipNumbers() == Archetype);
		TestFalse(TEXT("the archetype is not the class-defaults fallback"), Ship->IsFlyingClassDefaults());
		TestNull(TEXT("GetTuningForEdit refuses a template"), Ship->GetTuningForEdit());
	});

	It("flies a plain plugin tuning's Body and Control and the class defaults' size", [this]()
	{
		UFlightControlTuning* Plain = TempTunings.MakePlain(TEXT("TuningPlain"));
		if (!TestNotNull(TEXT("a plain tuning"), Plain))
		{
			return;
		}
		Plain->Control.TopSpeed = 77.f;
		Plain->Body.Friction = 0.4f;

		// The compatibility path warns once: the ship flies the plain asset but sizes and effects are the game's.
		AddExpectedMessagePlain(TEXT("not a USeikanShipTuning"), EAutomationExpectedMessageFlags::Contains, 1);
		ASeikanShipPawn* Ship = SpawnShip(Plain);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("USeikanShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		TestEqual(TEXT("Body and Control come from the plain asset"), Ship->GetControlParams().TopSpeed, 77.f, 1e-4f);
		TestEqual(TEXT("Body comes from the plain asset too"), Ship->GetBodyParams().Friction, 0.4f, 1e-4f);
		TestTrue(TEXT("the size is the class defaults"), Ship->GetShipNumbers() == ClassDefaults);
		TestFalse(TEXT("the ship does not fly the class defaults"), Ship->IsFlyingClassDefaults());
		TestTrue(TEXT("GetTuningForEdit is the plain asset"), Ship->GetTuningForEdit() == Plain);
	});

	It("re-applies the size when its asset is edited", [this]()
	{
		UStaticMesh* Collision = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Ship/SM_SeikanShipCollision.SM_SeikanShipCollision"));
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
		USeikanShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Tuning, Collision, Cube);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// The temp asset's radius is the class default; the 1 m collision mesh is what the scale divides.
		TestTrue(TEXT("the body starts at the asset's radius"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(Tuning->CollisionRadiusM * 100.f / RadiusCm), 1e-4));

		// A nudge seikan.NudgeAttachPoint made must survive the re-apply.
		TestTrue(TEXT("CargoMuzzle nudged"),
			Ship->NudgeAttachPoint(ESeikanAttachPoint::CargoMuzzle, FVector(0.1, 0.2, 0.3)));
		const FVector MuzzleBefore = Ship->GetAttachPointTransform(ESeikanAttachPoint::CargoMuzzle).GetLocation();
		const FVector ModelScaleBefore = Ship->GetShipModel()->GetComponentTransform().GetScale3D();

		Tuning->CollisionRadiusM = 2.f;
		Tuning->NotifyEdited();
		TickShip(Ship, 1.0f / 120.0f);

		// 2 m on a 1 m collision sphere is scale 2 / 1, on the component and in the physics body.
		const double ExpectedScale = 200.0 / RadiusCm;
		TestTrue(*FString::Printf(TEXT("the body is scaled to 2 m: %s"), *Ship->GetBody()->GetComponentScale().ToString()),
			Ship->GetBody()->GetComponentScale().Equals(FVector(ExpectedScale), 1e-4));
		if (const FBodyInstance* BodyInstance = Ship->GetBody()->GetBodyInstance())
		{
			TestTrue(*FString::Printf(TEXT("the physics body is scaled too: %s"), *BodyInstance->Scale3D.ToString()),
				BodyInstance->Scale3D.Equals(FVector(ExpectedScale), 1e-3));
		}
		else
		{
			TestNotNull(TEXT("the body instance"), Ship->GetBody()->GetBodyInstance());
		}
		TestTrue(*FString::Printf(TEXT("the model's world scale is unchanged: %s"),
			*Ship->GetShipModel()->GetComponentTransform().GetScale3D().ToString()),
			Ship->GetShipModel()->GetComponentTransform().GetScale3D().Equals(ModelScaleBefore, 1e-3));
		TestTrue(*FString::Printf(TEXT("the cargo muzzle keeps its nudge: %s, expected %s"),
			*Ship->GetAttachPointTransform(ESeikanAttachPoint::CargoMuzzle).GetLocation().ToString(), *MuzzleBefore.ToString()),
			Ship->GetAttachPointTransform(ESeikanAttachPoint::CargoMuzzle).GetLocation().Equals(MuzzleBefore, 1e-3));
	});

	It("re-applies the size when its Tuning is swapped", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		USeikanShipTuning* First = MakeTuning();
		USeikanShipTuning* Second = MakeTuning();
		if (!TestNotNull(TEXT("the first tuning"), First) || !TestNotNull(TEXT("the second tuning"), Second))
		{
			return;
		}
		// Same edit version, different radius: only the pointer comparison can explain a re-apply, and the applied
		// model shows which asset was used.
		First->ModelRadiusM = 2.f;
		Second->ModelRadiusM = 3.5f;
		TestEqual(TEXT("the first asset starts at version 0"),
			static_cast<int64>(First->GetEditVersion()), static_cast<int64>(0));
		TestEqual(TEXT("the second asset starts at version 0"),
			static_cast<int64>(Second->GetEditVersion()), static_cast<int64>(0));
		ASeikanShipPawn* Ship = SpawnShip(First, nullptr, Cube);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestTrue(TEXT("the ship flies the first tuning"), Ship->GetTuningForEdit() == First);

		// The transform the component actually holds, not ComputeModelTransform() (which would compute the desired
		// one and pass without a re-apply).
		const FTransform FirstApplied = Ship->GetShipModel()->GetRelativeTransform();
		TestEqual(TEXT("the model starts at the first asset's 2 m"),
			Cube->GetBounds().SphereRadius * FirstApplied.GetScale3D().X, 200.0, 1.0);

		SetShipTuning(Ship, Second);
		TickShip(Ship, 1.0f / 120.0f);

		TestTrue(TEXT("the ship flies the second tuning"), Ship->GetTuningForEdit() == Second);
		TestFalse(TEXT("the second tuning is not the class defaults"), Ship->IsFlyingClassDefaults());
		const FTransform SecondApplied = Ship->GetShipModel()->GetRelativeTransform();
		TestFalse(TEXT("the model moved off the first asset's transform"), SecondApplied.Equals(FirstApplied, 1e-6));
		TestEqual(TEXT("the model's applied bounds radius is 3.5 m"),
			Cube->GetBounds().SphereRadius * SecondApplied.GetScale3D().X, 350.0, 1.0);
	});

	It("restores the game's class defaults when Tuning is cleared at runtime", [this]()
	{
		USeikanShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASeikanShipPawn* Ship = SpawnShip(Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestTrue(TEXT("the ship starts on the asset"), Ship->GetTuningForEdit() == Tuning);
		TestFalse(TEXT("it does not fly the class defaults yet"), Ship->IsFlyingClassDefaults());

		SetShipTuning(Ship, nullptr);
		TickShip(Ship, 1.0f / 120.0f);

		// Tick restores the fallback before it compares, so the plugin flies the game's class defaults, not its own
		// code defaults (120 m/s, no chase camera).
		TestEqual(TEXT("TopSpeed is the game's class default"), Ship->GetControlParams().TopSpeed,
			GetDefault<USeikanShipTuning>()->Control.TopSpeed, 1e-4f);
		TestEqual(TEXT("the chase camera follows the class default"), Ship->GetControlParams().bChaseCamera,
			GetDefault<USeikanShipTuning>()->Control.bChaseCamera);
		TestTrue(TEXT("GetShipNumbers is the class defaults"), Ship->GetShipNumbers() == GetDefault<USeikanShipTuning>());
		TestTrue(TEXT("the ship flies the class defaults"), Ship->IsFlyingClassDefaults());
		TestNull(TEXT("GetTuningForEdit does not offer the class defaults"), Ship->GetTuningForEdit());
	});

	It("shares one asset between two ships", [this]()
	{
		UStaticMesh* Collision = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Ship/SM_SeikanShipCollision.SM_SeikanShipCollision"));
		if (!TestNotNull(TEXT("the 1 m collision sphere (run git lfs pull)"), Collision))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Collision);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Collision->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		USeikanShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASeikanShipPawn* First = SpawnShip(Tuning, Collision);
		ASeikanShipPawn* Second = SpawnShip(Tuning, Collision);
		if (!TestNotNull(TEXT("the first ship"), First) || !TestNotNull(TEXT("the second ship"), Second))
		{
			return;
		}
		TestTrue(TEXT("both ships fly the one asset"),
			First->GetTuningForEdit() == Tuning && Second->GetTuningForEdit() == Tuning);

		Tuning->CollisionRadiusM = 2.f;
		Tuning->NotifyEdited();
		TickShip(First, 1.0f / 120.0f);
		TickShip(Second, 1.0f / 120.0f);

		const FVector ExpectedScale(200.0 / RadiusCm);
		TestTrue(*FString::Printf(TEXT("the first ship re-applied: %s"), *First->GetBody()->GetComponentScale().ToString()),
			First->GetBody()->GetComponentScale().Equals(ExpectedScale, 1e-4));
		TestTrue(*FString::Printf(TEXT("the second ship re-applied: %s"), *Second->GetBody()->GetComponentScale().ToString()),
			Second->GetBody()->GetComponentScale().Equals(ExpectedScale, 1e-4));
	});

	It("warns when Tuning is a subobject instead of an asset", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// What a Blueprint saved before the tuning asset brings back on load: the old built-in tuning subobject,
		// outside any package, still pointed at by Tuning.
		USeikanShipTuning* Subobject = NewObject<USeikanShipTuning>(Ship, TEXT("ShipTuning"));
		if (!TestNotNull(TEXT("the orphan subobject"), Subobject))
		{
			return;
		}
		SetShipTuning(Ship, Subobject);

		AddExpectedMessagePlain(TEXT("not an asset"), EAutomationExpectedMessageFlags::Contains, 1);
		Ship->PostLoad();

		// The ship still flies it, but seikan.Tune must never write it: its package is the Blueprint's (F11).
		TestTrue(TEXT("the ship still flies it"), Ship->GetShipNumbers() == Subobject);
		TestNull(TEXT("Tune will not write a subobject"), Ship->GetTuningForEdit());
	});

	It("refuses to tune a tuning that is not an asset", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip(nullptr);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		// What a Blueprint saved before #28 brings back on load: a subobject in the ship's package, not an asset.
		USeikanShipTuning* Subobject = NewObject<USeikanShipTuning>(Ship, TEXT("ShipTuning"));
		if (!TestNotNull(TEXT("the orphan subobject"), Subobject))
		{
			return;
		}
		SetShipTuning(Ship, Subobject);
		const float Before = Subobject->Control.TopSpeed;

		FStringOutputDevice Output;
		TestTrue(TEXT("the command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("seikan.Tune TopSpeed 70"), Output, World));
		TestTrue(*FString::Printf(TEXT("says it is not an asset: %s"), *Output),
			Output.Contains(TEXT("not an asset")));
		TestTrue(*FString::Printf(TEXT("points at the load warning: %s"), *Output),
			Output.Contains(TEXT("load warning")));
		TestEqual(TEXT("the subobject is unchanged"), Subobject->Control.TopSpeed, Before, 1e-6f);
		TestNull(TEXT("GetTuningForEdit offers nothing to write"), Ship->GetTuningForEdit());
		TestFalse(TEXT("a refusal is not a class-default ship"), Ship->IsFlyingClassDefaults());
	});

	It("computes the model transform from the mesh bounds, the radius and the yaw", [this]()
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("cube mesh"), Cube))
		{
			return;
		}
		USeikanShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->ModelRadiusM = 0.5f;
		ASeikanShipPawn* Ship = SpawnShip(Tuning, nullptr, Cube);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// The model is scaled until its bounds sphere is ModelRadiusM (0.5 m here), turned by ModelYawDeg and moved
		// so the bounds' centre lands on the pivot.
		const FBoxSphereBounds Bounds = Cube->GetBounds();
		const double ExpectedScale = 50.0 / Bounds.SphereRadius; // 0.5 m, in cm
		const FRotator ExpectedRotation(0.0, Tuning->ModelYawDeg, 0.0);
		const FVector ExpectedTranslation = -ExpectedRotation.RotateVector(Bounds.Origin * ExpectedScale);
		const FTransform Expected(ExpectedRotation, ExpectedTranslation, FVector(ExpectedScale));

		const FTransform Actual = Ship->ComputeModelTransform();
		const FVector Scale = Actual.GetScale3D();
		TestTrue(*FString::Printf(TEXT("uniform scale %s: %s"), *FString::SanitizeFloat(ExpectedScale), *Scale.ToString()),
			FMath::IsNearlyEqual(Scale.X, ExpectedScale, 1e-4) && FMath::IsNearlyEqual(Scale.Y, ExpectedScale, 1e-4)
				&& FMath::IsNearlyEqual(Scale.Z, ExpectedScale, 1e-4));
		TestEqual(TEXT("the yaw is ModelYawDeg"), Actual.Rotator().Yaw, FRotator::NormalizeAxis(Tuning->ModelYawDeg), 1e-4);
		TestTrue(*FString::Printf(TEXT("the translation centres the bounds origin: %s"), *Actual.GetTranslation().ToString()),
			Actual.GetTranslation().Equals(ExpectedTranslation, 1e-3));
		TestTrue(TEXT("ShipModel shows the transform"), Ship->GetShipModel()->GetRelativeTransform().Equals(Expected, 1e-3));

		const FBox ExpectedBox = Cube->GetBounds().GetBox().TransformBy(Expected);
		const FBox ModelBox = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("GetModelBox uses the transform: %s, expected %s"),
			*ModelBox.ToString(), *ExpectedBox.ToString()),
			ModelBox.IsValid && ModelBox.Min.Equals(ExpectedBox.Min, 1e-3) && ModelBox.Max.Equals(ExpectedBox.Max, 1e-3));
	});

	It("scales the body to the collision radius and leaves the model, attach points and camera alone", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("body mesh"), Sphere) || !TestNotNull(TEXT("model mesh"), Cube))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		// Fail loudly rather than guess the scale: the whole measurement rests on this sphere.
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}

		const float OneMetreM = RadiusCm / 100.f;
		USeikanShipTuning* TwinTuning = MakeTuning();
		USeikanShipTuning* ScaledTuning = MakeTuning();
		if (!TestNotNull(TEXT("the twin's tuning"), TwinTuning)
			|| !TestNotNull(TEXT("the scaled ship's tuning"), ScaledTuning))
		{
			return;
		}
		TwinTuning->CollisionRadiusM = OneMetreM;
		TwinTuning->NotifyEdited();
		ScaledTuning->CollisionRadiusM = 2.f * OneMetreM;
		ScaledTuning->NotifyEdited();
		ASeikanShipPawn* Twin = SpawnShip(TwinTuning, Sphere, Cube);
		ASeikanShipPawn* Scaled = SpawnShip(ScaledTuning, Sphere, Cube);
		if (!TestNotNull(TEXT("twin ship"), Twin) || !TestNotNull(TEXT("scaled ship"), Scaled))
		{
			return;
		}

		TestTrue(*FString::Printf(TEXT("the twin's body is unscaled: %s"), *Twin->GetBody()->GetComponentScale().ToString()),
			Twin->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));
		TestTrue(*FString::Printf(TEXT("the scaled body: %s"), *Scaled->GetBody()->GetComponentScale().ToString()),
			Scaled->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));
		TestTrue(*FString::Printf(TEXT("the scaled visual root undoes it: %s"),
			*Scaled->GetVisualRoot()->GetComponentScale().ToString()),
			Scaled->GetVisualRoot()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		// The collision itself is twice as big, not only the component's scale: the physics body's scale and the
		// body's world-space collision bounds grow with it.
		const FBodyInstance* TwinBody = Twin->GetBody()->GetBodyInstance();
		const FBodyInstance* ScaledBody = Scaled->GetBody()->GetBodyInstance();
		if (TestNotNull(TEXT("the twin's body instance"), TwinBody)
			&& TestNotNull(TEXT("the scaled body instance"), ScaledBody))
		{
			TestTrue(*FString::Printf(TEXT("the twin's physics scale: %s"), *TwinBody->Scale3D.ToString()),
				TwinBody->Scale3D.Equals(FVector::OneVector, 1e-3));
			TestTrue(*FString::Printf(TEXT("the scaled physics scale: %s"), *ScaledBody->Scale3D.ToString()),
				ScaledBody->Scale3D.Equals(FVector(2.0, 2.0, 2.0), 1e-3));
		}
		TestEqual(TEXT("the scaled body's collision bounds"), Scaled->GetBody()->Bounds.SphereRadius,
			2.0 * RadiusCm, 0.5);
		TestTrue(TEXT("the model's world transform is the twin's"),
			Scaled->GetShipModel()->GetComponentTransform().Equals(Twin->GetShipModel()->GetComponentTransform(), 1e-3));

		for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
		{
			const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
			const FString Name = SeikanAttachPoints::GetPointName(Point).ToString();
			const USceneComponent* ScaledPoint = Scaled->GetAttachPoint(Point);
			const USceneComponent* TwinPoint = Twin->GetAttachPoint(Point);
			if (TestNotNull(*FString::Printf(TEXT("%s on the scaled ship"), *Name), ScaledPoint)
				&& TestNotNull(*FString::Printf(TEXT("%s on the twin"), *Name), TwinPoint))
			{
				TestTrue(*FString::Printf(TEXT("%s at the twin's world location: %s, expected %s"), *Name,
					*ScaledPoint->GetComponentLocation().ToString(), *TwinPoint->GetComponentLocation().ToString()),
					ScaledPoint->GetComponentLocation().Equals(TwinPoint->GetComponentLocation(), 1e-3));
				TestTrue(*FString::Printf(TEXT("%s stays at scale 1: %s"), *Name, *ScaledPoint->GetComponentScale().ToString()),
					ScaledPoint->GetComponentScale().Equals(FVector::OneVector, 1e-3));
			}
		}

		// USeikanShipTuning keeps the derived clearance with the collision radius (spec 4.3); the ship only reads it.
		TestEqual(TEXT("GroundClearance follows the collision radius"), ScaledTuning->Body.GroundClearance,
			2.f * OneMetreM, 1e-4f);
		TestEqual(TEXT("the twin's GroundClearance"), TwinTuning->Body.GroundClearance, OneMetreM, 1e-4f);

		// The camera hangs on the body through the plugin's camera arm (the chase camera here), which computes in world
		// cm: tick each ship once to write the arm's values, then its arm, and compare where the camera ends up.
		for (ASeikanShipPawn* Ship : { Twin, Scaled })
		{
			TickShip(Ship, 1.0f / 120.0f);
			if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
			{
				Arm->TickComponent(1.0f / 120.0f, LEVELTICK_All, nullptr);
			}
		}
		const UCameraComponent* TwinCamera = Twin->FindComponentByClass<UCameraComponent>();
		const UCameraComponent* Camera = Scaled->FindComponentByClass<UCameraComponent>();
		if (TestNotNull(TEXT("the twin's camera"), TwinCamera) && TestNotNull(TEXT("the scaled ship's camera"), Camera))
		{
			TestTrue(*FString::Printf(TEXT("the camera is at the twin's world location: %s, expected %s"),
				*Camera->GetComponentLocation().ToString(), *TwinCamera->GetComponentLocation().ToString()),
				Camera->GetComponentLocation().Equals(TwinCamera->GetComponentLocation(), 1e-2));
			// The camera stays at the flown tuning's distances in world cm, whatever the body scale.
			const FVector ExpectedFromShip(-TwinTuning->Control.ArmLength * 100.0, 0.0,
				TwinTuning->Control.CameraHeight * 100.0);
			const FVector FromShip = Camera->GetComponentLocation() - Scaled->GetActorLocation();
			TestTrue(*FString::Printf(TEXT("%s from the ship, not scaled: %s"), *ExpectedFromShip.ToString(), *FromShip.ToString()),
				FromShip.Equals(ExpectedFromShip, 1e-2));
			TestTrue(TEXT("the chase camera looks at the ship"),
				(Camera->GetForwardVector() | (-FromShip).GetSafeNormal()) > 1.0 - 1e-6);
			TestTrue(*FString::Printf(TEXT("the camera's world scale is 1: %s"), *Camera->GetComponentScale().ToString()),
				Camera->GetComponentScale().Equals(FVector::OneVector, 1e-3));
		}
	});

	It("keeps the body's scale through ResetTo and TeleportTo", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (!TestNotNull(TEXT("body mesh"), Sphere))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}
		USeikanShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->CollisionRadiusM = 2.f * RadiusCm / 100.f;
		Tuning->NotifyEdited();
		ASeikanShipPawn* Ship = SpawnShip(Tuning, Sphere);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestTrue(TEXT("the body starts at scale 2"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));

		Ship->ResetTo(FTransform(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 2000.0, 3000.0)));
		TestTrue(TEXT("ResetTo keeps the body's scale"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));

		Ship->TeleportTo(FTransform(FRotator(0.0, -30.0, 0.0), FVector(-500.0, 0.0, 200.0)));
		TestTrue(TEXT("TeleportTo keeps the body's scale"),
			Ship->GetBody()->GetComponentScale().Equals(FVector(2.0, 2.0, 2.0), 1e-4));
	});

	It("never scales the body by a non-positive collision radius", [this]()
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (!TestNotNull(TEXT("body mesh"), Sphere))
		{
			return;
		}
		const float RadiusCm = SphereRadiusCm(Sphere);
		if (!TestTrue(*FString::Printf(TEXT("%s has one simple collision sphere"), *Sphere->GetPathName()), RadiusCm > 0.f))
		{
			return;
		}

		USeikanShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->CollisionRadiusM = RadiusCm / 100.f;
		ASeikanShipPawn* Ship = SpawnShip(Tuning, Sphere);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestEqual(TEXT("the unit radius leaves the body at scale 1"), Ship->ComputeBodyScale(), 1.f, 1e-4f);
		Tuning->CollisionRadiusM = 2.f;
		TestEqual(TEXT("a positive radius scales the body"), Ship->ComputeBodyScale(), 200.f / RadiusCm, 1e-4f);

		// A bad value can only come from a hand-edited or corrupt tuning; seikan.Tune refuses it (ClampMin 0.01).
		Tuning->CollisionRadiusM = 0.f;
		TestEqual(TEXT("zero keeps the body unscaled"), Ship->ComputeBodyScale(), 1.f, 0.f);
		Ship->ApplyShipTuning();
		TestTrue(TEXT("the zero-radius body is unscaled"),
			Ship->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		Tuning->CollisionRadiusM = -1.f;
		TestEqual(TEXT("a negative radius keeps the body unscaled"), Ship->ComputeBodyScale(), 1.f, 0.f);
		Ship->ApplyShipTuning();
		TestTrue(TEXT("the negative-radius body is unscaled"),
			Ship->GetBody()->GetComponentScale().Equals(FVector::OneVector, 1e-4));

		ASeikanShipPawn* NoBody = SpawnShip(nullptr);
		if (TestNotNull(TEXT("a ship without a body mesh"), NoBody))
		{
			TestEqual(TEXT("no body mesh keeps the body unscaled"), NoBody->ComputeBodyScale(), 1.f, 0.f);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
